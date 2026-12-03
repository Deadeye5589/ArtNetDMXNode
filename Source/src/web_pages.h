#pragma once
#include <Arduino.h>

// Shared header: styles + navigation. Pages append their body and PAGE_FOOT.
static const char PAGE_HEAD[] PROGMEM = R"HTML(<!DOCTYPE html>
<html><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>ArtNet DMX Node</title>
<style>
:root{--bg:#14161a;--card:#1e2127;--fg:#e6e6e6;--mut:#9aa0a6;--acc:#4fa3ff;--ok:#3ecf6e;--warn:#f2b33d;--bad:#f25555}
*{box-sizing:border-box}body{margin:0;font-family:system-ui,sans-serif;background:var(--bg);color:var(--fg)}
nav{display:flex;gap:4px;padding:10px 14px;background:#0d0f12;align-items:center;flex-wrap:wrap}
nav b{margin-right:auto;font-size:1.05em}nav a{color:var(--fg);text-decoration:none;padding:6px 10px;border-radius:6px}
nav a:hover{background:var(--card)}main{max-width:720px;margin:auto;padding:14px}
.card{background:var(--card);border-radius:10px;padding:14px 16px;margin-bottom:14px}
h2{font-size:1em;margin:0 0 10px;color:var(--acc);text-transform:uppercase;letter-spacing:.05em}
label{display:block;margin:8px 0 3px;color:var(--mut);font-size:.9em}
input,select{width:100%;padding:8px;border-radius:6px;border:1px solid #3a3f47;background:#111317;color:var(--fg);font-size:1em}
input[type=checkbox],input[type=radio]{width:auto;margin-right:6px}
.row{display:grid;grid-template-columns:repeat(auto-fit,minmax(120px,1fr));gap:10px}
.inl{display:flex;align-items:center;color:var(--fg);margin:6px 0}
button{background:var(--acc);color:#fff;border:0;border-radius:6px;padding:10px 16px;font-size:1em;cursor:pointer}
button.sec{background:#3a3f47}button.bad{background:var(--bad)}
table{width:100%;border-collapse:collapse}td{padding:5px 2px;border-bottom:1px solid #2a2e35}td:first-child{color:var(--mut);width:45%}
.dot{display:inline-block;width:10px;height:10px;border-radius:50%;margin-right:6px;background:#555}
.ok{background:var(--ok)}.warn{background:var(--warn)}.bad{background:var(--bad)}
.hint{color:var(--mut);font-size:.85em}.hide{display:none}
</style></head><body>
<nav><b>ArtNet DMX Node</b><a href="/">Status</a><a href="/settings">Settings</a><a href="/update">Firmware</a></nav>
<main>
)HTML";

static const char PAGE_FOOT[] PROGMEM = R"HTML(
</main></body></html>
)HTML";

// ------------------------------------------------------------------ status
static const char PAGE_STATUS[] PROGMEM = R"HTML(
<div class="card"><h2>Node</h2><table>
<tr><td>Hostname</td><td id="host"></td></tr>
<tr><td>Mode</td><td id="mode"></td></tr>
<tr><td>Firmware</td><td id="fw"></td></tr>
<tr><td>Uptime</td><td id="up"></td></tr>
<tr><td>Free heap</td><td id="heap"></td></tr>
</table></div>
<div class="card"><h2>Network</h2><table>
<tr><td>WiFi</td><td><span id="wdot" class="dot"></span><span id="wstate"></span></td></tr>
<tr><td>SSID</td><td id="ssid"></td></tr>
<tr><td>IP address</td><td id="ip"></td></tr>
<tr><td>Signal</td><td id="rssi"></td></tr>
<tr><td>Access point</td><td id="ap"></td></tr>
</table></div>
<div class="card" id="cOut"><h2>ArtNet &rarr; DMX out</h2><table>
<tr><td>State</td><td><span id="odot" class="dot"></span><span id="ostate"></span></td></tr>
<tr><td>Universe (port address)</td><td id="inu"></td></tr>
<tr><td>ArtDmx received</td><td id="arx"></td></tr>
<tr><td>ArtNet errors</td><td id="aerr"></td></tr>
<tr><td>DMX frames sent</td><td id="dtx"></td></tr>
<tr><td>On signal loss</td><td id="loss"></td></tr>
</table></div>
<div class="card" id="cIn"><h2>DMX in &rarr; ArtNet</h2><table>
<tr><td>State</td><td><span id="idot" class="dot"></span><span id="istate"></span></td></tr>
<tr><td>Universe (port address)</td><td id="outu"></td></tr>
<tr><td>Destination</td><td id="dest"></td></tr>
<tr><td>DMX frames received</td><td id="drx"></td></tr>
<tr><td>DMX errors</td><td id="derr"></td></tr>
<tr><td>ArtDmx sent</td><td id="atx"></td></tr>
</table></div>
<script>
const $=i=>document.getElementById(i);
function up(s){let d=Math.floor(s/86400),h=Math.floor(s%86400/3600),m=Math.floor(s%3600/60);return (d?d+'d ':'')+h+'h '+m+'m '+(s%60)+'s'}
function dot(e,c){e.className='dot '+c}
async function tick(){
 try{const s=await (await fetch('/api/status')).json();
 $('host').textContent=s.hostname+'.local';$('mode').textContent=s.mode;$('fw').textContent=s.fw;
 $('up').textContent=up(s.uptime);$('heap').textContent=(s.heap/1024).toFixed(1)+' kB';
 $('wstate').textContent=s.wifi;dot($('wdot'),s.wifi=='connected'?'ok':s.wifi=='access point'?'warn':'bad');
 $('ssid').textContent=s.ssid||'-';$('ip').textContent=s.ip||'-';$('rssi').textContent=s.sta?s.rssi+' dBm':'-';
 $('ap').textContent=s.apActive?(s.apSsid+' ('+s.apIp+', '+s.apClients+' client(s))'):'off';
 $('cOut').classList.toggle('hide',!s.dmxOut);$('cIn').classList.toggle('hide',!s.dmxIn);
 $('ostate').textContent=s.outState;dot($('odot'),s.outState=='active'?'ok':(s.outState=='stopped'||s.outState=='blackout')?'bad':'warn');
 $('inu').textContent=s.inUniverse;$('arx').textContent=s.artRx;$('aerr').textContent=s.artErr;$('dtx').textContent=s.dmxTx;$('loss').textContent=s.loss;
 $('istate').textContent=s.inState;dot($('idot'),s.inState=='receiving'?'ok':s.inState=='errors'?'bad':'warn');
 $('outu').textContent=s.outUniverse;$('dest').textContent=s.dest;$('drx').textContent=s.dmxRx;$('derr').textContent=s.dmxErr;$('atx').textContent=s.artTx;
 }catch(e){}
 setTimeout(tick,1000)}
tick();
</script>
)HTML";

// ------------------------------------------------------------------ settings
static const char PAGE_SETTINGS[] PROGMEM = R"HTML(
<form method="post" action="/settings" id="f">
<div class="card"><h2>WiFi network</h2>
<label>Network (SSID)</label>
<div style="display:flex;gap:8px"><input name="ssid" id="ssid" list="nets" maxlength="32" autocomplete="off"><button type="button" class="sec" id="scan">Scan</button></div>
<datalist id="nets"></datalist><div class="hint" id="scanmsg"></div>
<label>Password</label><input name="pass" id="pass" type="password" maxlength="64" placeholder="(unchanged)">
<div class="hint">Leave empty to keep the stored password. If you change the SSID and leave this empty, the node connects to an open network.</div>
<label>Hostname</label><input name="host" id="host" maxlength="32" pattern="[A-Za-z0-9\-]+">
<div class="hint">Reach the node at http://&lt;hostname&gt;.local</div>
</div>

<div class="card"><h2>IP configuration</h2>
<label class="inl"><input type="radio" name="dhcp" value="1" id="dhcp1">DHCP</label>
<label class="inl"><input type="radio" name="dhcp" value="0" id="dhcp0">Static IP</label>
<div id="static" class="row">
<div><label>IP address</label><input name="ip" id="ip"></div>
<div><label>Subnet mask</label><input name="mask" id="mask"></div>
<div><label>Gateway</label><input name="gw" id="gw"></div>
<div><label>DNS</label><input name="dns" id="dns"></div>
</div></div>

<div class="card"><h2>Access point</h2>
<div class="hint">Opens automatically when the WiFi network can't be reached, or when the AP button is pressed.</div>
<label>AP name</label><input name="apSsid" id="apSsid" maxlength="32" required>
<label>AP password (8-63 characters)</label><input name="apPass" id="apPass" type="password" maxlength="63" placeholder="(unchanged)">
<label class="inl"><input type="checkbox" name="apOpen" value="1" id="apOpen">Open AP (no password)</label>
</div>

<div class="card"><h2>Mode</h2>
<select name="mode" id="mode">
<option value="0">ArtNet in &rarr; DMX out</option>
<option value="1">DMX in &rarr; ArtNet out</option>
<option value="2">Bidirectional (both at the same time)</option>
</select></div>

<div class="card" id="secIn"><h2>ArtNet &rarr; DMX out</h2>
<div class="row">
<div><label>Net (0-127)</label><input name="inNet" id="inNet" type="number" min="0" max="127"></div>
<div><label>Sub-Net (0-15)</label><input name="inSub" id="inSub" type="number" min="0" max="15"></div>
<div><label>Universe (0-15)</label><input name="inUni" id="inUni" type="number" min="0" max="15"></div>
</div><div class="hint">Port address: <span id="inPa"></span></div>
<label>When ArtNet stops arriving</label>
<select name="lossMode" id="lossMode">
<option value="0">Hold last frame</option>
<option value="1">Hold, then blackout</option>
<option value="2">Hold, then stop DMX output</option>
</select>
<div id="lossToBox"><label>Hold time before blackout/stop (ms)</label><input name="lossTo" id="lossTo" type="number" min="100" max="3600000" step="100"></div>
</div>

<div class="card" id="secOut"><h2>DMX in &rarr; ArtNet</h2>
<div class="row">
<div><label>Net (0-127)</label><input name="outNet" id="outNet" type="number" min="0" max="127"></div>
<div><label>Sub-Net (0-15)</label><input name="outSub" id="outSub" type="number" min="0" max="15"></div>
<div><label>Universe (0-15)</label><input name="outUni" id="outUni" type="number" min="0" max="15"></div>
</div><div class="hint">Port address: <span id="outPa"></span></div>
<label class="inl"><input type="radio" name="bcast" value="1" id="bc1">Broadcast</label>
<label class="inl"><input type="radio" name="bcast" value="0" id="bc0">Unicast to IP</label>
<div id="destBox"><label>Destination IP</label><input name="destIp" id="destIp"></div>
</div>

<div class="card"><button type="submit">Save &amp; reboot</button></div>
</form>
<div class="card"><h2>Maintenance</h2>
<form method="post" action="/reboot" style="display:inline"><button class="sec">Reboot</button></form>
<form method="post" action="/reset" style="display:inline" onsubmit="return confirm('Erase all settings and reboot?')"><button class="bad">Factory reset</button></form>
</div>
<script>
const $=i=>document.getElementById(i);
function pa(n,s,u){return (((+n&127)<<8)|((+s&15)<<4)|(+u&15))}
function vis(){
 $('static').classList.toggle('hide',$('dhcp1').checked);
 const m=+$('mode').value;$('secIn').classList.toggle('hide',m==1);$('secOut').classList.toggle('hide',m==0);
 $('lossToBox').classList.toggle('hide',$('lossMode').value=='0');
 $('destBox').classList.toggle('hide',$('bc1').checked);
 $('apPass').disabled=$('apOpen').checked;
 $('inPa').textContent=pa($('inNet').value,$('inSub').value,$('inUni').value);
 $('outPa').textContent=pa($('outNet').value,$('outSub').value,$('outUni').value);
}
async function load(){
 const c=await (await fetch('/api/config')).json();
 for(const k of ['ssid','host','ip','mask','gw','dns','apSsid','mode','inNet','inSub','inUni','outNet','outSub','outUni','lossMode','lossTo','destIp'])$(k).value=c[k];
 $(c.dhcp?'dhcp1':'dhcp0').checked=true;$(c.bcast?'bc1':'bc0').checked=true;
 $('apOpen').checked=!c.apHasPass;
 if(!c.hasPass)$('pass').placeholder='(none)';
 vis();
}
async function scan(){
 $('scanmsg').textContent='Scanning...';
 for(let i=0;i<20;i++){
  const r=await (await fetch('/api/scan')).json();
  if(r.networks){const dl=$('nets');dl.innerHTML='';
   r.networks.forEach(n=>{const o=document.createElement('option');o.value=n.ssid;o.label=n.rssi+' dBm'+(n.open?' (open)':'');dl.appendChild(o)});
   $('scanmsg').textContent=r.networks.length+' network(s) found, click the SSID field to choose.';return}
  await new Promise(r=>setTimeout(r,1000))}
 $('scanmsg').textContent='Scan failed.'}
document.querySelectorAll('input,select').forEach(e=>e.addEventListener('input',vis));
$('scan').onclick=scan;
load();
</script>
)HTML";

// ------------------------------------------------------------------ OTA update
static const char PAGE_UPDATE[] PROGMEM = R"HTML(
<div class="card"><h2>Firmware update</h2>
<p class="hint">Current version: <span id="fw"></span>. Select the <code>firmware.bin</code> built by PlatformIO
(<code>.pio/build/esp32dev/firmware.bin</code>).</p>
<input type="file" id="file" accept=".bin">
<p><button id="go">Upload &amp; install</button></p>
<progress id="prog" value="0" max="100" style="width:100%" class="hide"></progress>
<p id="msg"></p></div>
<script>
const $=i=>document.getElementById(i);
fetch('/api/status').then(r=>r.json()).then(s=>$('fw').textContent=s.fw);
$('go').onclick=()=>{
 const f=$('file').files[0];if(!f){$('msg').textContent='Choose a file first.';return}
 const fd=new FormData();fd.append('firmware',f,f.name);
 const x=new XMLHttpRequest();x.open('POST','/update');
 $('prog').classList.remove('hide');
 x.upload.onprogress=e=>{if(e.lengthComputable)$('prog').value=e.loaded*100/e.total};
 x.onload=()=>{$('msg').textContent=x.responseText;if(x.status==200)setTimeout(()=>location.href='/',10000)};
 x.onerror=()=>$('msg').textContent='Upload failed.';
 x.send(fd);$('msg').textContent='Uploading...';
};
</script>
)HTML";
