# 🛡️ HomeBlock — Guia de Instalação e Uso

**Bloqueador de anúncios e rastreadores via DNS rodando no seu ESP32.**
Filtra anúncios, rastreadores e telemetria em **toda a rede de casa** — celular, PC, Smart TV, console — sem instalar nada nos aparelhos.

- ✅ Sem bibliotecas externas — só o core **esp32 by Espressif** da Arduino IDE
- ✅ Painel web em português: estatísticas ao vivo, últimos bloqueios, domínios personalizados
- ✅ Lista embutida com **145 redes de anúncio** (doubleclick, googlesyndication, taboola, telemetria Samsung/LG/Roku/Windows…) + quantos domínios você quiser adicionar
- ✅ Cache de respostas DNS + recuperação automática (5 min sem Wi‑Fi → abre rede de configuração)

---

## ⚠️ Leia primeiro: o que dá e o que não dá para bloquear no YouTube

| Tipo de anúncio | Bloqueado pelo HomeBlock? |
|---|---|
| Banners, pop-ups e rastreadores em **sites** | ✅ Sim, em todos os aparelhos |
| Anúncios e rastreamento **dentro de apps** (AdMob, Facebook Ads, etc.) | ✅ Sim, grande parte |
| Telemetria de Smart TV (Samsung, LG, Roku) | ✅ Sim |
| Anúncios **fora do player** do YouTube (banners da home) | ✅ Sim |
| **Anúncios DENTRO do vídeo** do YouTube (antes/durante) | ❌ **Nenhum bloqueador DNS consegue** |

Os anúncios de vídeo do YouTube saem dos **mesmos servidores** dos vídeos (`googlevideo.com`). Bloquear esse domínio quebraria os vídeos junto. É por isso que até Pi-hole e AdGuard Home não os removem.

**A solução completa é o combo**:

| Aparelho | Anúncios em sites/apps (via ESP32) | Anúncios de vídeo do YouTube (no aparelho) |
|---|---|---|
| **PC/navegador** | HomeBlock (DNS) | **uBlock Origin** (extensão gratuita — Chrome/Edge/Firefox) |
| **Celular Android** | HomeBlock (DNS) | Assistir no **navegador com uBlock** (Firefox + uBlock Origin) em vez do app |
| **Android TV / TV Box** | HomeBlock (DNS) | **SmartTube** (app da comunidade, sem anúncios; busca "SmartTube" no GitHub) ou YouTube Premium |
| **iPhone/iPad** | HomeBlock (DNS) | Navegadores com bloqueador (AdGuard/Brave) para youtube.com; no app, apenas Premium |

Grave o firmware no ESP32 uma vez e configure o uBlock/SmartTube nos aparelhos uma vez — depois é tudo automático.

---

## 🧰 O que você precisa

1. Placa **ESP32** com Wi‑Fi e 4 MB+ de Flash (DevKit v1, C3 Super Mini, S3…)
2. **Cabo USB de dados** (cabo só de carga não serve)
3. Arduino IDE no PC

---

## 1. Gravar o firmware

1. Instale a **Arduino IDE** e, no *Boards Manager*, instale o pacote **esp32 by Espressif Systems**.
2. Abra `HomeBlock.ino` (a pasta do sketch precisa se chamar `HomeBlock` — ao clonar o repositório ela já vem com esse nome).
3. Em **Ferramentas**, configure:
   - **Board:** o seu modelo (`ESP32 Dev Module`, `ESP32C3 Dev Module`, `ESP32S3 Dev Module`…)
   - **USB CDC On Boot:** `Enabled` (nos chips C3/S2/S3/C6 com USB nativo)
   - **Flash Size:** `4MB` ou maior (16MB no S3 N16R8)
4. Clique em **Upload** e aguarde. O LED pisca rápido durante a gravação.

## 2. Primeira configuração

1. Alimente o ESP32 num carregador USB ou na porta USB do roteador.
2. No celular ou PC, conecte à rede aberta **`HomeBlock-Setup`**.
3. Abra **`http://192.168.4.1`** (use `http://`, não `https://`).
4. Preencha: sua rede Wi‑Fi **2.4 GHz** (o ESP32 não faz 5 GHz), senha e — **importante** — marque **IP fixo**:
   - **IP do ESP32:** um endereço livre da sua rede, ex. `192.168.1.53`
   - **Gateway:** o IP do roteador, ex. `192.168.1.1`
   - **Máscara:** `255.255.255.0`
5. Clique em **Salvar e conectar** e anote o IP escolhido.

> Se o ESP32 ficar **5 minutos sem conseguir conectar** no Wi‑Fi, ele reabre a rede `HomeBlock-Setup` automaticamente para você reconfigurar.

## 3. Apontar o DNS da casa para o ESP32

Substitua `192.168.1.53` pelo IP fixo que escolheu.

### Roteador (recomendado — cobre tudo de uma vez)

1. Acesse o painel do roteador (`http://192.168.1.1` ou `http://192.168.0.1`).
2. Vá em **Rede/LAN → Servidor DHCP**.
3. **DNS Primário:** `192.168.1.53` · **DNS Secundário:** deixe em branco (ou repita o mesmo IP).
4. Salve e reconecte os aparelhos ao Wi‑Fi (ou reinicie o roteador).

Depois disso, **qualquer aparelho que conectar no Wi‑Fi já nasce bloqueado, sem configurar nada** — o roteador entrega o HomeBlock como DNS automaticamente. O firmware ainda bloqueia as "fugas" de DNS (DoH do Chrome, DNS privado do Android, iCloud Private Relay), então os aparelhos não conseguem ignorar o filtro por conta própria.

Se o roteador da operadora travar o DNS, configure por aparelho:

<details><summary><b>Windows 10/11</b></summary>

**Configurações → Rede e internet → Wi‑Fi/Ethernet → Propriedades → Atribuição de servidor DNS → Editar → Manual → IPv4**: DNS preferido `192.168.1.53`, alternativo em branco. No Chrome, deixe "DNS seguro" desativado ou padrão do sistema.

</details>
<details><summary><b>Android</b></summary>

**Wi‑Fi → toque na rede → Editar → Opções avançadas → IP estático → DNS 1:** `192.168.1.53`, DNS 2 em branco. Em **DNS particular**, deixe desativado.

</details>
<details><summary><b>iPhone/iPad</b></summary>

**Ajustes → Wi‑Fi → (i) → Configurar DNS → Manual**: remova os servidores antigos, adicione `192.168.1.53`.

</details>
<details><summary><b>Smart TV</b></summary>

**Configurações → Rede → Status da rede → Config. IP → DNS manual:** `192.168.1.53`.

</details>

**Teste:** acesse o **painel do HomeBlock**: `http://` + o IP fixo (ou `http://homeblock.local`). Se abrir, o DNS está apontando certo. Depois visite um site cheio de anúncios e veja o painel: a contagem de bloqueios sobe em tempo real.

## 4. Painel web

| Seção | O que faz |
|---|---|
| **Consultas / Bloqueadas / Taxa** | Estatísticas em tempo real desde a última ligada |
| **Últimos bloqueios** | Os 10 domínios de anúncio mais recentes que ele derrubou |
| **Domínios personalizados** | Adicione/remova domínios (ex.: `ads.exemplo.com.br` ou `aplicativo.com` inteiro para bloquear um app) |
| **DNS de saída** | Troca o upstream (Google `8.8.8.8`, Cloudflare `1.0.0.1`, Quad9 `9.9.9.9`…) |
| **Reiniciar ESP32** | Reinicia a placa |

💡 Bloquear um app inteiro: adicione o domínio principal dele (ex.: `tiktokcdn.com` congela o feed do TikTok, `roblox.com` bloquea o Roblox — vale para celular, PC e TV ao mesmo tempo).

## 5. Solução de problemas

- **Não abre o painel:** confira o IP no roteador (lista de clientes DHCP) e use `http://homeblock.local`.
- **Anúncios continuam num site específico:** descubra o domínio do anúncio (extensão uBlock mostra) e adicione em "Domínios personalizados".
- **Internet parou de funcionar:** o DNS de saída pode estar errado — entre no painel e corrija, ou aponte o aparelho de volta para `8.8.8.8` temporariamente.
- **Celular perdeu a internet ao conectar:** provavelmente está com **DNS particular (Private DNS) no modo estrito** configurado para um servidor (ex.: dns.google). Como o HomeBlock bloqueia esse servidor para ninguém fugir do filtro, desative a opção em **Configurações → Rede → DNS particular** (deixe Automático ou Desativado).
- **Troquei de rede/senha:** desligue o ESP32, espere 5 min a partir da ligação com a rede antiga ausente → a rede `HomeBlock-Setup` abre para reconfigurar.
- **Quero zerar tudo:** na Arduino IDE, grave o sketch de exemplo *Preferences → StartClear* ou apague a partição NVS; ou simplesmente reconfigure os campos no portal.

## 6. Estrutura do código (para você evoluir)

| Arquivo | Conteúdo |
|---|---|
| `HomeBlock.ino` | Núcleo: servidor DNS (porta 53), encaminhamento com cache, API/painel web, Wi‑Fi com IP fixo e recuperação |
| `blocklist.h` | Os 145 domínios embutidos — edite e regrava para mudar o que é bloqueado por padrão |
| `web_pages.h` | As duas páginas web (setup e painel) em HTML/CSS/JS puro |

Ideias de evolução: sincronizar listas maiores por HTTP (estilo AdGuard), DoH criptografado, login no painel, estatísticas salvas em flash, controle parental por horário (o projeto DáUmBlock é uma ótima referência de como fazer tudo isso).

---

*HomeBlock — código livre (MIT). Feito para estudo e uso pessoal. Lembre: conteúdo de qualidade se apoia em anúncios; considere apoiar seus criadores favoritos (Premium, apoios de canal) quando puder.*
