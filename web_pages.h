// ============================================================
//  Páginas web do HomeBlock
//  Mudança: BUG-01 corrigido (SSID não é mais interpolado em
//  atributo onclick — usa índice + array global).
// ============================================================

#pragma once

const char PAGE_SETUP[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="pt-BR"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>HomeBlock — Configuração</title>
<style>
*{box-sizing:border-box;margin:0;padding:0}
body{font-family:system-ui,-apple-system,sans-serif;background:#0f1220;color:#e8eaf6;min-height:100vh;display:flex;justify-content:center;padding:24px}
.card{background:#1a1f36;border-radius:14px;padding:26px;max-width:430px;width:100%;box-shadow:0 8px 30px rgba(0,0,0,.4)}
h1{font-size:1.5rem;margin-bottom:4px}p.sub{color:#9aa3c7;font-size:.9rem;margin-bottom:20px}
label{display:block;font-size:.85rem;color:#9aa3c7;margin:14px 0 6px}
input{width:100%;padding:11px 12px;border-radius:9px;border:1px solid #2c3357;background:#12162b;color:#fff;font-size:1rem}
button{margin-top:20px;width:100%;padding:12px;border:0;border-radius:9px;background:linear-gradient(90deg,#4f6df5,#7c4ff5);color:#fff;font-size:1rem;font-weight:600;cursor:pointer}
.scan{margin-top:10px;background:none;border:0;color:#7ea2ff;font-size:.85rem;cursor:pointer;text-align:left;padding:0}
#nets{margin-top:8px;max-height:160px;overflow:auto}
.net{padding:8px 10px;border-radius:8px;background:#12162b;margin-bottom:6px;font-size:.9rem;cursor:pointer}
.hint{font-size:.8rem;color:#7d86ab;margin-top:16px;line-height:1.5}
</style></head><body><div class="card">
<h1>🛡️ HomeBlock</h1><p class="sub">Configuração inicial — conecte o ESP32 à sua rede</p>
<label>Nome da rede (SSID)</label><input id="ssid" placeholder="MinhaRede_2.4GHz">
<button class="scan" onclick="scan()">Procurar redes por perto…</button><div id="nets"></div>
<label>Senha do Wi-Fi</label><input id="pass" type="password" placeholder="senha">
<label style="display:flex;gap:10px;align-items:center"><input type="checkbox" id="static" style="width:auto" onchange="document.getElementById('ipbox').style.display=this.checked?'block':'none'"> Usar IP fixo (recomendado)</label>
<div id="ipbox" style="display:none">
<label>IP do ESP32 (ex.: 192.168.1.53)</label><input id="ip" placeholder="192.168.1.53">
<label>Gateway (IP do roteador)</label><input id="gw" placeholder="192.168.1.1">
<label>Máscara (normalmente 255.255.255.0)</label><input id="mask" value="255.255.255.0">
</div>
<button onclick="save()">Salvar e conectar</button>
<p class="hint">Depois de salvar, o ESP32 reinicia e entra na sua rede. Anote o IP fixo: será o endereço de DNS dos aparelhos da casa.<br><br>A senha do painel (usuário admin) é mostrada na saída serial do ESP32 a cada boot — conecte um terminal serial se precisar consultá-la.</p>
<script>
let NETLIST=[];
function esc(s){return s.replace(/[<>&"]/g,c=>({'<':'&lt;','>':'&gt;','&':'&amp;','"':'&quot;'}[c]));}
function pick(i){document.getElementById('ssid').value=NETLIST[i];}
async function scan(){
  document.getElementById('nets').innerHTML='Procurando…';
  try {
    const r=await fetch('/api/scan');const j=await r.json();
    NETLIST=j.nets||[];
    document.getElementById('nets').innerHTML=NETLIST.map((n,i)=>`<div class="net" onclick="pick(${i})">${esc(n)}</div>`).join('')||'Nada encontrado';
  } catch(e){ document.getElementById('nets').innerHTML='Erro ao procurar'; }
}
async function save(){
  const s=document.getElementById('ssid').value.trim();
  if(!s){alert('Digite o nome da rede.');return}
  const b=new URLSearchParams({ssid:s,pass:document.getElementById('pass').value,
    static:document.getElementById('static').checked?'1':'0',
    ip:document.getElementById('ip').value,gw:document.getElementById('gw').value,mask:document.getElementById('mask').value});
  try{
    const r=await fetch('/api/save',{method:'POST',headers:{'X-HomeBlock':'1'},body:b});
    const j=await r.json();if(!r.ok||!j.ok)throw Error(j.msg||'Não foi possível salvar.');
  }catch(e){alert(e.message);return;}
  document.body.innerHTML='<div class="card"><h1>✅ Salvo!</h1><p class="sub">Reiniciando e conectando ao Wi-Fi…<br>Feche esta página e veja o HomeBlock-GUIA.md para apontar o DNS dos aparelhos.</p></div>';
}
</script></div></body></html>)rawliteral";

const char PAGE_DASH[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="pt-BR"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>HomeBlock — Painel</title>
<style>
*{box-sizing:border-box;margin:0;padding:0}
body{font-family:system-ui,-apple-system,sans-serif;background:#0f1220;color:#e8eaf6;padding:22px;max-width:860px;margin:0 auto}
h1{font-size:1.4rem;margin-bottom:2px}.sub{color:#9aa3c7;font-size:.85rem;margin-bottom:18px}
.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(150px,1fr));gap:12px;margin-bottom:14px}
.card{background:#1a1f36;border-radius:14px;padding:18px;box-shadow:0 6px 20px rgba(0,0,0,.35)}
.card h3{font-size:.8rem;color:#9aa3c7;text-transform:uppercase;letter-spacing:.05em;margin-bottom:8px}
.big{font-size:2rem;font-weight:700}
.big b{color:#7ea2ff}
.chip{display:inline-block;background:#12162b;border-radius:99px;padding:5px 12px;font-size:.8rem;margin:3px 4px 3px 0}
form{display:flex;gap:8px;margin-bottom:10px;flex-wrap:wrap}
input{flex:1;min-width:160px;padding:10px 12px;border-radius:9px;border:1px solid #2c3357;background:#12162b;color:#fff;font-size:.95rem}
button{padding:10px 16px;border:0;border-radius:9px;background:linear-gradient(90deg,#4f6df5,#7c4ff5);color:#fff;font-weight:600;cursor:pointer}
button.ghost{background:#2c3357}
.dom{display:flex;justify-content:space-between;align-items:center;padding:8px 10px;background:#12162b;border-radius:8px;margin-bottom:6px;font-size:.9rem}
.dom span{color:#ff7d7d;cursor:pointer;font-weight:700}
.log{font-family:ui-monospace,monospace;font-size:.8rem;color:#9aa3c7;line-height:1.7;word-break:break-all}
a{color:#93b5ff;text-decoration:underline} label{font-size:.9rem;display:flex;align-items:center;gap:7px} #devices .dom{gap:8px;flex-wrap:wrap} .reboot{background:#ff5566;margin-top:8px}
</style></head><body>
<h1>🛡️ HomeBlock</h1><div class="sub" id="sub">carregando…</div>
<div class="grid">
<div class="card"><h3>Consultas DNS</h3><div class="big" id="total">0</div></div>
<div class="card"><h3>Bloqueadas</h3><div class="big" id="blocked" style="color:#7dff9b">0</div></div>
<div class="card"><h3>Taxa de bloqueio</h3><div class="big" id="pct">0%</div></div>
</div>
<div class="card"><h3>Dispositivo</h3><div id="info"></div></div>
<div class="card" style="margin-top:14px"><h3>Últimos bloqueios</h3><div class="log" id="log">—</div></div>
<div class="card" style="margin-top:14px"><h3>Domínios personalizados (<span id="dcount">0</span>)</h3>
<form onsubmit="addDom(event)"><input id="nd" placeholder="ex.: ads.exemplo.com.br" autocomplete="off"><button>Adicionar</button></form>
<div id="doms"></div></div>
<div class="card" style="margin-top:14px"><h3>DNS de saída (upstream)</h3>
<form onsubmit="saveDns(event)">
<input id="d1" style="min-width:100px;flex:1"><input id="d2" style="min-width:100px;flex:1"><button>Salvar</button>
</form><div class="sub" style="margin-top:6px">Sugestões: 8.8.8.8 (Google) / 1.1.1.1 (Cloudflare) · 1.0.0.1 / 9.9.9.9 (alternativos)</div></div>
<div class="card" style="margin-top:14px"><h3>Listas externas · LittleFS / PSRAM</h3>
<p class="sub" id="listState">Carregando...</p>
<form id="listForm"><input id="listFile" type="file" accept=".txt,.hosts,text/plain" required><button>Importar lista</button></form>
<button class="ghost" onclick="act('/api/list/update',{})">Atualizar pela internet</button> <a href="/api/list/export">Exportar lista</a>
<p class="sub" style="margin-top:10px">A atualização substitui a lista externa. Fonte automática: <a href="https://github.com/AdAway/adaway.github.io">AdAway</a> (CC BY 3.0). Domínios por linha ou formato hosts.</p>
</div>
<div class="card" style="margin-top:14px"><h3>Política de proteção</h3>
<form id="protection"><label><input type="checkbox" id="dot" style="min-width:0"> DNS sobre TLS (Cloudflare / Google)</label><label><input type="checkbox" id="autoList" style="min-width:0"> Atualizar lista diariamente</label><button>Salvar</button></form>
<p class="sub" id="tlsState">Sincronizando relógio…</p>
<p class="sub">Sem fallback automático para DNS aberto. Os IPs de saída acima valem apenas no modo DNS sem TLS.</p>
</div>
<div class="card" style="margin-top:14px"><h3>Lista de permissões (whitelist)</h3><form id="allowForm"><input id="allowDomain" placeholder="ex.: exemplo.com" required><button>Permitir</button></form><div id="allows"></div></div>
<div class="card" style="margin-top:14px"><h3>Dispositivos da rede</h3><div class="log">Por IP de origem; até 64 clientes por sessão. Se o roteador atuar como proxy DNS, as consultas aparecem sob o IP dele.</div><div id="devices"></div></div>
<div class="card" style="margin-top:14px"><h3>Monitoramento 24–48h</h3><div id="health" class="log"></div><a href="/api/health/export">CSV atual</a> · <a href="/api/health/previous">CSV anterior</a></div>
<div class="card" style="margin-top:14px"><h3>Backup e recuperação</h3><p class="sub">Políticas DNS, domínios e permissões. Não inclui senhas, credenciais Wi-Fi nem IP fixo. Exporte a lista externa separadamente.</p><a href="/api/backup">Baixar backup</a><form id="restoreForm"><input id="backupFile" type="file" accept=".hb,text/plain" required><button>Restaurar</button></form></div>
<div class="card" style="margin-top:14px"><h3>Atualização de firmware OTA</h3><div id="otaState" class="sub"></div><p class="sub">Arme pela USB com OTA seguido do SHA-256 do firmware.bin confiável. Janela de 5 minutos. Não envie imagem de partições ou bootloader.</p><form id="otaForm"><input id="otaFile" type="file" accept=".bin" required><button>Instalar firmware</button></form></div>
<button class="reboot" onclick="if(confirm('Reiniciar o HomeBlock?'))post('/api/reboot',{}).catch(e=>alert(e.message))">Reiniciar ESP32</button>
<script>
const $=id=>document.getElementById(id);
const esc=s=>String(s??'').replace(/[<>&"]/g,c=>({'<':'&lt;','>':'&gt;','&':'&amp;','"':'&quot;'}[c]));
async function refresh(){
 try{const j=await(await fetch('/api/status')).json();
 $('total').textContent=j.total;$('blocked').textContent=j.blocked;
 $('pct').textContent=j.total?Math.round(j.blocked*100/j.total)+'%':'0%';
 $('sub').textContent='bloqueando anúncios desde '+j.uptime;
 $('info').innerHTML=`<span class="chip">Wi-Fi: ${esc(j.ssid)}</span><span class="chip">IP: ${esc(j.ip)}</span><span class="chip">DNS de saída: ${esc(j.dns1)} · ${esc(j.dns2)}</span><span class="chip">Lista embutida: ${j.embedded} domínios</span>`;
 $('log').innerHTML=(j.log||[]).slice().reverse().map(x=>'⛔ '+esc(x)).join('<br>')||'—';
 if(!dnsDirty){$('d1').value=j.dns1;$('d2').value=j.dns2;}
 $('sub').textContent='HomeBlock '+j.revision+' · '+j.commit+' · ativo há '+j.uptime;
 }catch(e){$('sub').textContent='Sem comunicação com HomeBlock';}
}
let dnsDirty=false;
$('d1').addEventListener('input',()=>dnsDirty=true);
$('d2').addEventListener('input',()=>dnsDirty=true);
async function post(path,values){
 const r=await fetch(path,{method:'POST',headers:{'X-HomeBlock':'1'},body:new URLSearchParams(values)});
 const j=await r.json();if(!r.ok||!j.ok)throw Error(j.msg||'Operação não concluída');
 return j;
}
async function doms(){
 try{
 const r=await fetch('/api/domains');if(!r.ok)throw Error('Falha ao carregar domínios');
 const j=await r.json();$('dcount').textContent=j.count;
 const root=$('doms');root.replaceChildren();
 for(const d of j.list||[]){
  const row=document.createElement('div');row.className='dom';row.append(document.createTextNode(d));
  const remove=document.createElement('span');remove.textContent='remover';remove.addEventListener('click',()=>delDom(d));row.append(remove);root.append(row);
 }
 if(!root.children.length)root.textContent='Nenhum domínio personalizado ainda.';
 }catch(e){$('doms').textContent=e.message;}
}
async function addDom(e){e.preventDefault();const d=$('nd').value.trim().toLowerCase();
 if(!d)return;try{await post('/api/add',{domain:d});$('nd').value='';await doms();}catch(e){alert(e.message);}}
async function delDom(d){try{await post('/api/del',{domain:d});await doms();}catch(e){alert(e.message);}}
async function saveDns(e){e.preventDefault();
 try{await post('/api/dns',{dns1:$('d1').value.trim(),dns2:$('d2').value.trim()});dnsDirty=false;await refresh();}catch(e){alert(e.message);}}
let protectionDirty=false,maintenanceBusy=false;
for(const id of ['dot','autoList'])$(id).addEventListener('change',()=>protectionDirty=true);
async function act(path,body){try{const j=await post(path,body);alert(j.msg||'Operação concluída');await maintain();}catch(e){alert(e.message);}}
async function maintain(){
 if(maintenanceBusy)return;maintenanceBusy=true;
 try{
  const res=await fetch('/api/maintenance');if(!res.ok)throw Error('Manutenção indisponível');const j=await res.json();
  $('listState').textContent=(j.fs?'LittleFS montado':'LittleFS indisponível: use FS INIT no serial após conferir o backup')+' · '+j.external+' domínios · '+j.listStatus;
  if(!protectionDirty){$('dot').checked=j.dot;$('autoList').checked=j.auto;}
  $('tlsState').textContent=(j.dot?'DNS TLS ativo (modo configurado)':'DNS não criptografado')+' · '+(j.clock?'Relógio sincronizado':'Aguardando NTP');
  $('otaState').textContent=j.otaStatus;
  const a=$('allows');a.replaceChildren();for(const d of j.allowed){const row=document.createElement('div');row.className='dom';row.append(document.createTextNode(d));const b=document.createElement('button');b.className='ghost';b.textContent='Remover';b.onclick=()=>act('/api/allow/del',{domain:d});row.append(b);a.append(row);}if(!j.allowed.length)a.textContent='Nenhuma exceção.';
  const dev=$('devices');dev.replaceChildren();for(const d of j.devices){const row=document.createElement('div');row.className='dom';row.textContent=d.ip+' · '+d.total+' consultas · '+d.blocked+' bloqueadas · '+d.failed+' falhas';dev.append(row);}if(!j.devices.length)dev.textContent='Nenhuma consulta registrada.';
  const h=j.health;$('health').textContent='Tempo ativo: '+Math.floor(h.uptimeSeconds/60)+' min | Heap livre: '+Math.round(h.heap/1024)+' KiB (mín. '+Math.round(h.minHeap/1024)+') | PSRAM livre: '+Math.round(h.psram/1024)+' KiB / '+Math.round(h.psramTotal/1024)+' KiB | Máx. DNS: '+h.latencyMax+' ms | Falhas: '+h.failures+' | Conexões Wi-Fi: '+h.reconnects+' | Amostras da sessão: '+h.samples+' | Consultas de IPs além do limite: '+h.overflow+' | Reset: '+h.resetReason;
 }catch(e){$('listState').textContent=e.message;}finally{maintenanceBusy=false;}
}
$('protection').onsubmit=async e=>{e.preventDefault();if($('autoList').checked&&!confirm('A atualização diária substituirá a lista externa pela fonte AdAway. Continuar?'))return;if(!$('dot').checked&&!confirm('Desativar criptografia das consultas de saída?'))return;try{await post('/api/maintenance/config',{dot:$('dot').checked?'1':'0',auto:$('autoList').checked?'1':'0'});protectionDirty=false;await maintain();}catch(e){alert(e.message);}};
$('allowForm').onsubmit=async e=>{e.preventDefault();await act('/api/allow/add',{domain:$('allowDomain').value});$('allowDomain').value='';};
async function upload(path,id){const f=$(id).files[0];if(!f)return;const body=new FormData();body.append('file',f);const r=await fetch(path,{method:'POST',headers:{'X-HomeBlock':'1'},body});const j=await r.json();if(!r.ok||!j.ok)throw Error(j.msg||'Upload recusado');alert(j.msg);await maintain();}
$('listForm').onsubmit=async e=>{e.preventDefault();try{await upload('/api/list/import','listFile');}catch(e){alert(e.message);}};
$('otaForm').onsubmit=async e=>{e.preventDefault();if(!confirm('Instalar imagem autorizada? DNS ficará temporariamente indisponível.'))return;try{await upload('/api/ota','otaFile');}catch(e){alert(e.message);}};
$('restoreForm').onsubmit=async e=>{e.preventDefault();const f=$('backupFile').files[0];if(!f||f.size>82000){alert('Backup inválido ou muito grande');return;}if(!confirm('Substituir todas as políticas atuais?'))return;try{await act('/api/restore',{backup:await f.text()});await doms();}catch(e){alert(e.message);}};
maintain();setInterval(maintain,5000);
refresh();doms();setInterval(refresh,2000);
</script></body></html>)rawliteral";
