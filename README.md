# 🛡️ HomeBlock

**Bloqueador de anúncios e rastreadores via DNS rodando em um ESP32.**
Filtra anúncios, rastreadores e telemetria em **toda a rede de casa** — celular, PC, Smart TV, console — sem instalar nada nos aparelhos.

> HomeBlock **1.0 R04** — alvo de homologação: ESP32-S3 N16R8 (16 MB Flash / 8 MB PSRAM). Outras placas e testes físicos precisam de validação específica.

---

## ✨ O que ele faz

- **Servidor DNS IPv4 e IPv6 UDP/TCP na porta 53** — domínios de anúncio recebem `0.0.0.0` na hora; o resto é encaminhado ao DNS de saída (Google/Cloudflare/Quad9, configurável) com **cache conservador de TTL de todos os registros de resposta**, DNS sobre TLS habilitado por padrão
- **145 redes de anúncio embutidas** — doubleclick, googlesyndication, taboola, criteo, telemetria de Samsung/LG/Roku/Windows, AdMob, etc.
- **Configuração central por DHCP** — reduz fugas de DNS conhecidas; DNS privado, DNS IPv6 alternativo, VPN e DoH próprio ainda podem contornar o filtro. Regras do roteador são independentes.
- **Painel web em português protegido por login** (HTTP Basic Auth) — estatísticas ao vivo, últimos bloqueios, domínios personalizados (bloqueie apps inteiros, ex.: `tiktokcdn.com`), troca de DNS de saída
- **LittleFS e PSRAM** — lista externa de até 60 mil entradas (limites de bytes também se aplicam), whitelist, cache de 128 entradas quando PSRAM disponível.
- **Manutenção** — atualização HTTPS diária optativa, estatísticas por IP, backup/restauração de políticas, OTA com autorização USB e monitoramento CSV.
- **Zero bibliotecas externas** — apenas o core `esp32 by Espressif Systems`
- **Reconexão automática** — IP fixo, recuperação após 5 min sem Wi‑Fi, AP WPA2 com janela de 15 min. A estabilidade 24/7 deve ser homologada.
- **Bloqueio por sufixo** — bloquear `doubleclick.net` derruba também `pubads.g.doubleclick.net`, e o IPv6 (AAAA) é bloqueado junto para não haver escape

## 🔐 Segurança

- **Painel protegido por HTTP Basic Auth** na LAN; senha aleatória de 32 caracteres em NVS. Senhas antigas curtas são migradas no primeiro boot da R02. Consulte o monitor serial USB e não compartilhe os logs. Bloqueio temporário após cinco falhas de login.
- **AP de setup WPA2** com senha aleatória e independente do MAC, persistida na NVS; modo de configuração separado das APIs administrativas. AP expira após 15 minutos; reabra pelo comando USB WIFI SETUP ou reinicie.
- **DNS UDP/TCP** limitado à sub-rede IPv4 local e a origens IPv6 link-local ou do mesmo /64 observado; validação do IP/porta do upstream UDP, ID aleatório e pergunta correspondente; consultas malformadas ou com várias perguntas são descartadas.
- **Proteção de escrita**: Host, Origin quando informado e cabeçalho X-HomeBlock; rotas de setup restritas ao AP. JSON escapado e ações com confirmação de resposta no painel.
- **Limites**: HTTP Basic não criptografa credenciais; O tráfego DNS entre clientes e ESP32 permanece UDP/TCP aberto; DNS de saída é TLS por padrão, sem fallback automático. O modo aberto pode ser escolhido explicitamente. Não exponha porta 53/80 à internet, não use em rede pública. Cache limitado a respostas positivas simples; UDP até 1232 B, TCP até 4096 B, uma consulta por conexão TCP; processamento ainda síncrono.

## 🖥️ Interface

**Painel** (`http://homeblock.local` ou o IP fixo) — estatísticas ao vivo, últimos bloqueios, domínios personalizados e DNS de saída. O navegador pede **usuário `admin` e a senha gerada no primeiro boot** (veja o Serial Monitor):

<p align="center"><img src="docs/painel.svg" alt="Painel web do HomeBlock" width="820"></p>

Na primeira ligada, o ESP32 abre a rede **`HomeBlock-Setup`** (WPA2) com um assistente de configuração no navegador:

<p align="center"><img src="docs/setup.svg" alt="Assistente de configuração do HomeBlock" width="400"></p>

## 📦 Anúncios do YouTube — a verdade honesta

| Tipo | Bloqueado via DNS? |
|---|---|
| Banners, pop-ups, rastreadores em sites e apps | ✅ Sim, na rede toda |
| Anúncios fora do player do YouTube | ✅ Sim |
| **Anúncios dentro do vídeo do YouTube** | ❌ Não — saem dos mesmos servidores do vídeo (`googlevideo.com`) |

Nenhum bloqueador DNS (nem Pi-hole, nem AdGuard Home) remove os anúncios de vídeo do YouTube sem quebrar os vídeos. A solução é o **combo**: HomeBlock na rede + no aparelho: **uBlock Origin** (PC), **Firefox + uBlock** (Android), **SmartTube** (Android TV). Detalhes no [HomeBlock-GUIA.md](HomeBlock-GUIA.md).

## 🚀 Instalação rápida

1. Instale PlatformIO no VS Code (ou CLI `pip install platformio==6.1.18`).
2. Abra a pasta do projeto.
3. Compile `pio run -e esp32-s3-n16r8`.
4. Após confirmar backups e placa correta, execute `pio run -e esp32-s3-n16r8 -t upload`. Não apague a flash.
5. **Abra o Serial Monitor em 115200 baud** — você vai precisar das senhas impressas
6. Se LittleFS não estiver montado e a partição estiver vazia/descartável, digite `FS INIT` pelo serial USB (formatação explícita). Conecte à rede **`HomeBlock-Setup`** (senha aleatória exibida no serial) → `http://192.168.4.1` → configure Wi‑Fi 2.4 GHz + DHCP (recomendado inicialmente) ou IP fixo validado
7. O ESP32 reinicia e imprime no serial a **senha do painel** (usuário `admin`) — anote
8. **Antes de alterar o roteador, reserve o IP no DHCP se necessário.**, teste a resolução em apenas um computador (veja guia). Após homologação, configure o DNS do DHCP; mantenha plano de reversão.
9. Abra o endereço IP do ESP32 no navegador, usando `http://` seguido do IP informado no monitor serial (exemplo: `http://192.168.1.50/`). Faça login com o usuário `admin` e a senha exibida no serial. O IP do exemplo é ilustrativo; use o endereço real da sua placa.

O guia completo, com configuração por aparelho (Windows, Android, iPhone, Smart TV) e solução de problemas, está em **[HomeBlock-GUIA.md](HomeBlock-GUIA.md)**.

## R04 — instalação universal

Consulte [o guia de homologação R04](docs/HOMEBlock-R04.md) para diagnóstico, IPv6, recuperação, requisitos de roteador e testes. O painel permanece IPv4 e protegido; IPv6 é o transporte DNS local, não o transporte upstream.

## 🧱 Estrutura

- `HomeBlock.ino`: firmware DNS, NVS, Wi-Fi e API.
- `dns_protocol.h`: validação DNS, EDNS e TTL.
- `blocklist.h`: catálogo de domínios existente.
- `web_pages.h`: interface original com correções de segurança e feedback.
- `platformio.ini`: build reproduzível do S3 N16R8.
- `tests/dns_test.cpp`: testes do protocolo; GitHub Actions verifica o build e testes.

## Validação

Consulte [guia R03 e plano de homologação](docs/HOMEBlock-R03.md) e [Check-in R02](docs/CHECKIN-R02.md). Não houve homologação física da R03. Licença MIT (veja LICENSE).
