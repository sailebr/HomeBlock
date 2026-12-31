/*
 * ============================================================
 *  HomeBlock — Bloqueador de anúncios e rastreadores via DNS
 *  para ESP32 (rede de casa inteira, sem bibliotecas externas)
 * ============================================================
 *  COMO FUNCIONA
 *  1. O ESP32 liga na rede Wi-Fi com IP fixo.
 *  2. O roteador (ou cada aparelho) passa a usar o ESP32 como DNS.
 *  3. Consultas de domínios de anúncio recebem 0.0.0.0 na hora
 *     (o anúncio nem chega a carregar). As demais são
 *     encaminhadas ao DNS de saída (8.8.8.8 / 1.1.1.1) com cache.
 *  4. Painel web em http://homeblock.local (ou o IP fixo do ESP32):
 *     estatísticas ao vivo, últimos bloqueios, domínios próprios.
 *
 *  IMPORTANTE SOBRE O YOUTUBE
 *  Este firmware bloqueia toda a tecnologia de anúncio do
 *  Google/YouTube que é segura bloquear (doubleclick, googlesyn-
 *  dication, admob...), o que derruba banners, overlays e
 *  rastreamento em TODA a rede. Os anúncios que aparecem DENTRO
 *  do vídeo do YouTube saem dos mesmos servidores do vídeo
 *  (googlevideo.com) — nenhum bloqueador DNS do mundo consegue
 *  removê-los sem quebrar os vídeos. Para esses, use a solução
 *  no próprio aparelho indicada no HomeBlock-GUIA.md (uBlock
 *  Origin no PC, etc.) junto com este sistema.
 *
 *  LICENÇA: use, estude e modifique livremente (MIT).
 * ============================================================
 */

#include <WiFi.h>
#include <WiFiUdp.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include "blocklist.h"
#include "web_pages.h"

// ------------------ Constantes ------------------
#define DNS_PORT         53
#define MAX_DNS_PKT      512
#define BLOCK_TTL        60        // TTL da resposta 0.0.0.0 (segundos)
#define FWD_TIMEOUT_MS   1200      // tempo máximo esperando o DNS de saída
#define MAX_CUSTOM       150       // domínios personalizados
#define CACHE_SLOTS      16        // entradas de cache de respostas
#define RECOVERY_MS      300000UL  // 5 min sem Wi-Fi -> abre rede de setup
#ifndef LED_BUILTIN
#define LED_BUILTIN 2
#endif
#define SETUP_SSID       "HomeBlock-Setup"

// ------------------ Objetos ------------------
Preferences prefs;
WebServer  server(80);
WiFiUDP    dnsSock;   // recebe as consultas DNS (porta 53)
WiFiUDP    fwdSock;   // encaminha consultas ao DNS de saída
DNSServer  portalDns; // só no modo setup (portal cativo)

// ------------------ Configuração salva ------------------
String  cfgSsid = "", cfgPass = "", cfgDns1 = "8.8.8.8", cfgDns2 = "1.1.1.1";
bool    cfgStatic = false;
IPAddress cfgIp, cfgGw, cfgMask;

// ------------------ Domínios personalizados ------------------
String customArr[MAX_CUSTOM];
int    customCount = 0;

// ------------------ Estado ------------------
enum Mode { MODE_CONNECTING, MODE_RUNNING, MODE_SETUP };
Mode mode = MODE_CONNECTING;
uint32_t wifiFailStart = 0;
uint32_t stTotal = 0, stBlocked = 0;
String   blockedLog[10];
uint8_t  logIdx = 0;
uint32_t ledOffAt = 0;

// Lista embutida ordenada em RAM (busca binária)
const char *sortedList[BLOCKLIST_COUNT];

// Cache de respostas DNS
struct CacheEntry {
  char     name[130];
  uint16_t qtype;
  uint32_t expires;
  uint16_t len;
  uint8_t  data[MAX_DNS_PKT];
};
CacheEntry cache[CACHE_SLOTS];
uint8_t cacheNext = 0;

// ============================================================
//  Utilidades
// ============================================================
int cmpCstr(const void *a, const void *b) {
  return strcmp(*(const char **)a, *(const char **)b);
}

bool suffixMatch(const char *d, const char *e) {
  size_t dl = strlen(d), el = strlen(e);
  if (!el) return false;
  if (dl == el) return strcmp(d, e) == 0;
  if (dl > el && d[dl - el - 1] == '.' && strcmp(d + (dl - el), e) == 0) return true;
  return false;
}

// Dá "hostname.local", devolve "local" (strip de um rótulo)
void stripLabel(char *d) {
  const char *dot = strchr(d, '.');
  if (!dot) { d[0] = 0; return; }
  memmove(d, dot + 1, strlen(dot + 1) + 1);
}

// Bloqueia se casa com algum domínio personalizado
bool inCustom(const char *name) {
  for (int i = 0; i < customCount; i++)
    if (suffixMatch(name, customArr[i].c_str())) return true;
  return false;
}

// Bloqueia se casa com a lista embutida (busca binária por sufixo)
bool inEmbedded(char *name) {
  char d[256];
  strncpy(d, name, sizeof(d) - 1);
  d[sizeof(d) - 1] = 0;
  while (d[0]) {
    const char *key = d;
    if (bsearch(&key, sortedList, BLOCKLIST_COUNT, sizeof(const char *), cmpCstr))
      return true;
    stripLabel(d);
  }
  return false;
}

bool isBlocked(const char *name) {
  return inCustom(name) || inEmbedded((char *)name);
}

String uptimeStr() {
  uint32_t s = millis() / 1000;
  char b[40];
  snprintf(b, sizeof(b), "%lud %luh %lum", (unsigned long)(s / 86400),
           (unsigned long)((s / 3600) % 24), (unsigned long)((s / 60) % 60));
  return String(b);
}

void loadCustomFromPrefs() {
  customCount = 0;
  String blob = prefs.getString("custom", "");
  int start = 0;
  while (start < (int)blob.length() && customCount < MAX_CUSTOM) {
    int nl = blob.indexOf('\n', start);
    if (nl < 0) nl = blob.length();
    String line = blob.substring(start, nl);
    line.trim();
    if (line.length()) customArr[customCount++] = line;
    start = nl + 1;
  }
}

void saveCustomToPrefs() {
  String blob = "";
  for (int i = 0; i < customCount; i++) blob += customArr[i] + "\n";
  prefs.putString("custom", blob);
}

bool validDomain(const String &d) {
  if (d.length() < 4 || d.length() > 253) return false;
  for (char c : d) {
    c = tolower(c);
    if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' || c == '-'))
      return false;
  }
  return d.indexOf('.') > 0;
}

// ============================================================
//  Núcleo DNS
// ============================================================
bool parseQuestion(uint8_t *b, int len, char *out, size_t outSize,
                   uint16_t *qtype, uint16_t *qclass, int *qEnd) {
  if (len < 17) return false;               // 12 cabeçalho + 4 pergunta + 1 rótulo mínimo
  int i = 12;
  size_t o = 0;
  while (true) {
    if (i >= len) return false;
    uint8_t l = b[i];
    if (l == 0) { i++; break; }
    if (l & 0xC0) return false;             // ponteiro de compressão na pergunta: inválido
    i++;
    if (i + l > len) return false;
    if (o + l + 2 > outSize) return false;
    memcpy(out + o, b + i, l);
    o += l;
    out[o++] = '.';
    i += l;
  }
  if (o < 2) return false;
  out[o - 1] = 0;                             // remove o ponto final
  if (i + 4 > len) return false;
  *qtype  = ((uint16_t)b[i] << 8) | b[i + 1];
  *qclass = ((uint16_t)b[i + 2] << 8) | b[i + 3];
  *qEnd = i + 4;
  return true;
}

void replyToClient(uint8_t *data, int len) {
  dnsSock.beginPacket(dnsSock.remoteIP(), dnsSock.remotePort());
  dnsSock.write(data, len);
  dnsSock.endPacket();
}

// Resposta "0.0.0.0" para A; resposta vazia para os demais tipos
// (AAAA vazio é essencial: senão o anúncio volta pelo IPv6!)
void sendBlockResponse(uint8_t *buf, int qEnd, uint16_t qtype) {
  if (qtype == 1) {                          // A -> 0.0.0.0
    if (qEnd + 16 > MAX_DNS_PKT) return;
    buf[2] = 0x81; buf[3] = 0x80;            // QR=1 RD=1 RA=1 RCODE=0
    buf[4] = 0; buf[5] = 1;                  // ANCOUNT = 1
    buf[6] = 0; buf[7] = 0; buf[8] = 0; buf[9] = 0;
    uint8_t *a = buf + qEnd;
    a[0] = 0xC0; a[1] = 0x0C;                // ponteiro para o nome
    a[2] = 0; a[3] = 1;                      // tipo A
    a[4] = 0; a[5] = 1;                      // classe IN
    a[6] = 0; a[7] = 0; a[8] = 0; a[9] = BLOCK_TTL;
    a[10] = 0; a[11] = 4;                    // tamanho do registro
    a[12] = 0; a[13] = 0; a[14] = 0; a[15] = 0;   // 0.0.0.0
    replyToClient(buf, qEnd + 16);
  } else {                                   // AAAA/HTTPS/etc. -> vazio
    buf[2] = 0x81; buf[3] = 0x80;
    buf[4] = 0; buf[5] = 0; buf[6] = 0; buf[7] = 0; buf[8] = 0; buf[9] = 0;
    replyToClient(buf, qEnd);
  }
}

void sendServfail(uint8_t *buf, int qEnd) {
  buf[2] = 0x81; buf[3] = 0x83;              // RCODE=3 (SERVFAIL)
  buf[4] = 0; buf[5] = 0; buf[6] = 0; buf[7] = 0; buf[8] = 0; buf[9] = 0;
  replyToClient(buf, qEnd);
}

CacheEntry *cacheFind(const char *name, uint16_t qtype) {
  uint32_t now = millis();
  for (int i = 0; i < CACHE_SLOTS; i++)
    if (cache[i].name[0] && cache[i].qtype == qtype &&
        now < cache[i].expires && strcmp(cache[i].name, name) == 0)
      return &cache[i];
  return nullptr;
}

void cacheInsert(const char *name, uint16_t qtype, uint8_t *data, int len, int reqQEnd) {
  CacheEntry &e = cache[cacheNext];
  cacheNext = (cacheNext + 1) % CACHE_SLOTS;
  strncpy(e.name, name, sizeof(e.name) - 1);
  e.name[sizeof(e.name) - 1] = 0;
  e.qtype = qtype;
  e.len = (uint16_t)len;
  memcpy(e.data, data, len);
  // TTL da primeira resposta (limitado a 5 min)
  uint32_t ttl = 60;
  uint16_t an = ((uint16_t)data[4] << 8) | data[5];
  if (an > 0 && len >= reqQEnd + 12) {
    uint32_t t = ((uint32_t)data[reqQEnd + 4] << 24) | ((uint32_t)data[reqQEnd + 5] << 16) |
                 ((uint32_t)data[reqQEnd + 6] << 8) | data[reqQEnd + 7];
    if (t > 0) ttl = t;
    if (ttl > 300) ttl = 300;
  }
  e.expires = millis() + ttl * 1000UL;
}

bool forwardQuery(uint8_t *buf, int len, const char *name, uint16_t qtype, int reqQEnd) {
  static uint8_t reply[MAX_DNS_PKT];
  uint16_t reqId = ((uint16_t)buf[0] << 8) | buf[1];
  IPAddress ups[2];
  bool ok[2];
  ok[0] = ups[0].fromString(cfgDns1);
  ok[1] = ups[1].fromString(cfgDns2);
  for (int t = 0; t < 2; t++) {
    if (!ok[t]) continue;
    fwdSock.beginPacket(ups[t], DNS_PORT);
    fwdSock.write(buf, len);
    fwdSock.endPacket();
    uint32_t t0 = millis();
    while (millis() - t0 < FWD_TIMEOUT_MS) {
      int n = fwdSock.parsePacket();
      if (n > 0) {
        int rl = fwdSock.read(reply, MAX_DNS_PKT);
        if (rl > 12 && (((uint16_t)reply[0] << 8) | reply[1]) == reqId) {
          replyToClient(reply, rl);
          cacheInsert(name, qtype, reply, rl, reqQEnd);
          return true;
        }
      }
      delay(2);
    }
  }
  return false;
}

void logBlocked(const char *name) {
  blockedLog[logIdx] = String(name) + " — " + uptimeStr();
  logIdx = (logIdx + 1) % 10;
}

void flashLed() {
  digitalWrite(LED_BUILTIN, HIGH);
  ledOffAt = millis() + 30;
}

void handleDnsPacket(uint8_t *buf, int len) {
  uint16_t flags = ((uint16_t)buf[2] << 8) | buf[3];
  if (flags & 0x8000) return;                       // já é resposta, ignora
  uint16_t qd = ((uint16_t)buf[4] << 8) | buf[5];
  if (qd == 0) return;
  char name[256];
  uint16_t qtype, qclass;
  int qEnd;
  if (!parseQuestion(buf, len, name, sizeof(name), &qtype, &qclass, &qEnd))
    return;
  for (char *p = name; *p; p++) *p = tolower((unsigned char)*p);
  stTotal++;
  if (isBlocked(name)) {
    stBlocked++;
    logBlocked(name);
    flashLed();
    sendBlockResponse(buf, qEnd, qtype);
    return;
  }
  CacheEntry *c = cacheFind(name, qtype);
  if (c) {
    static uint8_t out[MAX_DNS_PKT];
    memcpy(out, c->data, c->len);
    out[0] = buf[0]; out[1] = buf[1];              // atualiza o ID da consulta
    replyToClient(out, c->len);
    return;
  }
  if (!forwardQuery(buf, len, name, qtype, qEnd))
    sendServfail(buf, qEnd);
}

// ============================================================
//  Servidores web
// ============================================================
void sendJson(const String &j) {
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", j);
}

void handleStatus() {
  String j = "{";
  j += "\"ssid\":\"" + cfgSsid + "\",";
  j += "\"ip\":\"" + WiFi.localIP().toString() + "\",";
  j += "\"uptime\":\"" + uptimeStr() + "\",";
  j += "\"total\":" + String(stTotal) + ",";
  j += "\"blocked\":" + String(stBlocked) + ",";
  j += "\"dns1\":\"" + cfgDns1 + "\",\"dns2\":\"" + cfgDns2 + "\",";
  j += "\"embedded\":" + String(BLOCKLIST_COUNT) + ",";
  j += "\"log\":[";
  for (int i = 0; i < 10; i++) {
    String e = blockedLog[(logIdx + i) % 10];
    if (!e.length()) continue;
    if (j.endsWith("[")) j += "\"" + e + "\""; else j += ",\"" + e + "\"";
  }
  j += "]}";
  sendJson(j);
}

void handleDomains() {
  String j = "{\"count\":" + String(customCount) + ",\"list\":[";
  for (int i = 0; i < customCount; i++) {
    if (i) j += ",";
    j += "\"" + customArr[i] + "\"";
  }
  j += "]}";
  sendJson(j);
}

void handleAdd() {
  String d = server.arg("domain");
  d.trim();
  d.toLowerCase();
  if (!validDomain(d)) { sendJson("{\"ok\":false,\"msg\":\"domínio inválido\"}"); return; }
  for (int i = 0; i < customCount; i++)
    if (customArr[i] == d) { sendJson("{\"ok\":true}"); return; }
  if (customCount >= MAX_CUSTOM) { sendJson("{\"ok\":false,\"msg\":\"limite atingido\"}"); return; }
  customArr[customCount++] = d;
  saveCustomToPrefs();
  sendJson("{\"ok\":true}");
}

void handleDel() {
  String d = server.arg("domain");
  d.trim();
  d.toLowerCase();
  for (int i = 0; i < customCount; i++) {
    if (customArr[i] == d) {
      for (int k = i; k < customCount - 1; k++) customArr[k] = customArr[k + 1];
      customCount--;
      saveCustomToPrefs();
      break;
    }
  }
  sendJson("{\"ok\":true}");
}

void handleDnsCfg() {
  String d1 = server.arg("dns1"), d2 = server.arg("dns2");
  IPAddress t;
  if (d1.length() && t.fromString(d1)) { cfgDns1 = d1; prefs.putString("dns1", d1); }
  if (d2.length() && t.fromString(d2)) { cfgDns2 = d2; prefs.putString("dns2", d2); }
  sendJson("{\"ok\":true}");
}

void handleScan() {
  int n = WiFi.scanNetworks();
  String j = "{\"nets\":[";
  int written = 0;
  for (int i = 0; i < n; i++) {
    String s = WiFi.SSID(i);
    if (!s.length()) continue;
    bool dup = false;
    // evita duplicatas
    for (int k = 0; k < i; k++) if (WiFi.SSID(k) == s) { dup = true; break; }
    if (dup) continue;
    String esc = "";
    for (char c : s) { if (c == '"' || c == '\\') esc += '\\'; esc += c; }
    if (written++) j += ",";
    j += "\"" + esc + "\"";
  }
  j += "]}";
  WiFi.scanDelete();
  sendJson(j);
}

void handleSave() {
  String ssid = server.arg("ssid");
  ssid.trim();
  if (ssid.length() < 1 || ssid.length() > 32) { sendJson("{\"ok\":false}"); return; }
  prefs.putString("ssid", ssid);
  prefs.putString("pass", server.arg("pass"));
  if (server.arg("static") == "1") {
    IPAddress ip, gw, mask;
    if (ip.fromString(server.arg("ip")) && gw.fromString(server.arg("gw")) &&
        mask.fromString(server.arg("mask"))) {
      prefs.putBool("static", true);
      prefs.putString("ip", server.arg("ip"));
      prefs.putString("gw", server.arg("gw"));
      prefs.putString("mask", server.arg("mask"));
    } else {
      prefs.putBool("static", false);
    }
  } else {
    prefs.putBool("static", false);
  }
  sendJson("{\"ok\":true}");
  server.client().stop();
  delay(300);
  ESP.restart();
}

void handleReboot() {
  sendJson("{\"ok\":true}");
  server.client().stop();
  delay(300);
  ESP.restart();
}

void setupWebServer() {
  server.on("/", HTTP_GET, []() {
    if (mode == MODE_SETUP) server.send_P(200, "text/html", PAGE_SETUP);
    else server.send_P(200, "text/html", PAGE_DASH);
  });
  server.on("/api/status", HTTP_GET, handleStatus);
  server.on("/api/domains", HTTP_GET, handleDomains);
  server.on("/api/add", HTTP_POST, handleAdd);
  server.on("/api/del", HTTP_POST, handleDel);
  server.on("/api/dns", HTTP_POST, handleDnsCfg);
  server.on("/api/reboot", HTTP_POST, handleReboot);
  // rotas do modo setup
  server.on("/api/scan", HTTP_GET, handleScan);
  server.on("/api/save", HTTP_POST, handleSave);
  // portal cativo: qualquer hostname cai na página de configuração
  server.onNotFound([]() {
    if (mode == MODE_SETUP) server.sendHeader("Location", "http://192.168.4.1/");
    server.send(302, "text/plain", "");
  });
  server.begin();
}

// ============================================================
//  Wi-Fi
// ============================================================
void startSetupPortal() {
  mode = MODE_SETUP;
  WiFi.mode(WIFI_AP);
  WiFi.softAP(SETUP_SSID);
  portalDns.start(DNS_PORT, "*", WiFi.softAPIP());
  dnsSock.stop();
  Serial.printf("Modo setup: conecte-se a \"%s\" e abra http://192.168.4.1\n", SETUP_SSID);
}

void connectWiFi() {
  WiFi.mode(WIFI_STA);
  if (cfgStatic) {
    IPAddress dns1, dns2;
    dns1.fromString(cfgDns1);
    dns2.fromString(cfgDns2);
    WiFi.config(cfgIp, cfgGw, cfgMask, dns1, dns2);
  }
  WiFi.begin(cfgSsid.c_str(), cfgPass.c_str());
  WiFi.setAutoReconnect(true);
  wifiFailStart = millis();
}

void loadConfig() {
  cfgSsid   = prefs.getString("ssid", "");
  cfgPass   = prefs.getString("pass", "");
  cfgDns1   = prefs.getString("dns1", "8.8.8.8");
  cfgDns2   = prefs.getString("dns2", "1.1.1.1");
  cfgStatic = prefs.getBool("static", false);
  cfgIp.fromString(prefs.getString("ip", ""));
  cfgGw.fromString(prefs.getString("gw", ""));
  cfgMask.fromString(prefs.getString("mask", "255.255.255.0"));
}

// ============================================================
//  setup / loop
// ============================================================
void setup() {
  Serial.begin(115200);
  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, LOW);

  prefs.begin("homeblock", false);
  loadConfig();
  loadCustomFromPrefs();

  // ordena a lista embutida em RAM p/ busca binária
  for (int i = 0; i < BLOCKLIST_COUNT; i++) sortedList[i] = BLOCKLIST[i];
  qsort(sortedList, BLOCKLIST_COUNT, sizeof(const char *), cmpCstr);

  if (cfgSsid.length() == 0) {
    startSetupPortal();
  } else {
    connectWiFi();
    mode = MODE_CONNECTING;
  }

  setupWebServer();
  Serial.println("HomeBlock iniciado.");
}

void loop() {
  server.handleClient();

  if (mode == MODE_SETUP) {
    portalDns.processNextRequest();
    return;
  }

  // LED de bloqueio
  if (ledOffAt && millis() > ledOffAt) { digitalWrite(LED_BUILTIN, LOW); ledOffAt = 0; }

  if (WiFi.status() != WL_CONNECTED) {
    if (mode == MODE_RUNNING) { mode = MODE_CONNECTING; wifiFailStart = millis(); }
    // 5 minutos sem conectar -> abre a rede de configuração (recuperação)
    if (millis() - wifiFailStart > RECOVERY_MS) startSetupPortal();
    delay(20);
    return;
  }

  if (mode != MODE_RUNNING) {
    mode = MODE_RUNNING;
    Serial.printf("Conectado! IP: %s\n", WiFi.localIP().toString().c_str());
    if (!dnsSock.begin(DNS_PORT)) Serial.println("ERRO: porta 53 ocupada!");
    if (MDNS.begin("homeblock")) MDNS.addService("http", "tcp", 80);
  }

  int n = dnsSock.parsePacket();
  if (n > 0) {
    static uint8_t buf[MAX_DNS_PKT];
    int len = dnsSock.read(buf, MAX_DNS_PKT);
    if (len > 12) handleDnsPacket(buf, len);
  }
}
