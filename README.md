# 🛡️ HomeBlock

**Bloqueador de anúncios e rastreadores via DNS rodando em um ESP32.**
Filtra anúncios, rastreadores e telemetria em **toda a rede de casa** — celular, PC, Smart TV, console — sem instalar nada nos aparelhos.

> Desenvolvido e testado para o **ESP32-S3 N16R8** (16 MB Flash / 8 MB PSRAM), funciona em qualquer ESP32 com Wi‑Fi e 4 MB+ de Flash (DevKit v1, C3, S2, S3, C6).

---

## ✨ O que ele faz

- **Servidor DNS na porta 53** — domínios de anúncio recebem `0.0.0.0` na hora; o resto é encaminhado ao DNS de saída (Google/Cloudflare/Quad9, configurável) com cache
- **145 redes de anúncio embutidas** — doubleclick, googlesyndication, taboola, criteo, telemetria de Samsung/LG/Roku/Windows, AdMob, etc.
- **Zero configuração para quem conecta** — o roteador entrega o HomeBlock por DHCP e ainda bloqueia as fugas de DNS (DoH do Chrome, DNS privado do Android, iCloud Private Relay) para que nenhum aparelho escape do bloqueio
- **Painel web em português** — estatísticas ao vivo, últimos bloqueios, domínios personalizados (bloqueie apps inteiros, ex.: `tiktokcdn.com`), troca de DNS de saída
- **Zero bibliotecas externas** — apenas o core `esp32 by Espressif Systems`
- **Robusto 24/7** — IP fixo, reconexão automática e recuperação: 5 min sem Wi‑Fi → reabre a rede de configuração
- **Bloqueio por sufixo** — bloquear `doubleclick.net` derruba também `pubads.g.doubleclick.net`, e o IPv6 (AAAA) é bloqueado junto para não haver escape

## 🖥️ Interface

**Painel** (`http://homeblock.local` ou o IP fixo) — estatísticas ao vivo, últimos bloqueios, domínios personalizados e DNS de saída:

<p align="center"><img src="docs/painel.svg" alt="Painel web do HomeBlock" width="820"></p>

Na primeira ligada, o ESP32 abre a rede `HomeBlock-Setup` com um assistente de configuração no navegador:

<p align="center"><img src="docs/setup.svg" alt="Assistente de configuração do HomeBlock" width="400"></p>

## 📦 Anúncios do YouTube — a verdade honesta

| Tipo | Bloqueado via DNS? |
|---|---|
| Banners, pop-ups, rastreadores em sites e apps | ✅ Sim, na rede toda |
| Anúncios fora do player do YouTube | ✅ Sim |
| **Anúncios dentro do vídeo do YouTube** | ❌ Não — saem dos mesmos servidores do vídeo (`googlevideo.com`) |

Nenhum bloqueador DNS (nem Pi-hole, nem AdGuard Home) remove os anúncios de vídeo do YouTube sem quebrar os vídeos. A solução é o **combo**: HomeBlock na rede + no aparelho: **uBlock Origin** (PC), **Firefox + uBlock** (Android), **SmartTube** (Android TV). Detalhes no [HomeBlock-GUIA.md](HomeBlock-GUIA.md).

## 🚀 Instalação rápida

1. Instale a **Arduino IDE** + pacote **esp32 by Espressif Systems**
2. Abra `HomeBlock.ino`
3. Ferramentas → Board: `ESP32S3 Dev Module` · Flash Size: `16MB` (ou o da sua placa)
4. **Upload** e alimente a placa (carregador USB ou porta USB do roteador)
5. Conecte à rede **`HomeBlock-Setup`** → `http://192.168.4.1` → configure Wi‑Fi 2.4 GHz + **IP fixo**
6. No roteador: **Servidor DHCP → DNS Primário = IP do ESP32** (DNS secundário em branco)

O guia completo, com configuração por aparelho (Windows, Android, iPhone, Smart TV) e solução de problemas, está em **[HomeBlock-GUIA.md](HomeBlock-GUIA.md)**.

## 🧱 Estrutura

```
├── HomeBlock.ino      # Núcleo: servidor DNS, encaminhamento com cache, API/painel, Wi-Fi
├── blocklist.h        # 145 domínios de anúncio embutidos (edite e regrava)
└── web_pages.h        # Páginas web (setup + painel) em HTML/CSS/JS puro
```

## 📝 Notas técnicas

- Bloqueio por **busca binária** em lista ordenada em RAM + lista personalizada persistida em NVS (`Preferences`)
- Consultas não-bloqueadas são encaminhadas ao upstream com **cache de 16 entradas** e timeout com fallback (DNS1 → DNS2 → SERVFAIL)
- Respostas bloqueadas usam TTL curto (60s) para que mudanças na lista tenham efeito rápido
- Sem login no painel (rede local); porta 53 responde apenas à LAN

## 📄 Licença

MIT — use, estude e modifique livremente.
