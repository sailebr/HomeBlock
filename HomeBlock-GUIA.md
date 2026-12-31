# 🛡️ HomeBlock — Guia de Instalação e Uso

**Bloqueador de anúncios e rastreadores via DNS rodando no seu ESP32.**
Filtra anúncios, rastreadores e telemetria em **toda a rede de casa** — celular, PC, Smart TV, console — sem instalar nada nos aparelhos.

- ✅ Sem bibliotecas externas — só o core **esp32 by Espressif** da Arduino IDE
- ✅ Painel web em português, **protegido por login** (HTTP Basic Auth): estatísticas ao vivo, últimos bloqueios, domínios personalizados
- ✅ Lista embutida com **145 redes de anúncio** (doubleclick, googlesyndication, taboola, telemetria Samsung/LG/Roku/Windows…) + até 150 domínios personalizados
- ✅ Cache conservador de respostas positivas com **TTL decrementado em todos os registros**, `SERVFAIL` correto quando o upstream cai, validação de sub-rede e de origem
- ✅ Recuperação automática: **5 min sem Wi‑Fi → reabre a rede de configuração** (senha aleatória; AP expira em 15 minutos)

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
4. **Um terminal serial** (o Serial Monitor da própria Arduino IDE serve) — você vai precisar dele para ler a **senha do painel** e a **senha da rede de setup**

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
2. Abra o **Serial Monitor** da Arduino IDE em **115200 baud**. Você verá algo assim:

```
HomeBlock 1.0 R02 iniciado.
Modo setup: HomeBlock-Setup | senha: [senha exclusiva de 32 caracteres]
Painel web (RUNNING): usuario=admin senha=[outra senha exclusiva]
```

3. Conecte à rede HomeBlock-Setup com a senha exibida e abra http://192.168.4.1/ diretamente. Não compartilhe senhas nem logs. Senha antiga derivada do MAC deixa de funcionar.
4. Selecione Wi-Fi 2.4 GHz, senha e IP fixo válido (fora do pool de DHCP) ou use reserva DHCP no roteador. Aguarde o reinício.
5. Abra http://homeblock.local/ (ou o IP) na LAN e use a senha administrativa nova. Se o AP expirar, reinicie a placa fisicamente.

## 3. Homologar antes de alterar a rede

No Windows, substitua o IP exemplo pelo endereço real do ESP32:

```powershell
nslookup example.com 192.168.1.53
nslookup doubleclick.net 192.168.1.53
Resolve-DnsName example.com -Server 192.168.1.53 -TcpOnly
```

Verifique resolução normal, bloqueio e contadores. Configure DNS manual em um único cliente por 24–48 horas, teste reboot, perda de Wi-Fi, bloqueios e retorno. Se algo falhar, restaure DNS automático anterior. Só depois altere DHCP no roteador. Não abra portas 53 ou 80 para a internet. DNS alternativo público pode ignorar o filtro; redundância requer outro DNS filtrante. IPv6, DoH privado e VPN precisam de configuração independente no roteador.

## 4. Compilar pelo PlatformIO

Instale PlatformIO (ou a extensão VS Code), abra a pasta do projeto e execute `pio run`. O ambiente esp32-s3-n16r8 é para a placa N16R8; confirme o modelo e a porta antes de gravar. Não execute erase_flash se quiser preservar NVS. Faça backup da configuração e anote senhas antes de atualizar; migração R02 gera nova senha curta ou antiga inexistente.

## 5. Limitações

O painel usa HTTP Basic, sem HTTPS; DNS upstream sem criptografia. Não exponha a rede de configuração nem portas à internet. Listas e DNS não garantem bloqueio de todos anúncios. A implantação só deve ocorrer após homologação dos ensaios em docs/CHECKIN-R02.md.

## Atualização HomeBlock 1.0 R03

A R03 adiciona LittleFS, cache em PSRAM, listas externas, permissões, DNS-over-TLS,
estatísticas por IP, backup de políticas, OTA com autorização USB e histórico de saúde.
Leia [o guia R03](docs/HOMEBlock-R03.md) antes de atualizar sua placa.
A seção R02 acima é histórica; prevalecem as instruções R03 para esta revisão.
