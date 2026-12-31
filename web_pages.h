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
  await fetch('/api/save',{method:'POST',body:b});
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
.reboot{background:#ff5566;margin-top:8px}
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
</form><div class="sub" style="margin-top:6px">Sugestões: 8.8.8.8 / 1.1.1.1 (Google) · 1.0.0.1 / 9.9.9.9 (alternativos)</div></div>
<button class="reboot" onclick="if(confirm('Reiniciar o HomeBlock?'))fetch('/api/reboot',{method:'POST'})">Reiniciar ESP32</button>
<script>
const $=id=>document.getElementById(id);
const esc=s=>s.replace(/[<>&"]/g,c=>({'<':'&lt;','>':'&gt;','&':'&amp;','"':'&quot;'}[c]));
async function refresh(){
 try{const j=await(await fetch('/api/status')).json();
 $('total').textContent=j.total;$('blocked').textContent=j.blocked;
 $('pct').textContent=j.total?Math.round(j.blocked*100/j.total)+'%':'0%';
 $('sub').textContent='bloqueando anúncios desde '+j.uptime;
 $('info').innerHTML=`<span class="chip">Wi-Fi: ${esc(j.ssid)}</span><span class="chip">IP: ${esc(j.ip)}</span><span class="chip">DNS de saída: ${esc(j.dns1)} · ${esc(j.dns2)}</span><span class="chip">Lista embutida: ${j.embedded} domínios</span>`;
 $('log').innerHTML=(j.log||[]).slice().reverse().map(x=>'⛔ '+esc(x)).join('<br>')||'—';
 $('d1').value=j.dns1;$('d2').value=j.dns2;
 }catch(e){}
}
async function doms(){
 const j=await(await fetch('/api/domains')).json();
 $('dcount').textContent=j.count;
 $('doms').innerHTML=(j.list||[]).map(d=>`<div class="dom">${esc(d)}<span onclick="delDom('${esc(d)}')">remover</span></div>`).join('')||'<div class="log">Nenhum domínio personalizado ainda.</div>';
}
async function addDom(e){e.preventDefault();const d=$('nd').value.trim().toLowerCase();
 if(!d)return;await fetch('/api/add',{method:'POST',body:'domain='+encodeURIComponent(d)});$('nd').value='';doms();}
async function delDom(d){await fetch('/api/del',{method:'POST',body:'domain='+encodeURIComponent(d)});doms();}
async function saveDns(e){e.preventDefault();
 await fetch('/api/dns',{method:'POST',body:'dns1='+$('d1').value.trim()+'&dns2='+$('d2').value.trim()});refresh();}
refresh();doms();setInterval(refresh,2000);
</script></body></html>)rawliteral";
