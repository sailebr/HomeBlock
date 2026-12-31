# Check-in HomeBlock 1.0 R02 — 31/12/2026

Base: 56ce043ebd7c28c769213eb1f095445c382c040e. Preserva layout, MIT, 145 entradas embutidas e NVS existente. Migração troca senhas antigas de 8 caracteres; a senha WPA2 deixa de derivar do MAC. Leia as novas credenciais por USB serial.

## Correções
- SEC-01/02: senhas aleatórias independentes, bloqueio temporário após cinco falhas, administração exclusiva do estado RUNNING, AP exclusivo de setup com timeout.
- SEC-03/04: peer da LAN, ID aleatório, origem/porta e pergunta da resposta, socket UDP novo por tentativa. Consultas inválidas/múltiplas não são encaminhadas.
- SEC-05: cabeçalho personalizado + Host/Origin, JSON escapado, feedback nas mutações, sem interpolar domínio em evento HTML.
- DNS-01/02: TCP com framing e timeout, UDP EDNS limitado a 1232 bytes, cache positivo conservador com todos os TTLs e expiração wrap-safe. Flush após alteração de DNS e lista e perda de Wi-Fi.
- CFG: validação de IP/gateway/máscara e NVS; edição de upstream não deve ser sobrescrita pelo polling.
- CI: testes C++ do protocolo e build com PlatformIO.

## Testes físicos pendentes (antes de implantação)
1. Confirmar placa, boot, senha nova, AP WPA2 e expiração do AP.
2. Verificar autenticação, limite de falhas, API setup inacessível em RUNNING e API admin inacessível em SETUP.
3. Verificar POST sem X-HomeBlock rejeitado; domínio válido/inválido, alteração de DNS, erro de configuração e persistência após reboot.
4. DNS A permitido/bloqueado, AAAA bloqueado, TCP, EDNS, multi-pergunta descartada, upstream offline SERVFAIL.
5. Wi-Fi desconecta/reconecta, cache limpa, DNS e painel recuperam. Testar com um cliente durante 24–48 h; monitorar memória e latência.
6. Não publicar portas 53/80 nem alterar DHCP geral antes de teste e reversão documentados.

## Limites conhecidos
HTTP Basic em HTTP sem TLS; senha serial e em NVS sem criptografia física. DNS upstream não criptografado (DoH futuro); uma consulta por conexão TCP, sem multiplexação, serviço síncrono (pode atrasar painel sob carga). IPv4 transporte apenas. Cache propositalmente ignora respostas negativas, TC, EDNS, DNSSEC e autoridade/adicionais. Limites 1232 UDP e 4096 TCP. NVS de múltiplas chaves ainda não é transacional. AP e administração não são proteção contra usuários já autorizados à rede; lockout global pode afetar acesso temporariamente. Validação local não substitui firewall. Bloqueio de provedores DoH conhecidos não impede todas as fugas. Não houve gravação da placa pelo check-in.

## Validação automatizada local
- PlatformIO ESP32-S3 N16R8: build aprovado, RAM estática 71.160/327.680 bytes (21,7%), Flash 803.149/6.553.600 bytes (12,3% da partição de aplicação).
- Protocolo DNS: testes C++ com AddressSanitizer/UBSan e 20.000 entradas aleatórias aprovados (detecção de vazamento desabilitada no executor por limitação de ptrace).
- JavaScript setup/painel: node --check aprovado.
- Hash do commit exibido quando compilado a partir de um clone Git usando PlatformIO; Arduino IDE e ZIP sem Git exibem sem-git.
