// Webseite des Nachtweckers (http://nachtwecker.local)
#pragma once
#include <pgmspace.h>

static const char WEB_PAGE[] PROGMEM = R"HTML(<!doctype html>
<html lang="de"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Nachtwecker</title>
<style>
:root{--b1:#9AD4FF;--b2:#4DB0FA;--b3:#2490EC;--edge:#1A6FC2;--txt:#EAF5FF;--mut:#8FBDE6}
*{box-sizing:border-box}
body{margin:0;font-family:system-ui,-apple-system,"Segoe UI",Roboto,sans-serif;color:var(--txt);
background:linear-gradient(180deg,#12315A,#050C18) fixed;min-height:100vh}
main{max-width:720px;margin:0 auto;padding:16px}
h1{font-size:24px;margin:8px 0 4px}h2{font-size:18px;margin:0 0 10px}
.sub{color:var(--mut);font-size:14px;margin-bottom:16px}
.card{background:rgba(255,255,255,.08);border:1px solid rgba(154,212,255,.22);border-radius:16px;padding:14px;margin-bottom:14px}
button,.btn{font:inherit;font-weight:700;border:0;border-radius:12px;padding:10px 14px;cursor:pointer;color:#052440;
background:linear-gradient(180deg,var(--b1),var(--b2) 55%,var(--b3));box-shadow:0 4px 0 var(--edge)}
button:active{transform:translateY(3px);box-shadow:0 1px 0 var(--edge)}
button.g{color:var(--txt);background:rgba(255,255,255,.1);box-shadow:0 3px 0 rgba(0,0,0,.5);border:1px solid rgba(154,212,255,.2)}
button.s{padding:6px 10px;font-size:14px}
input[type=text],input[type=url]{width:100%;font:inherit;padding:10px;border-radius:10px;border:1px solid rgba(154,212,255,.3);
background:rgba(0,0,0,.3);color:var(--txt)}
.row{display:flex;gap:8px;align-items:center;flex-wrap:wrap;margin:6px 0}
.st{border-bottom:1px solid rgba(154,212,255,.12);padding:8px 0}
.st .n{flex:1;min-width:140px;font-weight:600}
.st small,.hint{color:var(--mut);font-size:13px;word-break:break-all}
.res{padding:8px 0;border-bottom:1px solid rgba(154,212,255,.12)}
progress{width:100%;height:16px}
label{display:flex;gap:8px;align-items:center}
</style></head><body><main>
<h1>Nachtwecker</h1><div class="sub" id="info">wird geladen …</div>

<div class="card"><h2>Sender</h2>
<div id="list"></div>
<div class="row"><button onclick="save()">Speichern</button><span class="hint" id="saved"></span></div>
</div>

<div class="card"><h2>Sender suchen und hinzufügen</h2>
<div class="row"><input type="text" id="q" placeholder="z. B. Oldie Antenne"><button onclick="search()">Suchen</button></div>
<div id="results"></div>
<div class="hint" style="margin-top:8px">Oder selbst eintragen:</div>
<div class="row"><input type="text" id="nn" placeholder="Name"></div>
<div class="row"><input type="url" id="nu" placeholder="Stream-Adresse (https://…)"><button class="g" onclick="addManual()">Hinzufügen</button></div>
</div>

<div class="card"><h2>Firmware-Update</h2>
<div class="hint">Datei <b>nachtwecker-update.bin</b> auswählen:</div>
<div class="row"><input type="file" id="fw" accept=".bin"><button onclick="upload()">Hochladen</button></div>
<div class="hint" style="margin-top:10px">Oder direkt aus dem Internet holen (Adresse der Update-Datei):</div>
<div class="row"><input type="url" id="uurl" placeholder="https://github.com/…/releases/latest/download/nachtwecker-update.bin"></div>
<div class="row"><button class="g" onclick="saveUrl()">Adresse speichern</button><button onclick="online()">Jetzt aktualisieren</button></div>
<progress id="prog" value="0" max="100" style="display:none"></progress>
<div class="hint" id="umsg"></div>
</div>

<div class="card"><h2>Anzeige</h2>
<label><input type="checkbox" id="rot" onchange="setRot()"> Bild um 180° drehen</label>
<div class="row" style="margin-top:10px"><button class="g" onclick="restart()">Neu starten</button></div>
</div>
</main>
<script>
let st=[];
const $=id=>document.getElementById(id);
function esc(s){return String(s).replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]))}
async function load(){
  const s=await (await fetch('/api/status')).json();
  $('info').textContent='Version '+s.version+' · '+s.time+' · WLAN '+s.ssid+' ('+s.ip+')';
  $('rot').checked=s.rotate180; $('uurl').value=s.updateUrl||'';
  st=await (await fetch('/api/stations')).json(); draw();
}
function draw(){
  $('list').innerHTML=st.map((x,i)=>`<div class="st"><div class="row">
  <span class="n">${esc(x.name)}</span>
  <label><input type="checkbox" ${x.fav?'checked':''} onchange="st[${i}].fav=this.checked"> Favorit</label>
  <button class="g s" onclick="mv(${i},-1)">▲</button><button class="g s" onclick="mv(${i},1)">▼</button>
  <button class="g s" onclick="ren(${i})">Umbenennen</button><button class="g s" onclick="del(${i})">Löschen</button></div>
  <small>${x.url?esc(x.url):'Adresse wird beim ersten Abspielen gesucht'}</small></div>`).join('');
}
function mv(i,d){const j=i+d;if(j<0||j>=st.length)return;[st[i],st[j]]=[st[j],st[i]];draw()}
function del(i){if(confirm('„'+st[i].name+'“ löschen?')){st.splice(i,1);draw()}}
function ren(i){const n=prompt('Neuer Name',st[i].name);if(n){st[i].name=n.trim();draw()}}
async function save(){
  const r=await fetch('/api/stations',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(st)});
  $('saved').textContent=r.ok?'Gespeichert':'Fehler beim Speichern';setTimeout(()=>$('saved').textContent='',3000)
}
async function search(){
  const q=$('q').value.trim();if(!q)return;$('results').textContent='Suche …';
  const r=await (await fetch('/api/search?q='+encodeURIComponent(q))).json();
  if(!r.length){$('results').textContent='Nichts gefunden.';return}
  window._r=r;
  $('results').innerHTML=r.map((x,i)=>`<div class="res"><div class="row"><span class="n" style="flex:1">${esc(x.name)}</span>
  <small>${esc(x.codec||'')} ${x.bitrate||''} kbit/s ${esc(x.country||'')}</small>
  <button class="s" onclick="addRes(${i})">Hinzufügen</button></div></div>`).join('');
}
function addRes(i){const x=window._r[i];st.push({name:x.name.trim().slice(0,40),search:x.name,url:x.url,fav:false});draw();save()}
function addManual(){const n=$('nn').value.trim(),u=$('nu').value.trim();if(!n||!u)return;st.push({name:n,search:n,url:u,fav:false});$('nn').value='';$('nu').value='';draw();save()}
async function setRot(){await fetch('/api/settings',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({rotate180:$('rot').checked})})}
async function saveUrl(){await fetch('/api/settings',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({updateUrl:$('uurl').value.trim()})});$('umsg').textContent='Adresse gespeichert'}
async function online(){await saveUrl();$('umsg').textContent='Update läuft – siehe Anzeige am Nachtwecker. Er startet danach neu.';await fetch('/api/online-update',{method:'POST'})}
function upload(){
  const f=$('fw').files[0];if(!f){alert('Bitte zuerst die Datei auswählen.');return}
  const fd=new FormData();fd.append('firmware',f,f.name);
  const x=new XMLHttpRequest();$('prog').style.display='block';
  x.upload.onprogress=e=>{if(e.lengthComputable)$('prog').value=Math.round(e.loaded*100/e.total)};
  x.onload=()=>{$('umsg').textContent=x.status==200?'Fertig! Der Nachtwecker startet neu …':'Fehler: '+x.responseText};
  x.onerror=()=>{$('umsg').textContent='Verbindung abgebrochen'};
  x.open('POST','/update');x.send(fd);$('umsg').textContent='Wird hochgeladen …';
}
async function restart(){if(confirm('Nachtwecker neu starten?'))await fetch('/api/restart',{method:'POST'})}
load();
</script></body></html>)HTML";
