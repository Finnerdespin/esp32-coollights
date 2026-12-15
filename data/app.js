const $ = s=>document.querySelector(s);
let effects = [];
let currentParams = {};
let ws = null;
let statusTimer = null;
let formDirty = false; // true while user edits a form field: 5s poll must not clobber it

async function fetchJSON(url, opts){
  const r = await fetch(url, opts);
  if(!r.ok) throw new Error(url+" "+r.status);
  return r.json();
}
async function fetchText(url, opts){
  const r = await fetch(url, opts);
  return r.text();
}

async function loadStatus(){
  try{
    const s = await fetchJSON('/api/status');
    $('#hostnameTitle').textContent = s.hostname;
    $('#ipAddr').textContent = s.ip;
    $('#freeHeap').textContent = s.freeHeap;
    $('#statusDot').className = 'dot '+(s.artnetActive?'off':'ok');
    $('#statusBox').innerHTML = `
      <div>Hostname: <b>${s.hostname}.local</b></div><div>IP: ${s.ip}</div>
      <div>LEDs: ${s.ledCount} pin ${s.ledPin}</div><div>Effect: ${s.effect}</div>
      <div>ArtNet: ${s.artnet?'on':'off'} ${s.artnetActive?'(ACTIVE)':''}</div><div>RSSI ${s.rssi} dBm</div>
    `;
    if(s.maxLeds){ $('#ledCount').max = s.maxLeds; const l=$('#ledCountLabel'); if(l) l.textContent = 'Count (1-'+s.maxLeds+')'; }
    $('#ledPin').value = s.ledPin;
    if(!formDirty){
      $('#ledCount').value = s.ledCount;
      $('#brightness').value = s.brightness;
      $('#brightnessVal').textContent = s.brightness;
      $('#hostnameInput').value = s.hostname;
      currentParams = s.effectParams || {};
    }
    // prefill artnet later
  }catch(e){console.error(e);}
}
async function loadEffects(){
  try{
    const list = await fetchJSON('/api/effects');
    effects = list;
    const sel = $('#effectSelect');
    sel.innerHTML = list.map(e=>`<option value="${e.name}">${e.displayName} (${e.name})</option>`).join('');
    // set current
    const cur = await fetchJSON('/api/effects/current');
    sel.value = cur.name;
    currentParams = cur.params || {};
    renderParams(sel.value);
  }catch(e){console.error(e);}
}
function renderParams(effectName){
  const eff = effects.find(x=>x.name===effectName);
  if(!eff){ $('#effectParams').innerHTML=''; return;}
  let html='';
  const params = eff.params || [];
  for(const p of params){
    const curVal = currentParams[p.name] != null ? currentParams[p.name] : (p.default ?? p.def ?? '');
    if(p.type==='color'){
      html+=`<div class="param"><label>${p.label||p.name}</label><input type="color" data-param="${p.name}" value="${curVal || '#ff0000'}"><input type="text" data-param="${p.name}_txt" value="${curVal}" style="width:100px"><span></span></div>`;
    } else if(p.type==='range'){
      html+=`<div class="param"><label>${p.label||p.name}</label><input type="range" min="${p.min}" max="${p.max}" value="${curVal}" data-param="${p.name}"><span data-val="${p.name}">${curVal}</span></div>`;
    } else if(p.type==='bool'){
      html+=`<div class="param"><label>${p.label||p.name}</label><input type="checkbox" data-param="${p.name}" ${curVal?'checked':''}></div>`;
    } else if(p.type==='select'){
      const opts = (p.options||[]).map(o=>`<option ${o==curVal?'selected':''}>${o}</option>`).join('');
      html+=`<div class="param"><label>${p.label||p.name}</label><select data-param="${p.name}">${opts}</select></div>`;
    } else {
      html+=`<div class="param"><label>${p.label||p.name}</label><input type="text" data-param="${p.name}" value="${curVal}"><span></span></div>`;
    }
  }
  $('#effectParams').innerHTML = html;
  // bind
  $('#effectParams').querySelectorAll('input,select').forEach(el=>{
    el.addEventListener('input', e=>{
      const name = el.dataset.param;
      if(!name) return;
      if(name.endsWith('_txt')){
        // sync color
        const base = name.replace('_txt','');
        const colInput = $(`input[data-param="${base}"][type="color"]`);
        if(colInput) colInput.value = el.value;
        currentParams[base]=el.value;
      } else {
        let v = el.type==='checkbox'? el.checked : el.value;
        if(el.type==='range'){ const span=$(`span[data-val="${name}"]`); if(span) span.textContent=v; v = parseInt(v); }
        if(el.type==='color'){
          currentParams[name]=v;
          const txt=$(`input[data-param="${name}_txt"]`); if(txt) txt.value=v;
        } else {
          // try numeric
          if(!isNaN(v) && v!=='' && el.type!=='text') currentParams[name]=Number(v);
          else currentParams[name]=v;
        }
      }
    });
  });
}

async function applyEffect(){
  const name = $('#effectSelect').value;
  const payload = {name, params: currentParams};
  try{
    const r = await fetch('/api/effects/current',{method:'POST', headers:{'Content-Type':'application/json'}, body:JSON.stringify(payload)});
    const j = await r.json();
    logTerm(`Effect set ${j.effect} ok=${j.ok}`);
    formDirty=false; loadStatus();
  }catch(e){logTerm('Error '+e);}
}

async function loadArtnet(){
  try{
    const a = await fetchJSON('/api/artnet');
    $('#artnetEnabled').checked = !!a.enabled;
    $('#artnetUniverse').value = a.universe;
    $('#artnetMode').value = a.mode;
    $('#artnetStart').value = a.startAddress;
    $('#artnetTimeout').value = a.timeoutMs;
  }catch(e){}
}
async function saveArtnet(){
  const data = {
    enabled: $('#artnetEnabled').checked,
    universe: parseInt($('#artnetUniverse').value),
    mode: $('#artnetMode').value,
    startAddress: parseInt($('#artnetStart').value),
    timeoutMs: parseInt($('#artnetTimeout').value)
  };
  await fetch('/api/artnet',{method:'POST', headers:{'Content-Type':'application/json'}, body:JSON.stringify(data)});
  formDirty=false;
  logTerm('ArtNet saved');
}

async function saveLeds(){
  const data = {
    ledCount: parseInt($('#ledCount').value),
    brightness: parseInt($('#brightness').value)
  };
  await fetch('/api/config',{method:'POST', headers:{'Content-Type':'application/json'}, body:JSON.stringify(data)});
  logTerm('LED config saved');
  formDirty=false; loadStatus();
}
async function saveHostname(){
  const hn = $('#hostnameInput').value.trim().toLowerCase();
  if(!hn){alert('hostname empty');return;}
  await fetch('/api/config',{method:'POST', headers:{'Content-Type':'application/json'}, body:JSON.stringify({hostname:hn})});
  logTerm('Hostname saved, rebooting...');
  setTimeout(()=>{if(confirm('Reboot now to apply '+hn+'.local?')) reboot();},500);
}
async function saveWifi(){
  const ssid = $('#wifiSSID').value;
  const pass = $('#wifiPass').value;
  if(!ssid){alert('SSID empty');return;}
  await fetch('/api/config',{method:'POST', headers:{'Content-Type':'application/json'}, body:JSON.stringify({wifiSSID:ssid,wifiPass:pass})});
  logTerm('WiFi saved, rebooting...');
  setTimeout(reboot,800);
}
async function reboot(){
  if(!confirm('Reboot device?')) return;
  await fetch('/api/reboot',{method:'POST'});
  logTerm('Rebooting...');
}

function logTerm(s){
  const t = $('#term');
  t.textContent += s+'\n';
  t.scrollTop = t.scrollHeight;
}

function postJSON(url, obj){
  return fetch(url,{method:'POST', headers:{'Content-Type':'application/json'}, body:JSON.stringify(obj)});
}
// Web Terminal: translate typed commands to the same REST API the UI uses
// (firmware WS only handles setEffect/ping). Full command set also on Telnet port 23.
async function execTermCommand(v){
  const low = v.toLowerCase();
  const post = async(url,obj)=>{ const r=await postJSON(url,obj); const t=await r.text(); logTerm(url+' -> '+t); return r; };
  if(low==='help'||low==='?'){
    logTerm('Commands: status | leds <n> | brightness <0-255> | effect list | effect set <name> [json] | effect params | color #RRGGBB | hostname <name> | artnet on|off|status | artnet universe <0-15> | artnet mode <RGB..> | reboot');
    logTerm('Full console also via Telnet: telnet '+(location.hostname||'coollights.local')+' (port 23)');
    return;
  }
  if(low==='status'){
    const s = await fetchJSON('/api/status');
    logTerm(JSON.stringify(s,null,1));
    formDirty=false; loadStatus();
    return;
  }
  if(low.startsWith('leds ')){
    const n=parseInt(v.substring(5));
    await post('/api/config',{ledCount:n}); formDirty=false; loadStatus(); return;
  }
  if(low.startsWith('brightness ')){
    const n=parseInt(v.substring(11));
    await post('/api/config',{brightness:n}); formDirty=false; loadStatus(); return;
  }
  if(low==='effect list'){
    const list = await fetchJSON('/api/effects');
    logTerm(list.map(e=>e.name+' ('+e.displayName+')').join(', '));
    return;
  }
  if(low==='effect params'){
    const c = await fetchJSON('/api/effects/current');
    logTerm(JSON.stringify(c));
    return;
  }
  if(low.startsWith('effect set ')){
    const rest = v.substring(11).trim();
    const sp = rest.indexOf(' ');
    const name = (sp===-1?rest:rest.substring(0,sp)).trim();
    let params = {};
    if(sp!==-1){ try{ params = JSON.parse(rest.substring(sp+1).trim()); }catch(e){ logTerm('Bad JSON params: '+e.message); return; } }
    const r = await post('/api/effects/current',{name, params});
    if(r.ok){ $('#effectSelect').value=name; currentParams=params; renderParams(name); formDirty=false; loadStatus(); }
    return;
  }
  if(low.startsWith('color ')){
    const col = v.substring(6).trim();
    const params = {color:col, brightness:(currentParams.brightness!=null?currentParams.brightness:128)};
    const r = await post('/api/effects/current',{name:'solid', params});
    if(r.ok){ $('#effectSelect').value='solid'; currentParams=params; renderParams('solid'); formDirty=false; loadStatus(); }
    return;
  }
  if(low.startsWith('hostname ')){
    const hn = v.substring(9).trim();
    await post('/api/config',{hostname:hn});
    logTerm('Hostname set (reboot to apply '+hn+'.local)');
    return;
  }
  if(low==='artnet on'){ await post('/api/artnet',{enabled:true}); loadArtnet(); return; }
  if(low==='artnet off'){ await post('/api/artnet',{enabled:false}); loadArtnet(); return; }
  if(low==='artnet status'){
    const a = await fetchJSON('/api/artnet');
    const s = await fetchJSON('/api/status');
    logTerm('artnet='+JSON.stringify(a)+' active='+s.artnetActive);
    return;
  }
  if(low.startsWith('artnet universe ')){ await post('/api/artnet',{universe:parseInt(v.substring(16))}); loadArtnet(); return; }
  if(low.startsWith('artnet mode ')){ await post('/api/artnet',{mode:v.substring(12).trim().toUpperCase()}); loadArtnet(); return; }
  if(low==='reboot'||low==='restart'){ await fetch('/api/reboot',{method:'POST'}); logTerm('Rebooting...'); return; }
  if(low==='save'){ logTerm('Config is auto-saved on every change.'); return; }
  logTerm('Unknown command: '+v+' (type help)');
}

function setupWS(){
  const prot = location.protocol==='https:'?'wss:':'ws:';
  ws = new WebSocket(prot+'//'+location.host+'/ws');
  ws.onopen=()=>{logTerm('[WS] connected'); $('#statusDot').className='dot ok';};
  ws.onclose=()=>{logTerm('[WS] disconnected'); $('#statusDot').className='dot off'; setTimeout(setupWS,2000);};
  ws.onmessage=e=>{
    try{
      const j = JSON.parse(e.data);
      if(j.type==='status'){ /* */ }
      if(j.type==='effectResult'){ logTerm('[WS] effect '+j.effect+' ok='+j.ok); }
      if(j.type){ logTerm('[WS] '+e.data); }
    }catch{ logTerm('[WS] '+e.data); }
  };
}
function setupEvents(){
  $('#effectSelect').addEventListener('change', e=>{ renderParams(e.target.value); });
  $('#applyEffectBtn').addEventListener('click', applyEffect);
  $('#saveLedBtn').addEventListener('click', saveLeds);
  $('#brightness').addEventListener('input', e=>{ $('#brightnessVal').textContent=e.target.value; currentParams.brightness=parseInt(e.target.value); });
  $('#saveArtnetBtn').addEventListener('click', saveArtnet);
  $('#saveHostnameBtn').addEventListener('click', saveHostname);
  $('#saveWifiBtn').addEventListener('click', saveWifi);
  $('#rebootBtn').addEventListener('click', reboot);
  $('#solidQuick').addEventListener('click', ()=>{
    currentParams={color:'#FF0000', brightness:150};
    $('#effectSelect').value='solid';
    renderParams('solid');
    applyEffect();
  });
  $('#listFilesBtn').addEventListener('click', async()=>{
    const t = await fetchText('/api/files');
    $('#filesList').textContent=t;
  });
  $('#uploadEffectBtn').addEventListener('click', async()=>{
    const f = $('#effectFile').files[0];
    if(!f){alert('pick file');return;}
    const fd = new FormData();
    fd.append('file', f);
    // use /api/upload/effect expects raw? Use generic upload via POST to /api/upload/effect with filename param?
    // We'll POST to /api/upload/effect with file as multipart hack via fetch to endpoint that uses Arduino upload handler needs field name?
    // Our server expects upload handler for /api/upload/effect with any filename.
    const res = await fetch('/api/upload/effect', {method:'POST', body: fd});
    const txt = await res.text();
    $('#uploadLog').textContent = txt;
    logTerm('Upload '+f.name+' -> '+txt);
  });
  // Dirty tracking: any form edit protects fields from the 5s status poll
  ['#ledCount','#brightness','#hostnameInput','#wifiSSID','#wifiPass'].forEach(sel=>{
    const el=$(sel); if(el) el.addEventListener('input', ()=>{ formDirty=true; });
  });
  $('#effectParams').addEventListener('input', ()=>{ formDirty=true; }, true);

  $('#termSend').addEventListener('click', async ()=>{
    const v = $('#termInput').value.trim();
    if(!v) return;
    $('#termInput').value='';
    logTerm('> '+v);
    try{ await execTermCommand(v); }catch(e){ logTerm('Error: '+e.message); }
  });
  $('#termInput').addEventListener('keydown', e=>{ if(e.key==='Enter') $('#termSend').click(); });
}

async function init(){
  setupEvents();
  setupWS();
  await loadStatus();
  await loadEffects();
  await loadArtnet();
  // refresh status every 5s
  setInterval(loadStatus,5000);
}
init();
