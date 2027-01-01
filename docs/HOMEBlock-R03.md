# HomeBlock 1.0 R03 — expansão residencial

Base Git: d232a09e28c2f5a21d68aab226b0317ec23f36a1 (R02).
Placa alvo ESP32-S3 N16R8; partições R02 preservadas (dois slots OTA e 3,375 MiB LittleFS
na partição denominada spiffs). O firmware R03 não formata o armazenamento automaticamente.
Sem gravação física ou alteração de roteador por este trabalho.

## Funcionalidades

- LittleFS: política e lista externa persistentes; até 60.000 linhas válidas antes da
  deduplicação, 1,3 MB de arquivo, 2,2 MB para texto do índice. Limites simultâneos:
  prevalece o primeiro alcançado. Formatos um domínio por linha e hosts
  (0.0.0.0, 127.0.0.1, ::); comentários ignorados; sintaxe Adblock não suportada.
  Índice ordenado na PSRAM com busca binária por sufixo. Substituição com arquivo
  temporário e anterior preservado se a nova lista falhar. Até ~4,9 MB de PSRAM
  durante a troca, mais cache e outras alocações. Sem PSRAM, não importa lista.
- Cache: até 128 respostas positivas simples na PSRAM (~192 KiB); fallback de
  8 entradas em RAM. Whitelist tem precedência sobre todas as listas (inclui subdomínios
  do domínio permitido); até 150 entradas manuais de bloqueio e 150 de permissão.
- Atualização automática: desativada por padrão; opt-in no painel. A cada 24h
  de funcionamento (e na primeira conexão após boot), inicia download HTTPS em tarefa
  separada, usando a lista AdAway oficial, licenciada CC BY 3.0, atribuída ao projeto
  AdAway e seus colaboradores. Fonte:
  https://raw.githubusercontent.com/AdAway/adaway.github.io/master/hosts.txt
  Licença: https://creativecommons.org/licenses/by/3.0/
  A lista não é distribuída com o firmware. O download substitui a lista externa
  importada manualmente — exporte-a antes. Sem redirecionamento ou TLS inseguro.
  Depende de relógio e resolução DNS do próprio ESP32; se o roteador só fornecer
  o HomeBlock como DNS e usar seu IP como proxy, assegure bootstrap independente.
- DNS-over-TLS: habilitado por padrão; Cloudflare 1.1.1.1 (one.one.one.one) e
  Google 8.8.8.8 (dns.google) na porta 853, IP direto e validação de nome e cadeia
  de certificados. Não há fallback para DNS aberto. O modo aberto é escolha
  explícita e usa os IPs configurados anteriormente. Horário via NTP (endereços
  162.159.200.1 e 216.239.35.0); se não houver horário válido ou saída 853, consultas
  permitidas podem retornar SERVFAIL. O tráfego LAN até o HomeBlock ainda é aberto.
  Os roots são certificados públicos selecionados do trust store local, não uma
  cadeia fixa de servidor; revisar validade e compatibilidade em homologação.
- Estatísticas: até 64 IPs por boot, total, bloqueadas e falhas de encaminhamento;
  contador de overflow. IP não é identidade permanente (DHCP pode reutilizar), e
  router proxy agrega clientes. Sem armazenamento permanente do histórico por IP.
- Backup: arquivo de políticas HB3 inclui DNS de saída, modo TLS, auto-update,
  entradas customizadas e permissões. Não inclui senha do painel, Wi-Fi, AP, SSID,
  IP fixo, firmware ou listas externas. Exporte a lista separadamente. Reconfigure
  rede pelo assistente ao trocar de placa. Restauração rejeita política inválida
  antes de aplicar e substitui as políticas, com arquivo temporário.
  A R02 mantém NVS de Wi-Fi/credenciais; migração das regras para LittleFS preserva
  entradas válidas, ignora domínios antigos que não passam a validação estrita.
  Não rebaixe para R02 esperando que ela leia política R03.
- OTA: envie apenas firmware.bin próprio e confiável. Calcule SHA-256 em máquina
  confiável; no monitor serial USB 115200, envie `OTA <64 caracteres hex>` com
  newline. Dentro de 5 minutos use o painel autenticado para enviar o arquivo.
  O hash é calculado durante a escrita para o slot inativo e conferido antes da
  seleção de boot. Hash errado aborta. Sem OTA automática, sem Secure Boot, sem
  assinatura digital ou rollback automático de falha pós-boot. Mantenha USB
  e firmware anterior disponíveis. O hash sozinho não autentica autoria.
- Saúde: CSV a cada 5 minutos, máximo de 100 KB por arquivo + anterior;
  epoch, uptime monotônico, motivo de reset, Wi-Fi, RSSI, heap, PSRAM, consultas,
  bloqueadas, falhas, latência máxima e conexões Wi-Fi. Estatísticas acumuladas
  em RAM por boot; CSV persiste em LittleFS. Analisador scripts/health_check.py.

## Instalar e testar em bancada (Windows / PlatformIO)

1. Confirme modelo e backup — não execute erase-flash. Baixe a R03 e extraia em
   uma pasta dedicada. Conecte USB, instale PlatformIO no VS Code ou CLI.
2. `pio run -e esp32-s3-n16r8`; depois `pio run -e esp32-s3-n16r8 -t upload`
   somente na placa identificada. Use `pio device monitor -b 115200`.
3. Se a montagem LittleFS falhar, investigue primeiro. Só quando a partição
   estiver vazia ou houver backup e autorização para apagar seus dados, envie
   `FS INIT` no serial USB. Isso formata exclusivamente a partição LittleFS.
   O dispositivo reinicia; verifique a montagem. Não use com dados a preservar.
4. Configure Wi-Fi 2,4 GHz pelo AP protegido se necessário. A configuração NVS
   R02 permanece. Confira credenciais e endereço no serial.
5. Abra painel por IP; confira total da PSRAM, LittleFS, status NTP e DoT.
6. Em um PC de teste com IP da placa, execute:
   `nslookup example.com IP_DA_PLACA`, `nslookup doubleclick.net IP_DA_PLACA`.
   Use também dig +tcp e AAAA onde disponíveis. Consulta bloqueada A -> 0.0.0.0.
7. Confirme no roteador/pc de captura de teste que o ESP32 usa TCP/853 e não
   UDP/53 para encaminhar consultas no modo TLS (NTP/HTTPS são tráfegos separados).
   Interrompa a saída 853 em ambiente isolado, confirme SERVFAIL sem fuga.
8. Importe lista com domínio de teste, verifique bloqueio. Adicione permissão
   para ele, confira resolução. Remova e confirme cache invalidado.
9. Baixe backup, altere regras, restaure; compare lista, allowlist e configurações.
   Teste backup malformado e lista excedendo limite: estado anterior deve permanecer.
10. Use atualização manual HTTPS; confirme contagem e status. Ative automática
    apenas se desejar substituição da lista por AdAway.
11. Verifique múltiplos clientes consultando diretamente; teste reboot/reconexão.
12. OTA: antes de transferir confira SHA256 de firmware.bin (PowerShell:
    `Get-FileHash .\firmware.bin -Algorithm SHA256`). Teste hash errado com imagem
    confiável, depois hash correto. Guarde recuperação USB; confirme revisão e
    funcionamento após reboot. Não teste OTA na rede em uso.

## Ensaio físico de estabilidade

Use somente um cliente de teste; faça consultas permitidas e bloqueadas ao longo
de 24–48h, sem mudar DHCP ou impor DNS a toda a casa. Mantenha o ESP32 alimentado.
A cada 5 min o arquivo CSV recebe amostra. Exporte CSV pelo painel após 24h,
e novamente após 48h. Execute:

```
python scripts/health_check.py homeblock-health.csv --hours 24
python scripts/health_check.py homeblock-health.csv --hours 48
```

Se o arquivo rotacionar, preserve ambos e una apenas a sessão contínua mantendo
um cabeçalho. Critérios iniciais do avaliador: período completo, zero resets,
zero amostras offline, nenhuma lacuna acima de 7 minutos, heap >= 30 KB,
consultas efetivas e falhas <=1%. Não substitui inspeção de picos de latência,
reconexões, disponibilidade e consumo ao longo do ensaio. Limiares heurísticos,
não certificação. Apenas depois de aprovado considere colocar o DNS no DHCP.

## Limitações

Servidor DNS e painel ainda predominantemente síncronos; TCP uma consulta por
conexão; DoT pode aumentar latência em falhas e reconexão. Upload e importação
local podem pausar consultas; atualização HTTPS usa tarefa de fundo. HTTP Basic
Auth sem TLS no painel; não exponha portas 80/53 à internet. A LAN deve ser
confiável; não há criptografia NVS, Secure Boot, OTA assinada ou firewall de
rede. Bootstrapping NTP/HTTPS e certificados necessitam teste físico.
IPv4 para transporte; não impede VPN/DoH/DoT próprio dos clientes, IPv6, ou
anúncios dentro do vídeo do YouTube. Whitelist opera no QNAME da consulta;
não é uma inspeção completa de cadeias CNAME. LittleFS/PSRAM, credenciais,
OTA, TLS real e 24–48 h ainda precisam de ensaios da placa.

## Resultado local

Build ESP32-S3 N16R8 aprovado. Testes do protocolo DNS e do parser de listas/
permissões/hash com ASan/UBSan: 40.000 entradas pseudoaleatórias no total.
JavaScript do painel/assistente verificado com node --check. Avaliador CSV
testado com amostras sintéticas (apenas validação da lógica, não medições reais).

RAM estática: 76.764/327.680 bytes (23,4%). Flash da aplicação:
1.055.205/6.553.600 bytes (16,1%). Valores não incluem o pico de heap/TLS
ou a PSRAM dinâmica e não substituem teste físico.

## Revisão de segurança — domínio canário e IPv6 (01/01/2027)

- `use-application-dns.net` retorna NXDOMAIN (RCODE 3) quando bloqueado, em A, AAAA e demais tipos, sem respostas. A whitelist continua tendo prioridade se o administrador autorizar explicitamente o domínio. Os demais bloqueios preservam o comportamento A=0.0.0.0/NODATA. Referência: https://support.mozilla.org/pt-BR/kb/dominio-canario-use-application-dnsnet . O canário sinaliza apenas ao Firefox com DoH automático; não força a desativação de DoH configurado manualmente.
- O DNS IPv4 do HomeBlock consegue responder consultas AAAA, mas ainda não escuta em IPv6. RDNSS (RFC 8106) e DHCPv6 podem distribuir resolvedores alternativos. Na homologação, confira os servidores DNS efetivamente recebidos pelos clientes (IPv4 e IPv6). Se houver resolvedores externos anunciados por IPv6, configure o roteador para anunciar/encaminhar ao resolvedor filtrado quando suportado, ou retire o anúncio de DNS IPv6 concorrente, preservando a conectividade IPv6. Não configure um DNS fictício/inacessível. Teste conectividade e resolução antes de implantar. https://www.rfc-editor.org/rfc/rfc8106
- O painel e APIs administrativas exigem senha; as consultas DNS da LAN não exigem senha. Não exponha o painel à Internet; HTTP Basic ainda não oferece proteção criptográfica de transporte.
- Testes de bancada: execute `nslookup -type=A use-application-dns.net IP_DA_PLACA` e `nslookup -type=AAAA use-application-dns.net IP_DA_PLACA`; espere NXDOMAIN. Teste também `nslookup doubleclick.net IP_DA_PLACA` (A 0.0.0.0) e uma consulta permitida. Valide a política de IPv6 no roteador real.
