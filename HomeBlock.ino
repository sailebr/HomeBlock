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
 *     Protegido por HTTP Basic Auth (usuário: admin).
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
#include <esp_system.h>
#include "dns_protocol.h"
#include "blocklist.h"
#include "web_pages.h"
#include "list_store.h"
#include "telemetry.h"
#include "encrypted_dns.h"
#include "ota_guard.h"
#include "ipv6_dns.h"

// ------------------ Constantes ------------------
#define DNS_PORT         53
#define MAX_DNS_PKT      4096      // limite TCP
#define MAX_UDP_PKT      1232
#define HB_REVISION      "1.0 R04"
#ifndef HB_COMMIT_TOKEN
#define HB_COMMIT_TOKEN sem-git
#endif
#define HB_STRINGIFY1(x) #x
#define HB_STRINGIFY(x) HB_STRINGIFY1(x)
#define HB_COMMIT HB_STRINGIFY(HB_COMMIT_TOKEN)
#define BLOCK_TTL        60        // TTL da resposta 0.0.0.0 (segundos)
#define FWD_TIMEOUT_MS   1200       // timeout por upstream (era 1200)
#define MAX_CUSTOM       150       // domínios personalizados
// Cache ampliado em PSRAM, fallback seguro em RAM
#define CACHE_SLOTS      128         // entradas de cache (era 16; poupa RAM)
#define RECOVERY_MS      300000UL  // 5 min sem Wi-Fi -> abre rede de setup
#ifndef LED_BUILTIN
#define LED_BUILTIN 2
#endif
#define SETUP_SSID       "HomeBlock-Setup"

// ------------------ Objetos ------------------
Preferences prefs;
WebServer  server(80);
WiFiUDP    dnsSock;   // recebe as consultas DNS (porta 53)
WiFiServer tcpDns(DNS_PORT);
WiFiClient *activeTcp = nullptr;
IPAddress activeIp;
uint16_t activePort = 0;
uint16_t activeUdpLimit=512;
WiFiUDP    fwdSock;   // encaminha consultas ao DNS de saída
DNSServer  portalDns; // só no modo setup (portal cativo)

// ------------------ Configuração salva ------------------
String  cfgSsid = "", cfgPass = "", cfgDns1 = "8.8.8.8", cfgDns2 = "1.1.1.1";
bool    cfgStatic = false;
IPAddress cfgIp, cfgGw, cfgMask;
String  cfgUser = "admin", cfgPassWeb = "", cfgPassAP = "";
bool storageOk = false;
uint32_t setupStarted = 0;
uint32_t lastAuthFail = 0;
uint8_t authFailures = 0;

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
  char     name[256];
  uint16_t qtype;
  uint32_t insertedAt;   // momento da inserção (para decrementar TTL)
  uint32_t ttlMs;       // duração máxima de cache
  uint16_t len;
  uint8_t  data[MAX_UDP_PKT];
};
CacheEntry fallbackCache[8];
CacheEntry *cache=fallbackCache;
uint16_t cacheSlots=8;
uint16_t cacheNext = 0;

// ============================================================
//  Utilidades gerais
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

void stripLabel(char *d) {
  const char *dot = strchr(d, '.');
  if (!dot) { d[0] = 0; return; }
  memmove(d, dot + 1, strlen(dot + 1) + 1);
}

bool sameSubnet(const IPAddress &a, const IPAddress &b, const IPAddress &m) {
  return ((a[0] & m[0]) == (b[0] & m[0])) &&
         ((a[1] & m[1]) == (b[1] & m[1])) &&
         ((a[2] & m[2]) == (b[2] & m[2])) &&
         ((a[3] & m[3]) == (b[3] & m[3]));
}

// ============================================================
//  Auth + defesa CSRF
// ============================================================
bool lanPeer(const IPAddress &peer) {
  IPAddress own=WiFi.localIP(), mask=WiFi.subnetMask();
  return WiFi.status()==WL_CONNECTED && uint32_t(own)!=0 && uint32_t(mask)!=0 &&
    uint32_t(peer)!=0 && peer[0]!=127 && peer[0]<224 && peer!=own && sameSubnet(peer,own,mask);
}
bool setupPeer() {
  return mode==MODE_SETUP && sameSubnet(server.client().remoteIP(),WiFi.softAPIP(),IPAddress(255,255,255,0));
}
bool validHost() {
  String h=server.hostHeader(); h.toLowerCase();
  String ip=(mode==MODE_SETUP?WiFi.softAPIP():WiFi.localIP()).toString();
  return h==ip||h==ip+":80"||(mode==MODE_RUNNING&&(h=="homeblock.local"||h=="homeblock.local:80"));
}
bool requireAuth() {
  if(mode!=MODE_RUNNING||!lanPeer(server.client().remoteIP())||!validHost()){
    server.send(403,"text/plain","Acesso restrito");return false;
  }
  if(authFailures>=5 && millis()-lastAuthFail<30000UL){
    server.send(429,"text/plain","Aguarde 30 segundos");return false;
  }
  if(millis()-lastAuthFail>=30000UL)authFailures=0;
  server.sendHeader("Cache-Control","no-store");
  server.sendHeader("X-Frame-Options","DENY");
  server.sendHeader("X-Content-Type-Options","nosniff");
  if(cfgPassWeb.length()>=16&&server.authenticate(cfgUser.c_str(),cfgPassWeb.c_str())){
    authFailures=0;return true;
  }
  ++authFailures;lastAuthFail=millis();
  server.requestAuthentication(BASIC_AUTH,"HomeBlock","Login necessario");return false;
}
bool originOk() {
  if(!validHost()||server.header("X-HomeBlock")!="1")return false;
  String o=server.header("Origin");
  String ip=(mode==MODE_SETUP?WiFi.softAPIP():WiFi.localIP()).toString();
  return !o.length()||o=="http://"+ip||o=="http://"+ip+":80"||
    (mode==MODE_RUNNING&&(o=="http://homeblock.local"||o=="http://homeblock.local:80"));
}
String randomPassword() {
  char pw[33];
  for(int i=0;i<4;++i)snprintf(pw+8*i,9,"%08lx",(unsigned long)esp_random());
  return String(pw);
}
String jsonString(const String &s) {
  String out="\"";
  for(unsigned i=0;i<s.length();++i){
    uint8_t c=s[i];
    if(c=='"'||c=='\\'){out+='\\';out+=char(c);}
    else if(c<32){char buf[7];snprintf(buf,sizeof buf,"\\u%04x",unsigned(c));out+=buf;}
    else out+=char(c);
  }
  return out+"\"";
}
void clearCache(){for(uint16_t i=0;i<cacheSlots;i++)cache[i].name[0]=0;}


// ============================================================
//  Bloqueio
// ============================================================
bool inCustom(const char *name) {
  for (int i = 0; i < customCount; i++)
    if (suffixMatch(name, customArr[i].c_str())) return true;
  return false;
}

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

bool isBlocked(const char *name);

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

bool saveCustomToPrefs() {
  String blob = "";
  for (int i = 0; i < customCount; i++) blob += customArr[i] + "\n";
  if(!blob.length())return !prefs.isKey("custom")||prefs.remove("custom");
  return prefs.putString("custom",blob)==blob.length();
}

bool validDomain(const String &d) {
  if (d.length() < 4 || d.length() > 253 || d[0]=='.' || d[d.length()-1]=='.') return false;
  int label=0;
  for (char c : d) {
    c = tolower((unsigned char)c);
    if(c=='.'){if(!label)return false;label=0;}else if(++label>63)return false;
    if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' || c == '-'))
      return false;
  }
  return d.indexOf('.') > 0;
}

#include "policy_store.h"
bool isBlocked(const char *name){return !allowedDomain(name)&&(inCustom(name)||inEmbedded((char *)name)||HBList::contains(name));}

// ============================================================
//  Núcleo DNS
// ============================================================
bool replyToClientTo(const IPAddress &ip,uint16_t port,const uint8_t *data,int len){
  if(!data||len<12||len>MAX_UDP_PKT||!port||!dnsSock.beginPacket(ip,port))return false;
  return dnsSock.write(data,len)==size_t(len)&&dnsSock.endPacket()==1;
}
bool replyToClient(uint8_t *data,int len){
  if(HBv6::tcp())return HBv6::reply(data,len);
  if(activeTcp){
    uint8_t size[2];HB::w16(size,len);
    return activeTcp->write(size,2)==2&&activeTcp->write(data,len)==size_t(len);
  }
  if(len>activeUdpLimit){
    char n[256];uint16_t t,c;int qEnd;
    if(!HB::parseQuestion(data,len,n,sizeof n,&t,&c,&qEnd))return false;
    HB::responseHeader(data,0,true);len=qEnd;
  }
  if(HBv6::active())return HBv6::reply(data,len);
  return replyToClientTo(activeIp,activePort,data,len);
}
void sendBlockResponse(uint8_t *buf,int qEnd,uint16_t qtype,const char *name){
  int len=HB::blockedResponse(buf,qEnd,MAX_DNS_PKT,name,qtype,BLOCK_TTL);
  if(len)replyToClient(buf,len);
}
void sendServfail(uint8_t *buf,int qEnd){HB::responseHeader(buf,2);replyToClient(buf,qEnd);}


// ============================================================
//  Cache DNS
// ============================================================
CacheEntry *cacheFind(const char *name,uint16_t qtype){
  for(uint16_t i=0;i<cacheSlots;i++){auto &e=cache[i];if(e.name[0]&&e.qtype==qtype&&millis()-e.insertedAt<e.ttlMs&&strcmp(e.name,name)==0)return &e;}
  return nullptr;
}
void cacheInsert(const char *name,uint16_t qtype,uint8_t *data,int len){
  uint32_t ttl;
  if(len>MAX_UDP_PKT||!HB::cacheTtls(data,len,false,0,ttl))return;
  CacheEntry &e=cache[cacheNext];cacheNext=(cacheNext+1)%cacheSlots;
  strcpy(e.name,name);e.qtype=qtype;e.len=len;e.insertedAt=millis();e.ttlMs=ttl*1000UL;
  memcpy(e.data,data,len);
}
bool serveFromCache(CacheEntry *c,const uint8_t *query,int qEnd){
  uint8_t out[MAX_UDP_PKT];memcpy(out,c->data,c->len);HB::w16(out,HB::u16(query));
  memcpy(out+12,query+12,qEnd-12);
  uint32_t minimum;
  if(!HB::cacheTtls(out,c->len,true,(millis()-c->insertedAt)/1000,minimum))return false;
  return replyToClient(out,c->len);
}
bool readExact(WiFiClient &c,uint8_t *p,size_t len){
  unsigned long start=millis();size_t pos=0;
  while(pos<len&&millis()-start<FWD_TIMEOUT_MS){
    if(c.available()){int n=c.read(p+pos,len-pos);if(n>0)pos+=n;}
    else if(!c.connected())break;
    else delay(1);
  }
  return pos==len;
}
int forwardTcp(IPAddress ip,uint8_t *buf,int len,uint8_t *reply){
  WiFiClient c;if(!c.connect(ip,DNS_PORT,FWD_TIMEOUT_MS))return 0;
  uint8_t prefix[2];HB::w16(prefix,len);
  if(c.write(prefix,2)!=2||c.write(buf,len)!=size_t(len)||!readExact(c,prefix,2)){c.stop();return 0;}
  int n=HB::u16(prefix);bool ok=n>=17&&n<=MAX_DNS_PKT&&readExact(c,reply,n);
  c.stop();return ok?n:0;
}
int forwardUdp(IPAddress ip,uint8_t *buf,int len,uint8_t *reply,uint16_t id,const char *name,uint16_t type,uint16_t cls){
  fwdSock.stop();
  if(!fwdSock.begin(0))return 0;
  if(!fwdSock.beginPacket(ip,DNS_PORT)||fwdSock.write(buf,len)!=size_t(len)||!fwdSock.endPacket()){fwdSock.stop();return 0;}
  uint32_t start=millis();
  while(millis()-start<FWD_TIMEOUT_MS){
    int n=fwdSock.parsePacket();
    if(n>0){
      bool src=fwdSock.remoteIP()==ip&&fwdSock.remotePort()==DNS_PORT;
      int got=n<=MAX_DNS_PKT?fwdSock.read(reply,n):0;
      if(src&&got==n&&HB::matching(reply,got,id,name,type,cls)){fwdSock.stop();return got;}
      fwdSock.flush();
    }
    delay(1);
  }
  fwdSock.stop();return 0;
}
bool forwardQuery(uint8_t *buf,int len,const char *name,uint16_t qtype,uint16_t cls,bool cacheable,int qEnd){
  static uint8_t reply[MAX_DNS_PKT];uint16_t original=HB::u16(buf);
  if(useDot){
    for(int provider=0;provider<2;provider++){if(!HBTls::available(provider))continue;uint16_t id=uint16_t(esp_random());HB::w16(buf,id);int n=HBTls::query(provider,buf,len,reply,MAX_DNS_PKT);HB::w16(buf,original);
      if(n&&HB::matching(reply,n,id,name,qtype,cls)&&((reply[3]&15)!=2)&&((reply[3]&15)!=5)){HB::w16(reply,original);memcpy(reply+12,buf+12,qEnd-12);if(cacheable)cacheInsert(name,qtype,reply,n);return replyToClient(reply,n);}
      HBTls::failed(provider);HBTls::close();
    }return false; // nunca degrada automaticamente para DNS aberto
  }
  String servers[]={cfgDns1,cfgDns2};
  for(auto &host:servers){
    IPAddress ip;if(!ip.fromString(host)||ip==WiFi.localIP()||uint32_t(ip)==0)continue;
    uint16_t id=uint16_t(esp_random());HB::w16(buf,id);
    int n=(activeTcp||HBv6::tcp())?forwardTcp(ip,buf,len,reply):forwardUdp(ip,buf,len,reply,id,name,qtype,cls);
    HB::w16(buf,original);
    if(n&&HB::matching(reply,n,id,name,qtype,cls)){
      if((reply[3]&15)==2||(reply[3]&15)==5)continue;
      HB::w16(reply,original);
      memcpy(reply+12,buf+12,qEnd-12);
      if(cacheable)cacheInsert(name,qtype,reply,n);
      return replyToClient(reply,n);
    }
  }
  return false;
}


// ============================================================
//  Log + LED
// ============================================================
void logBlocked(const char *name) {
  blockedLog[logIdx] = String(name) + " — " + uptimeStr();
  logIdx = (logIdx + 1) % 10;
}

void flashLed() {
  digitalWrite(LED_BUILTIN, HIGH);
  ledOffAt = millis() + 30;
}

// ============================================================
//  Processamento de pacote DNS
// ============================================================
void handleDnsPacket(uint8_t *buf,int len){
  if((!HBv6::active()&&!lanPeer(activeIp))||!HB::queryHeader(buf,len))return;
  char name[256];uint16_t qtype,qclass;int qEnd;
  if(!HB::parseQuestion(buf,len,name,sizeof name,&qtype,&qclass,&qEnd))return;
  if(qclass!=1){HB::responseHeader(buf,5);replyToClient(buf,qEnd);return;}
  if(!HB::udpBudget(buf,len,qEnd,activeUdpLimit))return;
  stTotal++;uint32_t begun=millis();
  String source=HBv6::active()?HBv6::peerText():activeIp.toString();
  if(isBlocked(name)){stBlocked++;logBlocked(name);flashLed();sendBlockResponse(buf,qEnd,qtype,name);HBTelemetry::record(source,true,false,millis()-begun);return;}
  bool cacheable=HB::cacheableQuery(buf,len,qEnd);
  if(cacheable){CacheEntry *c=cacheFind(name,qtype);if(c&&serveFromCache(c,buf,qEnd)){HBTelemetry::record(source,false,false,millis()-begun);return;}}
  bool ok=forwardQuery(buf,len,name,qtype,qclass,cacheable,qEnd);if(!ok)sendServfail(buf,qEnd);HBTelemetry::record(source,false,!ok,millis()-begun);
}


// ============================================================
//  Servidor web — respostas
// ============================================================
void sendJson(const String &j) {
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", j);
}

void handleStatus() {
  String j = "{";
  j += "\"ssid\":" + jsonString(cfgSsid) + ",";
  j += "\"ip\":\"" + WiFi.localIP().toString() + "\",";
  j += "\"uptime\":\"" + uptimeStr() + "\",\"revision\":\"" HB_REVISION "\",";
  j += "\"commit\":\"" HB_COMMIT "\",";
  j += "\"total\":" + String(stTotal) + ",";
  j += "\"blocked\":" + String(stBlocked) + ",";
  j += "\"dns1\":\"" + cfgDns1 + "\",\"dns2\":\"" + cfgDns2 + "\",";
  j += "\"embedded\":" + String(BLOCKLIST_COUNT) + ",";
  j += "\"log\":[";
  for (int i = 0; i < 10; i++) {
    String e = blockedLog[(logIdx + i) % 10];
    if (!e.length()) continue;
    if (!j.endsWith("[")) j += ","; j += jsonString(e);
  }
  j += "]}";
  sendJson(j);
}

void handleNetwork(){
  HBv6::refreshAddresses();
  String j="{";
  j+="\"ipv4\":"+jsonString(WiFi.localIP().toString());
  j+=",\"gateway\":"+jsonString(WiFi.gatewayIP().toString());
  j+=",\"mask\":"+jsonString(WiFi.subnetMask().toString());
  j+=",\"addressMode\":"+jsonString(cfgStatic?"IP fixo":"DHCP");
  j+=",\"routerDns1\":"+jsonString(WiFi.dnsIP(0).toString());
  j+=",\"routerDns2\":"+jsonString(WiFi.dnsIP(1).toString());
  j+=",\"rssi\":"+String(WiFi.RSSI());
  j+=",\"ipv6\":"+HBv6::addressJson();
  j+=",\"udp6\":"+String(HBv6::udp>=0?"true":"false");
  j+=",\"tcp6\":"+String(HBv6::listener>=0?"true":"false");
  j+=",\"queries6\":"+String(HBv6::udpQueries+HBv6::tcpQueries);
  j+=",\"rejected6\":"+String(HBv6::rejected);
  j+=",\"dot\":"+String(useDot?"true":"false");
  j+=",\"clock\":"+String(time(nullptr)>1700000000?"true":"false");
  j+=",\"fs\":"+String(HBList::mounted?"true":"false");
  j+=",\"psram\":"+String(ESP.getPsramSize());
  j+=",\"failures\":"+String(HBTelemetry::failures);
  j+=",\"queries\":"+String(stTotal);
  sendJson(j+"}");
}

void handleDomains() {
  String j = "{\"count\":" + String(customCount) + ",\"list\":[";
  for (int i = 0; i < customCount; i++) {
    if (i) j += ",";
    j += jsonString(customArr[i]);
  }
  j += "]}";
  sendJson(j);
}

void handleAdd() {
  if(!HBList::mounted){sendJson("{\"ok\":false,\"msg\":\"LittleFS indisponivel\"}");return;}
  if (!originOk()) { sendJson("{\"ok\":false,\"msg\":\"origin\"}"); return; }
  String d = server.arg("domain");
  d.trim();
  d.toLowerCase();
  if (!normalize(d)) { sendJson("{\"ok\":false,\"msg\":\"dominio invalido\"}"); return; }
  for (int i = 0; i < customCount; i++)
    if (customArr[i] == d) { sendJson("{\"ok\":true}"); return; }
  if (customCount >= MAX_CUSTOM) { sendJson("{\"ok\":false,\"msg\":\"limite atingido\"}"); return; }
  customArr[customCount++] = d;
  if(!persistPolicy(exportPolicy())){customArr[--customCount]="";sendJson("{\"ok\":false,\"msg\":\"falha LittleFS\"}");return;}
  clearCache();
  sendJson("{\"ok\":true}");
}

void handleDel() {
  if(!HBList::mounted){sendJson("{\"ok\":false,\"msg\":\"LittleFS indisponivel\"}");return;}
  if (!originOk()) { sendJson("{\"ok\":false,\"msg\":\"origin\"}"); return; }
  String d = server.arg("domain");
  d.trim();
  d.toLowerCase();
  for (int i = 0; i < customCount; i++) {
    if (customArr[i] == d) {
      for (int k = i; k < customCount - 1; k++) customArr[k] = customArr[k + 1];
      customCount--;
      if(!persistPolicy(exportPolicy())){for(int k=customCount;k>i;k--)customArr[k]=customArr[k-1];customArr[i]=d;customCount++;sendJson("{\"ok\":false,\"msg\":\"falha LittleFS\"}");return;}
      clearCache();
      break;
    }
  }
  sendJson("{\"ok\":true}");
}

void handleDnsCfg() {
  if(!originOk()){server.send(403,"application/json","{\"ok\":false}");return;}
  String d1=server.arg("dns1"),d2=server.arg("dns2");IPAddress a,b;
  if(!a.fromString(d1)||!b.fromString(d2)||!uint32_t(a)||!uint32_t(b)||
     a==WiFi.localIP()||b==WiFi.localIP()||a[0]>=224||b[0]>=224||a[0]==127||b[0]==127){
    sendJson("{\"ok\":false,\"msg\":\"DNS invalido\"}");return;}
  String old1=cfgDns1,old2=cfgDns2;cfgDns1=d1;cfgDns2=d2;
  if(!persistPolicy(exportPolicy())){cfgDns1=old1;cfgDns2=old2;sendJson("{\"ok\":false,\"msg\":\"falha LittleFS\"}");return;}
  clearCache();HBTls::close();sendJson("{\"ok\":true}");
}

void handleScan() {
  int n = WiFi.scanNetworks();
  String j = "{\"nets\":[";
  int written = 0;
  for (int i = 0; i < n; i++) {
    String s = WiFi.SSID(i);
    if (!s.length()) continue;
    bool dup = false;
    for (int k = 0; k < i; k++) if (WiFi.SSID(k) == s) { dup = true; break; }
    if (dup) continue;
    if (written++) j += ",";
    j += jsonString(s);
  }
  j += "]}";
  WiFi.scanDelete();
  sendJson(j);
}

void handleSave() {
  if(!storageOk){sendJson("{\"ok\":false,\"msg\":\"NVS indisponivel\"}");return;}
  String ssid=server.arg("ssid"),pass=server.arg("pass");
  if(!ssid.length()||ssid.length()>32||(pass.length()&&pass.length()<8)||pass.length()>63){
    sendJson("{\"ok\":false,\"msg\":\"SSID ou senha invalida\"}");return;}
  bool fixed=server.arg("static")=="1";IPAddress ip,gw,mask;
  if(fixed){
    if(!ip.fromString(server.arg("ip"))||!gw.fromString(server.arg("gw"))||!mask.fromString(server.arg("mask"))||
       !uint32_t(ip)||!uint32_t(gw)||!uint32_t(mask)||ip==gw||!sameSubnet(ip,gw,mask)){
      sendJson("{\"ok\":false,\"msg\":\"IP, gateway ou mascara invalidos\"}");return;}
    uint32_t m=(uint32_t(mask[0])<<24)|(uint32_t(mask[1])<<16)|(uint32_t(mask[2])<<8)|mask[3];
    uint32_t host=(uint32_t(ip[0])<<24)|(uint32_t(ip[1])<<16)|(uint32_t(ip[2])<<8)|ip[3];
    uint32_t inv=~m;
    if((inv&(inv+1))||inv<3||(host&inv)==0||(host&inv)==inv||ip[0]>=224||ip[0]==127){
      sendJson("{\"ok\":false,\"msg\":\"Endereco IP ou mascara invalidos\"}");return;}
    if(prefs.putString("ip",ip.toString())!=ip.toString().length()||
       prefs.putString("gw",gw.toString())!=gw.toString().length()||
       prefs.putString("mask",mask.toString())!=mask.toString().length()){
      sendJson("{\"ok\":false,\"msg\":\"falha NVS\"}");return;}
  }
  if(!prefs.putBool("static",fixed)||prefs.putString("pass",pass)!=pass.length()||
     prefs.putString("ssid",ssid)!=ssid.length()){
    sendJson("{\"ok\":false,\"msg\":\"falha NVS\"}");return;}
  sendJson("{\"ok\":true}");delay(300);ESP.restart();
}

void handleReboot() {
  if (!originOk()) { sendJson("{\"ok\":false,\"msg\":\"origin\"}"); return; }
  sendJson("{\"ok\":true}");
  server.client().stop();
  delay(300);
  ESP.restart();
}

#include "maintenance_web.h"
void setupWebServer() {
  static const char *headers[]={"Origin","X-HomeBlock"};
  server.collectHeaders(headers,2);
  server.on("/", HTTP_GET, []() {
    if (mode == MODE_SETUP) {
      if(!setupPeer()||!validHost()){server.sendHeader("Location","http://192.168.4.1/");server.send(302,"text/plain","");return;}
      server.sendHeader("Cache-Control","no-store");
      server.sendHeader("X-Frame-Options","DENY");
      server.send_P(200, "text/html", PAGE_SETUP);
    } else {
      if (!requireAuth()) return;
      server.send_P(200, "text/html", PAGE_DASH);
    }
  });

  server.on("/api/status", HTTP_GET, []() {
    if (!requireAuth()) return;
    handleStatus();
  });
  server.on("/api/network", HTTP_GET, [](){if(requireAuth())handleNetwork();});
  server.on("/api/domains", HTTP_GET, []() {
    if (!requireAuth()) return;
    handleDomains();
  });
  server.on("/api/add", HTTP_POST, []() {
    if (!requireAuth()) return;
    handleAdd();
  });
  server.on("/api/del", HTTP_POST, []() {
    if (!requireAuth()) return;
    handleDel();
  });
  server.on("/api/dns", HTTP_POST, []() {
    if (!requireAuth()) return;
    handleDnsCfg();
  });
  server.on("/api/reboot", HTTP_POST, []() {
    if (!requireAuth()) return;
    handleReboot();
  });

  // Rotas exclusivas do modo setup (em RUNNING viram 404)
  server.on("/api/scan", HTTP_GET, []() {
    if (!setupPeer()||!validHost()) { server.send(404, "text/plain", "not found"); return; }
    handleScan();
  });
  server.on("/api/save", HTTP_POST, []() {
    if (!setupPeer()||!validHost()) { server.send(404, "text/plain", "not found"); return; }
    if(!originOk()){server.send(403,"application/json","{\"ok\":false}");return;}
    handleSave();
  });

  registerMaintenance();
  server.onNotFound([]() {
    if (mode == MODE_SETUP) {
      server.sendHeader("Location", "http://192.168.4.1/");
      server.send(302, "text/plain", "");
    } else {
      server.send(404, "text/plain", "not found");
    }
  });
  server.begin();
}

// ============================================================
//  Wi-Fi
// ============================================================
void startSetupPortal() {
  HBv6::stop();MDNS.end();HBTls::close();clearCache();
  dnsSock.stop();tcpDns.end();fwdSock.stop();portalDns.stop();
  WiFi.mode(WIFI_AP);
  if(!storageOk||cfgPassAP.length()<16||!WiFi.softAP(SETUP_SSID,cfgPassAP.c_str())){
    Serial.println("Falha ao iniciar AP seguro.");WiFi.mode(WIFI_OFF);mode=MODE_SETUP;setupStarted=millis();return;
  }
  mode=MODE_SETUP;setupStarted=millis();
  portalDns.start(DNS_PORT,"*",WiFi.softAPIP());
  Serial.printf("Modo setup: %s | senha: %s\n",SETUP_SSID,cfgPassAP.c_str());
  Serial.println("Abra http://192.168.4.1 no navegador");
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

  cfgUser=prefs.getString("webuser","admin");if(!cfgUser.length())cfgUser="admin";
  cfgPassWeb=prefs.getString("webpass","");
  cfgPassAP=prefs.getString("appass","");
  // Migra senhas antigas de 8 hex e AP derivado de MAC. Nenhuma senha padrão.
  if(cfgPassWeb.length()<16){cfgPassWeb=randomPassword();if(prefs.putString("webpass",cfgPassWeb)!=cfgPassWeb.length())cfgPassWeb="";}
  if(cfgPassAP.length()<16){cfgPassAP=randomPassword();if(prefs.putString("appass",cfgPassAP)!=cfgPassAP.length())cfgPassAP="";}
}


// ============================================================
//  setup / loop
// ============================================================
void setup() {
  Serial.begin(115200);
  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, LOW);

  WiFi.mode(WIFI_STA);
  storageOk=prefs.begin("homeblock",false);
  if(storageOk)loadConfig();
  else Serial.println("NVS indisponivel; configuracao bloqueada");
  if(storageOk)loadCustomFromPrefs();
  if(psramFound()){auto *p=(CacheEntry*)heap_caps_calloc(CACHE_SLOTS,sizeof(CacheEntry),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);if(p){cache=p;cacheSlots=CACHE_SLOTS;}}
  // Normaliza entradas antigas que eram menos estritamente validadas.
  int w=0;for(int i=0;i<customCount;i++){String d=customArr[i];if(normalize(d))customArr[w++]=d;}customCount=w;
  HBList::begin();loadPolicy();

  for (int i = 0; i < BLOCKLIST_COUNT; i++) sortedList[i] = BLOCKLIST[i];
  qsort(sortedList, BLOCKLIST_COUNT, sizeof(const char *), cmpCstr);

  if (cfgSsid.length() == 0) {
    startSetupPortal();
  } else {
    connectWiFi();
    mode = MODE_CONNECTING;
  }

  setupWebServer();
  Serial.println("HomeBlock " HB_REVISION " | " HB_COMMIT " iniciado.");
  Serial.printf("Painel web (RUNNING): usuario=%s senha=%s\n",
                cfgUser.c_str(), cfgPassWeb.c_str());
}

void loop() {
  server.handleClient();
  maintenanceTick();
  HBTelemetry::tick(HBList::mounted,stTotal,stBlocked);
  if(HBList::changed.exchange(false))clearCache();

  if (mode == MODE_SETUP) {
    portalDns.processNextRequest();
    if(millis()-setupStarted>=900000UL){portalDns.stop();WiFi.softAPdisconnect(true);WiFi.mode(WIFI_OFF);setupStarted=millis();Serial.println("Setup expirado. Reinicie fisicamente para reabrir.");}
    delay(1);return;
  }

  if (ledOffAt && millis() > ledOffAt) { digitalWrite(LED_BUILTIN, LOW); ledOffAt = 0; }

  if (WiFi.status() != WL_CONNECTED) {
    if (mode == MODE_RUNNING) { HBv6::stop();dnsSock.stop();tcpDns.end();MDNS.end();HBTls::close();clearCache();mode = MODE_CONNECTING; wifiFailStart = millis(); }
    if (millis() - wifiFailStart > RECOVERY_MS) startSetupPortal();
    delay(20);
    return;
  }

  if (mode != MODE_RUNNING) {
    mode = MODE_RUNNING;
    HBTelemetry::reconnects++;
    configTime(0,0,"162.159.200.1","216.239.35.0");
    Serial.printf("Conectado! IP: %s\n", WiFi.localIP().toString().c_str());
    Serial.printf("Painel: http://%s\n",WiFi.localIP().toString().c_str());
    if (!dnsSock.begin(DNS_PORT)){Serial.println("ERRO: porta 53 ocupada!");mode=MODE_CONNECTING;delay(1000);return;}
    tcpDns.begin();HBv6::begin();
    if (MDNS.begin("homeblock")) MDNS.addService("http", "tcp", 80);
  }

  if(autoLists&&!HBList::busy&&time(nullptr)>1700000000&&(HBList::lastAttempt==0||millis()-HBList::lastAttempt>=86400000UL))HBList::request();
  static uint8_t buf[MAX_DNS_PKT];
  int n=dnsSock.parsePacket();
  if(n>0){
    activeIp=dnsSock.remoteIP();activePort=dnsSock.remotePort();activeTcp=nullptr;
    if(n<=MAX_UDP_PKT&&dnsSock.read(buf,n)==n)handleDnsPacket(buf,n);
    else dnsSock.flush();
  }
  WiFiClient c=tcpDns.available();
  if(c){
    activeIp=c.remoteIP();activeTcp=&c;
    uint8_t prefix[2];
    if(lanPeer(activeIp)&&readExact(c,prefix,2)){
      int len=HB::u16(prefix);
      if(len>=17&&len<=MAX_DNS_PKT&&readExact(c,buf,len))handleDnsPacket(buf,len);
    }
    activeTcp=nullptr;c.stop();
  }
  HBv6::tick(handleDnsPacket);
  delay(1);


}
