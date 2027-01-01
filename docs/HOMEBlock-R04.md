# HomeBlock 1.0 R04 — instalação independente de operadora

Alvo: ESP32-S3 N16R8, Wi-Fi 2,4 GHz e rede local IPv4 com suporte opcional a IPv6.
A R03 permanece como base de retorno. Não há alteração automática no roteador.

## Novidades
- DNS IPv6 nativo UDP e TCP na porta 53 com sockets lwIP IPv6-only. Mesmo motor de bloqueio, cache, whitelist e upstream da R03. UDP até 1232 bytes, TCP até 4096 e uma consulta por conexão. O upstream ainda usa IPv4 (DoT por padrão).
- Política de origem IPv6: link-local ou /64 ULA/global observado na interface STA. Não aceita multicast, loopback, IPv4 mapeado, nem prefixos externos. A política de prefixo não substitui firewall e não representa o estado real das rotas em redes com prefixos diferentes de /64.
- Estatísticas por endereço IPv4/IPv6, até 64 endereços por sessão; endereços temporários e proxies podem dificultar atribuição por dispositivo.
- Diagnóstico autenticado em /api/network: gateway, máscara, DNS da interface, DHCP/IP fixo, sinal, IPv6, listeners, contadores, estado do relógio e recursos. Listener aberto não comprova conectividade nem proteção dos clientes.
- Assistente no painel e recuperação pelo USB: WIFI SETUP abre AP protegido, WIFI CANCEL reinicia sem sobrescrever credenciais ainda não salvas. A expiração do AP permanece 15 minutos.
- Painel web continua IPv4, HTTP Basic (sem criptografia local), restrito à LAN. O firmware não é roteador nem servidor DHCP, DHCPv6 ou RA.

## Instalação segura e universal
1. Faça backup das políticas/listas, da configuração do roteador e do firmware anterior. Não apague a flash.
2. Compile com PlatformIO, conecte na USB e siga o README. No primeiro uso, configure Wi-Fi por DHCP; confira endereço no serial e reserve-o no roteador antes de distribuir DNS. IP fixo é opção avançada.
3. Configure **um único** cliente com DNS IPv4 apontando diretamente para a placa. Teste antes de mexer no restante.
4. Se a infraestrutura oferecer DNS IPv6, use IPv6 estável da placa e configure RDNSS/RA ou DHCPv6 conforme o roteador e os clientes suportarem. Link-local exige escopo apropriado ao cliente/interface. Se não houver opção de DNS IPv6, configure por aparelho quando possível; não aponte para endereço inválido.
5. Só após os testes distribua DNS via DHCP aos demais clientes. Preserve conectividade e plano de reversão. Não configure DNS público secundário se pretende que toda consulta passe pelo filtro.
6. Para reverter, restaure configuração anterior do roteador ou DNS automático dos clientes. Não publique TCP/UDP 53 ou TCP 80 na WAN. Use em LAN confiável.

## Verificação prática (Linux/macOS com dig; Windows com nslookup)
Substitua os endereços ilustrativos pelo endereço real (em link-local acrescente zona apropriada).
```sh
dig @192.168.1.50 example.com A
dig @192.168.1.50 use-application-dns.net A
dig @192.168.1.50 +tcp example.com AAAA
dig @fd00::50 example.com A
dig @fd00::50 +tcp example.com AAAA
dig @fd00::50 use-application-dns.net AAAA
```
Esperado: resposta válida para example.com quando upstream alcançável; NXDOMAIN no canário Firefox quando não permitido pela whitelist; aumento de contadores IPv6. Verifique UDP e TCP 53, cache, bloqueio e whitelist; teste por IPv4 e IPv6 separadamente. Teste cliente fora do /64 (recusado), reinício, perda de Wi-Fi, troca de SSID com WIFI SETUP e reversão sem salvar. Confira logs CSV de 24–48h (scripts/health_check.py), ausência de reinícios inesperados, falhas e mínimos de memória. Não confunda teste de host com homologação do ESP32.

## Fugas de DNS e limite real
O HomeBlock só vê consultas endereçadas a ele. Verifique servidores do cliente (Windows: ipconfig /all; Linux: resolvectl status; macOS: scutil --dns) e as opções RA/DHCPv6 no roteador. DNS privado (DoT), DoH explicitamente ativado, VPN e DNS alternativos podem passar fora. O canário Firefox ajuda no modo automático, mas não impede escolha explícita do usuário. Não bloqueia anúncios servidos pelo mesmo domínio do conteúdo. Use firewall do roteador, se permitido pelo administrador, e política no aparelho; não intercepte TLS.
