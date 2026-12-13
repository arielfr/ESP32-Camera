#include "shared.h"
#include <sys/time.h>
#include <time.h>
#include <ESPmDNS.h>
#include <Update.h>
#include <ArduinoOTA.h>
#include <vector>
#include "esp_task_wdt.h"

// ================= WIFI FILE SERVER =================
// WiFi server global — only used in this module.
AsyncWebServer *webServer = nullptr;

// Embedded HTML — mobile-first dark theme file manager with tabbed photo/video views.
// Served from PROGMEM to avoid PSRAM/heap allocation for static content.
static const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Retro Cam</title>
<style>
*{box-sizing:border-box;margin:0;padding:0}
body{font-family:'Segoe UI',system-ui,sans-serif;background:#111;color:#e0e0e0;padding:16px;max-width:600px;margin:0 auto}
h1{font-size:1.4em;margin-bottom:12px;color:#fff}
.bar{background:#222;border-radius:8px;overflow:hidden;height:24px;margin-bottom:12px;position:relative}
.bar-fill{height:100%;background:linear-gradient(90deg,#2ecc71,#27ae60);transition:width .3s}
.bar-text{position:absolute;top:50%;left:50%;transform:translate(-50%,-50%);font-size:.8em;color:#fff;white-space:nowrap}
.tabs{display:flex;gap:8px;margin-bottom:10px}
.tab{flex:1;padding:10px;border:none;border-radius:8px;cursor:pointer;font-size:.9em;font-weight:600;background:#222;color:#888;text-align:center;transition:all .2s}
.tab.active{background:#2980b9;color:#fff}
.tab .badge{display:inline-block;background:rgba(0,0,0,.3);border-radius:10px;padding:1px 7px;font-size:.75em;margin-left:4px}
.toolbar{display:flex;gap:6px;margin-bottom:10px;align-items:center;flex-wrap:wrap}
.btn-sel{background:#555;color:#fff;transition:background .2s}
.btn-sel.active{background:#8e44ad}
.file{display:flex;align-items:center;background:#1a1a1a;border-radius:8px;padding:10px 12px;margin-bottom:8px;border:1px solid #2a2a2a;transition:border-color .15s}
.file.checked{border-color:#8e44ad;background:#1a1a2a}
.chk-wrap{width:0;overflow:hidden;transition:width .2s;display:flex;align-items:center;flex-shrink:0}
.select-mode .chk-wrap{width:28px}
input[type=checkbox]{width:18px;height:18px;accent-color:#8e44ad;cursor:pointer;flex-shrink:0}
.thumb{width:80px;height:45px;border-radius:4px;object-fit:cover;flex-shrink:0;background:#222}
.file-info{flex:1;min-width:0;margin-left:10px}
.file-name{font-size:.9em;word-break:break-all;color:#fff}
.file-size{font-size:.75em;color:#888;margin-top:2px}
.btns{display:flex;gap:6px;margin-left:8px;flex-shrink:0}
.btn{border:none;padding:8px 12px;border-radius:6px;cursor:pointer;font-size:.8em;font-weight:600;text-decoration:none;text-align:center}
.btn-dl{background:#2980b9;color:#fff}
.btn-del{background:#c0392b;color:#fff}
.btn-danger{background:#c0392b;color:#fff}
.btn-purple{background:#8e44ad;color:#fff}
.btn-grn{background:#27ae60;color:#fff}
.btn:active{opacity:.7}
.empty{text-align:center;color:#666;padding:40px 0}
.err{text-align:center;color:#e74c3c;padding:30px 0;font-size:.9em}
.modal-bg{display:none;position:fixed;top:0;left:0;width:100%;height:100%;background:rgba(0,0,0,.7);z-index:10;align-items:center;justify-content:center}
.modal-bg.show{display:flex}
.modal{background:#222;border-radius:12px;padding:24px;max-width:320px;width:90%;text-align:center}
.modal p{margin-bottom:16px;font-size:.95em}
.modal .btns{justify-content:center}
details{background:#1a1a1a;border:1px solid #2a2a2a;border-radius:8px;padding:10px 12px;margin-top:16px}
summary{cursor:pointer;font-weight:600;color:#fff}
.wifi-form label{display:block;font-size:.8em;color:#888;margin-top:10px}
.wifi-form input[type=text],.wifi-form input[type=password]{width:100%;padding:9px;margin-top:4px;border-radius:6px;border:1px solid #333;background:#111;color:#fff;font-size:.95em}
.wifi-form .hint{font-size:.75em;color:#888;margin:8px 0}
#status{text-align:center;color:#2ecc71;font-size:.85em;margin-bottom:12px;min-height:1.2em}
.crumbs{display:flex;flex-wrap:wrap;gap:4px;align-items:center;margin-bottom:8px;font-size:.9em}
.crumbs a{color:#5dade2;cursor:pointer;text-decoration:none}
.crumbs span{color:#666}
.fs-icon{width:32px;font-size:1.4em;text-align:center;flex-shrink:0;margin-right:6px}
.fs-dir .file-name{color:#5dade2;cursor:pointer}
.fs-hidden{opacity:.6}
.fs-chk{margin-right:10px}
</style>
</head>
<body>
<h1>&#128247; Retro Cam Files</h1>
<div id="status"></div>
<div class="bar"><div class="bar-fill" id="barFill"></div><div class="bar-text" id="barText">Loading...</div></div>
<div class="tabs">
 <button class="tab active" id="tabPhotos" onclick="switchTab('photos')">&#128248; Photos <span class="badge" id="cntPhotos">0</span></button>
 <button class="tab" id="tabVideos" onclick="switchTab('videos')">&#127916; Videos <span class="badge" id="cntVideos">0</span></button>
 <button class="tab" id="tabFiles" onclick="switchTab('files')">&#128193; Files</button>
</div>
<div class="toolbar" id="mediaBar">
 <button class="btn btn-sel" id="btnSel" onclick="toggleSelectMode()">&#9745; Select</button>
 <button class="btn btn-grn" id="btnBatchDl" style="display:none" onclick="batchDownload()">&#11015; Download Selected (<span id="selCountDl">0</span>)</button>
 <button class="btn btn-purple" id="btnBatch" style="display:none" onclick="batchDelete()">&#128465; Delete Selected (<span id="selCount">0</span>)</button>
 <button class="btn btn-grn" onclick="downloadAll()">&#11015; Download All</button>
 <button class="btn btn-danger" onclick="confirmDeleteAll()">&#9888; Delete All</button>
</div>
<div id="list"><div class="empty">Loading...</div></div>
<details id="wifiBox" ontoggle="if(this.open)loadWifi()"><summary>&#128246; WiFi settings</summary>
<div class="wifi-form">
 <label for="wSsid">Network name (SSID, 1-32 characters)</label>
 <input type="text" id="wSsid" maxlength="32" autocomplete="off">
 <label for="wPass">Password (8-63 characters, empty = open network)</label>
 <input type="password" id="wPass" maxlength="63" autocomplete="new-password">
 <div class="hint" id="wHint"></div>
 <button class="btn btn-dl" onclick="saveWifi()">Save</button>
</div></details>
<details id="fwBox"><summary>&#11014; Firmware update</summary>
<div class="wifi-form">
 <label for="fwFile">Firmware file (firmware.bin)</label>
 <input type="file" id="fwFile" accept=".bin" style="margin-top:6px;color:#ccc">
 <div class="hint" id="fwHint">Build it with <code>pio run -e ili9488</code>: the file is <code>.pio/build/ili9488/firmware.bin</code>. The camera restarts when it finishes; if anything fails it keeps the current firmware.</div>
 <button class="btn btn-dl" onclick="uploadFw()">Install</button>
</div></details>
<div class="modal-bg" id="modalBg"><div class="modal"><p id="modalMsg">Delete?</p><div class="btns"><button class="btn btn-dl" onclick="closeModal()">Cancel</button><button class="btn btn-del" id="modalDel">Delete</button></div></div></div>
<script>
let allFiles=[],curTab='photos',selectMode=false,selectedFiles=new Set(),modalCb=null;
function switchTab(t){
 curTab=t;selectedFiles.clear();updateBatchBtn();
 document.getElementById('tabPhotos').className='tab'+(t==='photos'?' active':'');
 document.getElementById('tabVideos').className='tab'+(t==='videos'?' active':'');
 document.getElementById('tabFiles').className='tab'+(t==='files'?' active':'');
 document.getElementById('mediaBar').style.display=t==='files'?'none':'';
 if(t==='files')fsLoad(fsPath);else renderFiles();
}
// ---- Files tab: the whole card, folder by folder ----
let fsPath='/',fsEntries=[],fsSel=new Set(),fsMore=false,fsBusy=false;
function fsJoin(p,n){return (p==='/'?'':p)+'/'+n;}
function fsSize(b){return b<1024?b+' B':b<1048576?(b/1024).toFixed(1)+' KB':(b/1048576).toFixed(1)+' MB';}
// The camera stores wall-clock time with no zone: show it as is (UTC formatting)
function fsTime(t){if(!t||t<315532800)return '';return new Date(t*1000).toISOString().slice(0,16).replace('T',' ');}
function fsIcon(e){if(e.d)return '\u{1F4C1}';let x=e.n.toLowerCase();return x.endsWith('.jpg')||x.endsWith('.jpeg')?'\u{1F5BC}':x.endsWith('.avi')?'\u{1F3AC}':'\u{1F4C4}';}
function fsLoad(p){
 let el=document.getElementById('list');el.innerHTML='<div class="empty">Loading...</div>';
 fetch('/api/fs/list?path='+encodeURIComponent(p)).then(r=>r.json()).then(d=>{
  if(d.error){el.innerHTML='';let e=document.createElement('div');e.className='err';e.textContent=d.error;el.appendChild(e);return;}
  fsPath=d.path;fsEntries=d.entries;fsMore=d.more;fsSel.clear();
  fsEntries.sort((a,b)=>(b.d-a.d)||a.n.localeCompare(b.n,undefined,{numeric:true,sensitivity:'base'}));
  if(curTab==='files')fsRender();
 }).catch(()=>{el.innerHTML='<div class="err">Connection error</div>';});
}
function fsRender(){
 let el=document.getElementById('list');
 let mk=(tag,cls,txt)=>{let e=document.createElement(tag);if(cls)e.className=cls;if(txt!==undefined)e.textContent=txt;return e;};
 let wrap=mk('div');
 // Path: SD / folder / subfolder, each one clickable
 let cr=mk('div','crumbs'),root=mk('a',null,'SD card');root.onclick=()=>fsLoad('/');cr.appendChild(root);
 let acc='';fsPath.split('/').filter(x=>x).forEach(part=>{acc+='/'+part;let target=acc;cr.appendChild(mk('span',null,'/'));let a=mk('a',null,part);a.onclick=()=>fsLoad(target);cr.appendChild(a);});
 wrap.appendChild(cr);
 let tb=mk('div','toolbar');
 if(fsPath!=='/'){let up=mk('button','btn btn-sel','\u2B06 Up');up.onclick=()=>fsLoad(fsPath.substring(0,fsPath.lastIndexOf('/'))||'/');tb.appendChild(up);}
 let all=mk('button','btn btn-sel',fsSel.size&&fsSel.size===fsEntries.length?'\u2610 None':'\u2611 All');
 all.onclick=()=>{if(fsSel.size===fsEntries.length)fsSel.clear();else fsEntries.forEach(e=>fsSel.add(e.n));fsRender();};
 let del=mk('button','btn btn-danger','\u{1F5D1} Delete selected ('+fsSel.size+')');del.disabled=!fsSel.size||fsBusy;
 del.onclick=()=>fsAskDelete(fsEntries.filter(e=>fsSel.has(e.n)));
 let rf=mk('button','btn btn-dl','\u27F3');rf.onclick=()=>fsLoad(fsPath);
 tb.append(all,del,rf);wrap.appendChild(tb);
 if(!fsEntries.length)wrap.appendChild(mk('div','empty','Empty folder'));
 fsEntries.forEach(e=>{
  let row=mk('div','file'+(e.d?' fs-dir':'')+(e.n.startsWith('.')?' fs-hidden':'')+(fsSel.has(e.n)?' checked':''));
  let cb=mk('input','fs-chk');cb.type='checkbox';cb.checked=fsSel.has(e.n);
  cb.onchange=()=>{if(cb.checked)fsSel.add(e.n);else fsSel.delete(e.n);fsRender();};
  let info=mk('div','file-info'),nm=mk('div','file-name',e.n);
  info.append(nm,mk('div','file-size',(e.d?'Folder':fsSize(e.s))+(fsTime(e.t)?'   '+fsTime(e.t):'')));
  if(e.d)nm.onclick=()=>fsLoad(fsJoin(fsPath,e.n));
  let btns=mk('div','btns');
  if(!e.d){let dl=mk('a','btn btn-dl','\u2B07');dl.download='';dl.href='/api/fs/download?path='+encodeURIComponent(fsJoin(fsPath,e.n));btns.appendChild(dl);}
  let rm=mk('button','btn btn-del','\u{1F5D1}');rm.disabled=fsBusy;rm.onclick=()=>fsAskDelete([e]);btns.appendChild(rm);
  row.append(cb,mk('div','fs-icon',fsIcon(e)),info,btns);
  wrap.appendChild(row);
 });
 if(fsMore)wrap.appendChild(mk('div','empty','Only the first 1000 entries are shown'));
 el.innerHTML='';el.appendChild(wrap);
}
async function fsJob(onTick){
 while(true){
  let j=await fetch('/api/fs/job').then(r=>r.json());
  if(onTick)onTick(j);
  if(!j.running)return j;
  await new Promise(r=>setTimeout(r,400));
 }
}
function fsStatus(txt,color){let s=document.getElementById('status');s.textContent=txt;s.style.color=color||'#2980b9';}
// Folders are counted first, so the confirmation says what goes with them
async function fsAskDelete(items){
 if(!items.length||fsBusy)return;
 fsBusy=true;fsRender();
 let files=items.filter(e=>!e.d).length,dirs=items.filter(e=>e.d),inside=0,sub=0;
 try{
  for(const e of dirs){
   fsStatus('Counting '+e.n+'...');
   let r=await fetch('/api/fs/count',{method:'POST',body:new URLSearchParams({path:fsJoin(fsPath,e.n)})}).then(r=>r.json());
   if(!r.ok)throw r.msg||'Busy';
   let j=await fsJob();inside+=j.files;sub+=j.dirs;
  }
 }catch(err){fsStatus('Could not count: '+err,'#e74c3c');fsBusy=false;fsRender();return;}
 fsStatus('');fsBusy=false;fsRender();
 let parts=[];
 if(files)parts.push(files+' file'+(files>1?'s':''));
 if(dirs.length)parts.push(dirs.length+' folder'+(dirs.length>1?'s':'')+' with '+inside+' file'+(inside===1?'':'s')+(sub?' in '+sub+' subfolder'+(sub>1?'s':''):'')+' inside');
 let what=items.length===1?('"'+items[0].n+'"'+(items[0].d?' ('+inside+' file'+(inside===1?'':'s')+' inside)':'')):parts.join(' and ');
 modalCb=()=>fsDoDelete(items);
 document.getElementById('modalMsg').textContent='Delete '+what+'? This cannot be undone.';
 document.getElementById('modalDel').textContent='Delete';
 document.getElementById('modalBg').classList.add('show');
}
async function fsDoDelete(items){
 fsBusy=true;fsRender();
 let ok=0,fail=0;
 for(const e of items){
  fsStatus('Deleting '+e.n+'...');
  try{
   let r=await fetch('/api/fs/delete',{method:'POST',body:new URLSearchParams({path:fsJoin(fsPath,e.n)})}).then(r=>r.json());
   if(r.ok&&r.job){
    let j=await fsJob(j=>fsStatus('Deleting '+e.n+': '+j.files+' files...'));
    if(j.failed)fail++;else ok++;
   }else if(r.ok)ok++;else fail++;
  }catch(err){fail++;}
 }
 fsBusy=false;
 fsStatus(fail?('Deleted '+ok+', '+fail+' failed'):('Deleted '+ok+' item'+(ok>1?'s':'')),fail?'#e74c3c':'#2ecc71');
 setTimeout(()=>fsStatus(''),3000);
 fsLoad(fsPath);load();
}
function toggleSelectMode(){
 selectMode=!selectMode;
 if(!selectMode){selectedFiles.clear();updateBatchBtn();}
 document.getElementById('btnSel').className='btn btn-sel'+(selectMode?' active':'');
 renderFiles();
}
function toggleCheck(name){
 if(selectedFiles.has(name))selectedFiles.delete(name);else selectedFiles.add(name);
 updateBatchBtn();
 document.querySelectorAll('.file').forEach(el=>{
  let cb=el.querySelector('input');
  if(cb&&cb.dataset.name===name){el.classList.toggle('checked',selectedFiles.has(name));cb.checked=selectedFiles.has(name);}
 });
}
function updateBatchBtn(){
 let n=selectedFiles.size;
 document.getElementById('selCount').textContent=n;
 document.getElementById('selCountDl').textContent=n;
 document.getElementById('btnBatch').style.display=n>0?'':'none';
 document.getElementById('btnBatchDl').style.display=n>0?'':'none';
}
function renderFiles(){
 let el=document.getElementById('list');
 let filtered=allFiles.filter(f=>curTab==='videos'?f.isVideo:!f.isVideo);
 filtered.sort((a,b)=>b.name.localeCompare(a.name,undefined,{numeric:true}));
 if(!filtered.length){el.innerHTML='<div class="empty">No '+(curTab==='videos'?'videos':'photos')+' on SD card</div>';return;}
 let wrap=document.createElement('div');
 wrap.className=selectMode?'select-mode':'';
 filtered.forEach(f=>{
  let sz=f.size<1048576?(f.size/1024).toFixed(1)+' KB':(f.size/1048576).toFixed(1)+' MB';
  let chk=selectedFiles.has(f.name);
  let div=document.createElement('div');
  div.className='file'+(chk?' checked':'');
  // Built with DOM APIs, not HTML strings: a file name is untrusted (anyone can
  // put files on the card) and must never be parsed as markup or script.
  let mk=(tag,cls)=>{let e=document.createElement(tag);if(cls)e.className=cls;return e;};
  let cw=mk('div','chk-wrap'),cb=mk('input');
  cb.type='checkbox';cb.dataset.name=f.name;cb.checked=chk;
  cb.addEventListener('change',()=>toggleCheck(f.name));
  cw.appendChild(cb);
  let img=mk('img','thumb');img.loading='lazy';img.alt='';
  img.src='/api/preview?file='+encodeURIComponent(f.name);
  let info=mk('div','file-info'),nm=mk('div','file-name'),sze=mk('div','file-size');
  nm.textContent=f.name;sze.textContent=sz;info.append(nm,sze);
  let btns=mk('div','btns'),dl=mk('a','btn btn-dl'),del=mk('button','btn btn-del');
  dl.download='';dl.href='/api/download?file='+encodeURIComponent(f.name);dl.textContent='\u2B07';
  del.textContent='\u{1F5D1}';del.addEventListener('click',()=>confirmDel(f.name));
  btns.append(dl,del);
  div.append(cw,img,info,btns);
  wrap.appendChild(div);
 });
 el.innerHTML='';el.appendChild(wrap);
}
function load(){
 fetch('/api/info').then(r=>r.json()).then(d=>{
  if(d.error){document.getElementById('barText').textContent='SD card unavailable';return;}
  let pct=((d.used/d.total)*100).toFixed(1);
  document.getElementById('barFill').style.width=pct+'%';
  let fmt=b=>(b/1048576).toFixed(1)+' MB';
  document.getElementById('barText').textContent=fmt(d.used)+' / '+fmt(d.total)+' ('+fmt(d.free)+' free)';
 }).catch(()=>{document.getElementById('barText').textContent='Connection error';});
 fetch('/api/files').then(r=>r.json()).then(files=>{
  if(files.error){document.getElementById('list').innerHTML='<div class="err">'+files.error+'</div>';return;}
  allFiles=files;
  document.getElementById('cntPhotos').textContent=files.filter(f=>!f.isVideo).length;
  document.getElementById('cntVideos').textContent=files.filter(f=>f.isVideo).length;
  if(curTab!=='files')renderFiles();
 }).catch(()=>{document.getElementById('list').innerHTML='<div class="err">Connection error</div>';});
}
function confirmDel(name){
 modalCb=()=>doDelete([name]);
 document.getElementById('modalMsg').textContent='Delete '+name+'?';
 document.getElementById('modalBg').classList.add('show');
}
function confirmDeleteAll(){
 let names=allFiles.filter(f=>curTab==='videos'?f.isVideo:!f.isVideo).map(f=>f.name);
 if(!names.length)return;
 modalCb=()=>doDelete(names);
 document.getElementById('modalMsg').textContent='Delete all '+names.length+' '+(curTab==='videos'?'videos':'photos')+'?';
 document.getElementById('modalBg').classList.add('show');
}
function batchDelete(){
 let names=[...selectedFiles];if(!names.length)return;
 modalCb=()=>doDelete(names);
 document.getElementById('modalMsg').textContent='Delete '+names.length+' selected file'+(names.length>1?'s':'')+'?';
 document.getElementById('modalBg').classList.add('show');
}
function closeModal(){document.getElementById('modalBg').classList.remove('show');document.getElementById('modalDel').textContent='Delete';}
document.getElementById('modalDel').onclick=function(){let cb=modalCb;modalCb=null;closeModal();if(cb)cb();};
async function doDelete(names){
 let s=document.getElementById('status');
 let ok=0,fail=0;
 for(let i=0;i<names.length;i++){
  s.textContent='Deleting '+(i+1)+'/'+names.length+'...';s.style.color='#e67e22';
  try{let r=await fetch('/api/delete?file='+encodeURIComponent(names[i]),{method:'DELETE'});let d=await r.json();if(d.ok)ok++;else fail++;}catch(e){fail++;}
 }
 selectedFiles.clear();selectMode=false;
 document.getElementById('btnSel').className='btn btn-sel';updateBatchBtn();
 s.textContent=fail===0?'Deleted '+ok+' file'+(ok>1?'s':'')+'!':ok+' deleted, '+fail+' failed';
 s.style.color=fail===0?'#2ecc71':'#e74c3c';
 setTimeout(()=>{s.textContent='';load();},1500);
}
async function doDownload(names){
 let s=document.getElementById('status');
 for(let i=0;i<names.length;i++){
  s.textContent='Downloading '+(i+1)+'/'+names.length+'...';s.style.color='#2980b9';
  let a=document.createElement('a');a.href='/api/download?file='+encodeURIComponent(names[i]);a.download='';document.body.appendChild(a);a.click();document.body.removeChild(a);
  if(i<names.length-1) await new Promise(r=>setTimeout(r,800));
 }
 s.textContent='Started '+names.length+' download'+(names.length>1?'s':'')+'!';s.style.color='#2ecc71';
 setTimeout(()=>{s.textContent='';},2000);
}
function batchDownload(){let names=[...selectedFiles];if(names.length)doDownload(names);}
function downloadAll(){let names=allFiles.filter(f=>curTab==='videos'?f.isVideo:!f.isVideo).map(f=>f.name);if(names.length)doDownload(names);}
function loadWifi(){
 fetch('/api/wifi').then(r=>r.json()).then(d=>{
  document.getElementById('wSsid').value=d.ssid;
  document.getElementById('wPass').value='';
  document.getElementById('wHint').textContent=d.hasPass?'A password is currently set. Type a new one to change it.':'The network is currently open (no password).';
 }).catch(()=>{document.getElementById('wHint').textContent='Connection error';});
}
function saveWifi(){
 let ssid=document.getElementById('wSsid').value,pass=document.getElementById('wPass').value;
 let h=document.getElementById('wHint');
 if(ssid.length<1||ssid.length>32){h.textContent='SSID must be 1-32 characters.';return;}
 if(pass.length&&(pass.length<8||pass.length>63)){h.textContent='Password must be 8-63 characters, or empty for an open network.';return;}
 modalCb=()=>{
  fetch('/api/wifi',{method:'POST',body:new URLSearchParams({ssid:ssid,pass:pass})}).then(r=>r.json()).then(d=>{
   let s=document.getElementById('status');
   if(d.ok){s.textContent='Saved. The network is restarting: reconnect to "'+ssid+'" and reload this page.';s.style.color='#e67e22';}
   else{h.textContent=d.msg||'Save failed';}
  }).catch(()=>{h.textContent='Connection lost (network restarting?). Reconnect to "'+ssid+'".';});
 };
 document.getElementById('modalMsg').textContent='Restart WiFi as "'+ssid+'" ('+(pass.length?'password protected':'open network, no password')+')? You will be disconnected and must reconnect.';
 document.getElementById('modalDel').textContent='Save';
 document.getElementById('modalBg').classList.add('show');
}
function uploadFw(){
 let f=document.getElementById('fwFile').files[0],h=document.getElementById('fwHint');
 h.style.color='';
 if(!f){h.textContent='Choose a firmware .bin file first.';return;}
 if(!f.name.toLowerCase().endsWith('.bin')){h.textContent='The file must be a .bin (firmware.bin).';return;}
 modalCb=()=>{
  let fd=new FormData();fd.append('firmware',f,f.name);
  let x=new XMLHttpRequest();x.open('POST','/api/update');
  x.upload.onprogress=e=>{if(e.lengthComputable)h.textContent='Uploading... '+Math.round(e.loaded*100/e.total)+'%';};
  x.onload=()=>{let d={};try{d=JSON.parse(x.responseText);}catch(e){}
   if(x.status==200&&d.ok){h.textContent='Updated. The camera is restarting with the new firmware: this page stops working now.';h.style.color='#2ecc71';}
   else{h.textContent='Update failed: '+(d.msg||('HTTP '+x.status))+'. The camera keeps its current firmware.';h.style.color='#e74c3c';}};
  x.onerror=()=>{h.textContent='Connection lost during the upload. The camera keeps its current firmware.';h.style.color='#e74c3c';};
  h.textContent='Uploading... 0%';x.send(fd);
 };
 document.getElementById('modalMsg').textContent='Install '+f.name+' ('+(f.size/1048576).toFixed(2)+' MB)? The camera restarts when it finishes. Don\'t power it off meanwhile.';
 document.getElementById('modalDel').textContent='Install';
 document.getElementById('modalBg').classList.add('show');
}
// Send the phone/PC wall-clock time (local time expressed as epoch seconds) so the camera can set its clock.
fetch('/api/time',{method:'POST',body:new URLSearchParams({t:Math.floor(Date.now()/1000)-new Date().getTimezoneOffset()*60})}).catch(()=>{});
load();
</script>
</body>
</html>
)rawliteral";

// Largest photo /api/preview loads into PSRAM (HD photos are ~30-60 KB).
static const size_t PREVIEW_MAX_BYTES = 512 * 1024;

// ================= WIFI CREDENTIALS (NVS) =================
// Namespace "wifi", keys "ssid" and "pass". Missing keys fall back to the
// WIFI_DEFAULT_* values; an empty password means an open network.
void loadWiFiCredentials(String &ssid, String &pass) {
  Preferences p;
  p.begin("wifi", false);  // read-write so a first boot creates the namespace instead of failing
  // isKey() first: getString() on a missing key logs an error on every call
  ssid = p.isKey("ssid") ? p.getString("ssid", WIFI_DEFAULT_SSID) : String(WIFI_DEFAULT_SSID);
  pass = p.isKey("pass") ? p.getString("pass", WIFI_DEFAULT_PASS) : String(WIFI_DEFAULT_PASS);
  p.end();
  if (ssid.length() == 0) ssid = WIFI_DEFAULT_SSID;  // never start an AP with an empty name
}

static void saveWiFiCredentials(const String &ssid, const String &pass) {
  Preferences p;
  p.begin("wifi", false);
  p.putString("ssid", ssid);
  p.putString("pass", pass);
  p.end();
}

// Restore defaults (open network, default SSID) by erasing the stored values.
void resetWiFiCredentials() {
  Preferences p;
  p.begin("wifi", false);
  p.clear();
  p.end();
  Serial.println("[WIFI] Credentials reset to defaults.");
}

// Start the soft AP with the stored credentials (open network if no password).
static void startSoftAP() {
  String ssid, pass;
  loadWiFiCredentials(ssid, pass);
  WiFi.softAP(ssid.c_str(), pass.length() ? pass.c_str() : nullptr);
  Serial.printf("[WIFI] AP '%s' (%s)\n", ssid.c_str(), pass.length() ? "WPA2" : "open");
}

// Announce the portal as http://camera.local (mDNS responder + an _http._tcp
// service so browsers/Bonjour browsers can discover it). Restarted together with
// the AP: the responder is bound to the AP interface, which a restart recreates.
static void startMdns() {
  MDNS.end();
  if (MDNS.begin(WIFI_MDNS_HOST)) {
    MDNS.addService("http", "tcp", 80);
    // Lets the Arduino IDE list the camera as a network port. ArduinoOTA's own
    // responder is disabled (see startOta()) because this function restarts mDNS.
    MDNS.enableArduino(OTA_PORT, false);
    Serial.printf("[WIFI] mDNS: http://%s.local\n", WIFI_MDNS_HOST);
  } else {
    Serial.println("[ERR] mDNS responder failed to start (use the IP)");
  }
}

static bool hasControlChars(const String &s) {
  for (size_t i = 0; i < s.length(); i++) {
    uint8_t c = (uint8_t)s[i];
    if (c < 0x20 || c == 0x7F) return true;
  }
  return false;
}

static String jsonEscape(const String &s) {
  String out;
  out.reserve(s.length() + 8);
  for (size_t i = 0; i < s.length(); i++) {
    char c = s[i];
    if (c == '"' || c == '\\') out += '\\';
    out += c;
  }
  return out;
}

// Deferred AP restart: runs in its own short-lived task so the async server
// callback that triggered it can finish sending its response first.
static std::atomic<bool> wifiRestartPending{false};

static void wifiRestartTask(void *) {
  vTaskDelay(pdMS_TO_TICKS(1500));  // let the HTTP response flush to the client
  if (appState == STATE_WIFI_MODE && webServer) {
    startSoftAP();
    vTaskDelay(pdMS_TO_TICKS(100));
    startMdns();
    drawWiFiQRScreen(WiFi.softAPIP());  // refresh the pairing screen with the new data
  }
  wifiRestartPending = false;
  vTaskDelete(nullptr);
}

// ================= FIRMWARE UPDATE (OTA) =================
// Two ways in, both only while the WiFi Transfer screen is open:
//  - the portal's "Firmware update" section uploads firmware.bin to /api/update;
//  - PlatformIO / the Arduino IDE push it with espota (ArduinoOTA, UDP/TCP 3232),
//    e.g. `pio run -e ili9488 -t upload --upload-port camera.local`.
// Both write the inactive app slot through the Update library, which checks the
// image before switching to it, so a failed or cut transfer keeps the old firmware.
// There is no separate password: joining the camera's network is the access check
// (set a WiFi password in the portal to restrict it).
std::atomic<bool> otaActive{false};   // an update is being written: the screen can't be left

static AsyncWebServerRequest *otaOwner = nullptr;  // portal upload that owns Update (async_tcp task only)
static bool otaPortalOk = false;                   // the owner's upload was written and verified
static String otaPortalErr;
static int otaLastPct = -1;
static bool otaArduinoStarted = false;             // ArduinoOTA got past Update.begin()
static std::atomic<bool> otaTaskStop{false};
static std::atomic<bool> otaTaskRunning{false};

static const int OTA_BAR_X = 40, OTA_BAR_Y = 150, OTA_BAR_W = SCREEN_W - 80, OTA_BAR_H = 36;

// Full progress screen. Short mutex timeouts: called from the async_tcp and OTA
// tasks, which must not block for long (a skipped frame only delays the bar).
static void otaDrawScreen(const char *title, uint16_t color, const char *msg, const char *foot) {
  if (xSemaphoreTake(spiMutex, pdMS_TO_TICKS(500)) != pdTRUE) return;
  tft.fillScreen(TFT_BLACK);
  uiDrawHeader(title, color, false);
  uiFont(&fonts::FreeSansBold12pt7b);
  tft.setTextDatum(middle_center);
  tft.setTextColor(TFT_WHITE);
  tft.drawString(msg, SCREEN_W / 2, 110);
  tft.drawRect(OTA_BAR_X - 3, OTA_BAR_Y - 3, OTA_BAR_W + 6, OTA_BAR_H + 6, TFT_WHITE);
  uiFont(&fonts::FreeSans9pt7b);
  tft.setTextColor(0x9CF3);
  tft.drawString(foot, SCREEN_W / 2, 280);
  uiResetFont();
  xSemaphoreGive(spiMutex);
}

static void otaDrawProgress(int pct) {
  if (pct < 0) pct = 0;
  if (pct > 100) pct = 100;
  if (pct == otaLastPct) return;
  if (xSemaphoreTake(spiMutex, pdMS_TO_TICKS(100)) != pdTRUE) return;
  otaLastPct = pct;
  int w = OTA_BAR_W * pct / 100;
  tft.fillRect(OTA_BAR_X, OTA_BAR_Y, w, OTA_BAR_H, TFT_GREEN);
  tft.fillRect(OTA_BAR_X + w, OTA_BAR_Y, OTA_BAR_W - w, OTA_BAR_H, TFT_BLACK);
  tft.fillRect(SCREEN_W / 2 - 60, 200, 120, 40, TFT_BLACK);
  uiFont(&fonts::FreeSansBold18pt7b);
  tft.setTextDatum(middle_center);
  tft.setTextColor(TFT_WHITE);
  char buf[8];
  snprintf(buf, sizeof(buf), "%d%%", pct);
  tft.drawString(buf, SCREEN_W / 2, 220);
  uiResetFont();
  xSemaphoreGive(spiMutex);
}

static void otaStartScreen(const char *from) {
  otaLastPct = -1;
  otaDrawScreen("FIRMWARE UPDATE", TFT_ORANGE, from, "Don't power off the camera");
  otaDrawProgress(0);
}

static void otaDoneScreen() {
  otaDrawScreen("FIRMWARE UPDATE", TFT_GREEN, "Update OK, restarting...", "The camera starts on the viewfinder");
}

// Shows the error for a moment, then the pairing screen again. Its own task: the
// callers (async_tcp, OTA task) must not sleep.
static void otaRedrawPairingTask(void *) {
  vTaskDelay(pdMS_TO_TICKS(2500));
  if (appState == STATE_WIFI_MODE && !otaActive) drawWiFiQRScreen(WiFi.softAPIP());
  vTaskDelete(nullptr);
}

// A failed update leaves the old firmware running and the WiFi screen usable.
static void otaFailed(const char *why) {
  Serial.printf("[OTA] Update failed: %s\n", why);
  otaActive = false;
  otaDrawScreen("UPDATE FAILED", TFT_RED, why, "The camera keeps its current firmware");
  xTaskCreate(otaRedrawPairingTask, "otaRedraw", 4096, nullptr, 1, nullptr);
}

static void otaRebootTask(void *) {
  vTaskDelay(pdMS_TO_TICKS(1500));  // let the HTTP response reach the browser
  Serial.println("[OTA] Restarting into the new firmware");
  Serial.flush();
  ESP.restart();
}

// Portal upload (async_tcp task). Chunks of a multipart POST to /api/update.
static void otaUploadChunk(AsyncWebServerRequest *request, const String &filename, size_t index,
                           uint8_t *data, size_t len, bool final) {
  if (index == 0) {
    if (otaOwner || Update.isRunning()) {   // another update is writing the flash
      otaPortalErr = "Another update is in progress";
      return;
    }
    if (!Update.begin(UPDATE_SIZE_UNKNOWN, U_FLASH)) {
      otaPortalErr = String("Can't start: ") + Update.errorString();
      return;
    }
    otaOwner = request;
    otaPortalOk = false;
    otaPortalErr = "";
    otaActive = true;
    Serial.printf("[OTA] Portal upload: %s (%u bytes with form data)\n", filename.c_str(),
                  (unsigned)request->contentLength());
    // A browser that goes away mid-upload never sends `final`: release the flash.
    request->onDisconnect([request]() {
      if (otaOwner == request) {
        Update.abort();
        otaOwner = nullptr;
        otaFailed("Upload interrupted");
      }
    });
    otaStartScreen("Receiving firmware from the portal");
  }
  if (otaOwner != request) return;

  if (len && Update.write(data, len) != len) {
    otaPortalErr = Update.errorString();
    Update.abort();
    otaOwner = nullptr;
    otaFailed(otaPortalErr.c_str());
    return;
  }
  size_t total = request->contentLength();
  if (total) otaDrawProgress((int)((index + len) * 100 / total));

  if (final) {
    otaOwner = nullptr;
    if (Update.end(true)) {   // verifies the image and makes it the boot partition
      otaPortalOk = true;
      Serial.printf("[OTA] Portal upload written: %u bytes\n", (unsigned)(index + len));
    } else {
      otaPortalErr = Update.errorString();
      otaFailed(otaPortalErr.c_str());
    }
  }
}

// ArduinoOTA (espota) runs its whole transfer inside handle(), so it gets its own task.
static void otaTask(void *) {
  while (!otaTaskStop) {
    ArduinoOTA.handle();
    vTaskDelay(pdMS_TO_TICKS(20));
  }
  otaTaskRunning = false;
  vTaskDelete(nullptr);
}

static void startOta() {
  ArduinoOTA.setHostname(WIFI_MDNS_HOST);
  ArduinoOTA.setPort(OTA_PORT);
  ArduinoOTA.setMdnsEnabled(false);   // startMdns() owns the responder and restarts it
  ArduinoOTA.setRebootOnSuccess(true);
  ArduinoOTA.onStart([]() {
    otaArduinoStarted = true;
    otaActive = true;
    Serial.println("[OTA] Network upload started");
    otaStartScreen("Receiving firmware over WiFi");
  });
  ArduinoOTA.onProgress([](unsigned int done, unsigned int total) {
    if (total) otaDrawProgress((int)((uint64_t)done * 100 / total));
  });
  ArduinoOTA.onEnd([]() {
    Serial.println("[OTA] Network upload written");
    otaDoneScreen();
  });
  ArduinoOTA.onError([](ota_error_t err) {
    // Errors before onStart (e.g. a portal update already owns the flash) leave
    // the screen and otaActive to whoever owns them.
    if (!otaArduinoStarted) {
      Serial.printf("[OTA] Network upload refused (error %d)\n", (int)err);
      return;
    }
    otaArduinoStarted = false;
    otaFailed(err == OTA_RECEIVE_ERROR ? "Transfer interrupted"
              : err == OTA_END_ERROR   ? "Invalid firmware image"
                                       : "Network update error");
  });
  ArduinoOTA.begin();
  otaTaskStop = false;
  otaTaskRunning = true;
  if (xTaskCreatePinnedToCore(otaTask, "ota", 8192, nullptr, 1, nullptr, 0) != pdPASS) {
    otaTaskRunning = false;
    ArduinoOTA.end();
    Serial.println("[ERR] Could not start the OTA task");
    return;
  }
  Serial.printf("[OTA] Network updates on %s.local:%d\n", WIFI_MDNS_HOST, OTA_PORT);
}

static void stopOta() {
  otaTaskStop = true;
  for (int i = 0; i < 100 && otaTaskRunning; i++) vTaskDelay(pdMS_TO_TICKS(10));
  ArduinoOTA.end();
}

// ================= FILES TAB (whole-card explorer) =================
// Any path on the card: absolute, no "..", no "//", no backslash, quote or control
// characters (it ends up in headers and JSON), at most 200 bytes. UTF-8 names
// written by a computer are allowed. "/" itself only where it makes sense (listing).
static bool validatePathParam(const String &raw, String &out, bool allowRoot) {
  if (raw.length() == 0 || raw.length() > 200) return false;
  String p = raw.startsWith("/") ? raw : "/" + raw;
  for (size_t i = 0; i < p.length(); i++) {
    uint8_t c = (uint8_t)p[i];
    if (c < 0x20 || c == 0x7F || c == '\\' || c == '"') return false;
  }
  if (p.indexOf("..") >= 0 || p.indexOf("//") >= 0) return false;
  while (p.length() > 1 && p.endsWith("/")) p.remove(p.length() - 1);
  if (p == "/" && !allowRoot) return false;
  out = p;
  return true;
}

static bool hasJsonUnsafeChars(const String &s) {
  for (size_t i = 0; i < s.length(); i++) {
    uint8_t c = (uint8_t)s[i];
    if (c < 0x20 || c == 0x7F) return true;
  }
  return false;
}

// Folder count / delete runs in its own task: a big folder (e.g. /.thumbs with a
// thumbnail per file) takes longer than the async_tcp task may block. One job at
// a time; the page polls /api/fs/job.
struct FsJob {
  std::atomic<bool> running{false};
  bool dry = false;                 // true = only count
  char path[208] = "";
  std::atomic<int> files{0}, dirs{0}, failed{0};
};
static FsJob fsJob;
static const int FS_MAX_DEPTH = 16;

// Yield the bus every few entries so the display, touch and downloads keep going.
static void fsYield(int &n) {
  if (++n % 32 == 0) {
    xSemaphoreGive(spiMutex);
    vTaskDelay(1);
    xSemaphoreTake(spiMutex, portMAX_DELAY);
  }
}

// Counts the files and folders under `dir` (one directory handle open at a time).
static void fsCountTree(const String &dir, int depth) {
  if (depth > FS_MAX_DEPTH) { fsJob.failed++; return; }
  std::vector<String> subs;
  if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
    File d = SD.open(dir);
    if (d && d.isDirectory()) {
      int n = 0;
      bool isDir = false;
      String p = d.getNextFileName(&isDir);
      while (p.length()) {
        if (isDir) subs.push_back(p);
        else fsJob.files++;
        fsYield(n);
        p = d.getNextFileName(&isDir);
      }
    }
    if (d) d.close();
    xSemaphoreGive(spiMutex);
  }
  for (const String &sub : subs) {
    fsJob.dirs++;
    fsCountTree(sub, depth + 1);
  }
}

// Deletes everything under `dir`, then `dir` itself. Entries are read in batches
// with the folder closed before deleting them; entries that could not be deleted
// stay first in the folder, so the next batch skips that many.
static bool fsDeleteTree(const String &dir, int depth) {
  if (depth > FS_MAX_DEPTH) { fsJob.failed++; return false; }
  int failedHere = 0;
  while (true) {
    std::vector<String> batch;
    std::vector<bool> batchDir;
    if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
      File d = SD.open(dir);
      if (d && d.isDirectory()) {
        bool isDir = false;
        int skipped = 0;
        String p = d.getNextFileName(&isDir);
        while (p.length() && skipped < failedHere) { skipped++; p = d.getNextFileName(&isDir); }
        while (p.length() && batch.size() < 32) {
          batch.push_back(p);
          batchDir.push_back(isDir);
          p = d.getNextFileName(&isDir);
        }
      }
      if (d) d.close();
      xSemaphoreGive(spiMutex);
    }
    if (batch.empty()) break;
    for (size_t i = 0; i < batch.size(); i++) {
      if (batchDir[i]) {
        if (!fsDeleteTree(batch[i], depth + 1)) failedHere++;
        continue;
      }
      bool ok = false;
      if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
        ok = SD.remove(batch[i]);
        xSemaphoreGive(spiMutex);
      }
      if (ok) fsJob.files++;
      else { fsJob.failed++; failedHere++; }
      if (fsJob.files % 16 == 0) vTaskDelay(1);
    }
  }
  bool ok = false;
  if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
    ok = SD.rmdir(dir);
    xSemaphoreGive(spiMutex);
  }
  if (ok) fsJob.dirs++;
  else fsJob.failed++;
  return ok;
}

static void fsJobTask(void *) {
  const String path = fsJob.path;
  const uint32_t t0 = millis();
  if (fsJob.dry) fsCountTree(path, 0);
  else           fsDeleteTree(path, 0);
  Serial.printf("[WIFI] %s %s: %d files, %d folders, %d failed (%lu ms)\n",
                fsJob.dry ? "Counted" : "Deleted", path.c_str(), fsJob.files.load(),
                fsJob.dirs.load(), fsJob.failed.load(), (unsigned long)(millis() - t0));
  fsJob.running = false;
  vTaskDelete(nullptr);
}

static bool fsStartJob(const String &path, bool dry) {
  bool expected = false;
  if (!fsJob.running.compare_exchange_strong(expected, true)) return false;
  fsJob.dry = dry;
  strlcpy(fsJob.path, path.c_str(), sizeof(fsJob.path));
  fsJob.files = 0;
  fsJob.dirs = 0;
  fsJob.failed = 0;
  if (xTaskCreatePinnedToCore(fsJobTask, "fsJob", 8192, nullptr, 1, nullptr, 0) != pdPASS) {
    fsJob.running = false;
    return false;
  }
  return true;
}

// Is `path` a folder? -1 = doesn't exist.
static int fsIsDir(const String &path) {
  int r = -1;
  if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
    File f = SD.open(path);
    if (f) r = f.isDirectory() ? 1 : 0;
    if (f) f.close();
    xSemaphoreGive(spiMutex);
  }
  return r;
}

// Shared validation for every `file=` parameter: root-level .jpg/.avi names only.
// On success stores the normalised "/name" in `out` and whether it is a video.
static bool validateFileParam(const String &raw, String &out, bool *isAvi = nullptr) {
  if (raw.length() == 0 || raw.length() > 64) return false;
  String name = raw.startsWith("/") ? raw.substring(1) : raw;  // at most one leading '/'
  if (name.length() == 0) return false;
  for (size_t i = 0; i < name.length(); i++) {
    uint8_t c = (uint8_t)name[i];
    if (c < 0x20 || c > 0x7E) return false;               // printable ASCII only
    if (c == '/' || c == '\\' || c == '"') return false;  // no subdirs, no header-breaking quote
  }
  if (name.indexOf("..") >= 0) return false;
  String lower = name;
  lower.toLowerCase();
  bool jpg = lower.endsWith(".jpg");
  bool avi = lower.endsWith(".avi");
  if (!jpg && !avi) return false;
  out = "/" + name;
  if (isAvi) *isAvi = avi;
  return true;
}

// Start WiFi AP mode: deinit camera, start softAP + web server, show TFT info.
void startWiFiMode() {
  if (appState == STATE_WIFI_MODE) return;

  Serial.println("[WIFI] Entering WiFi mode...");

  // Tell other tasks to stop using camera & TFT immediately
  appState = STATE_WIFI_MODE;
  vTaskDelay(pdMS_TO_TICKS(150));

  // Deinit camera — frees PSRAM for WiFi stack
  esp_camera_deinit();

  // Start WiFi AP
  WiFi.mode(WIFI_AP);
  startSoftAP();
  delay(100);
  IPAddress ip = WiFi.softAPIP();
  Serial.printf("[WIFI] AP started: IP %s\n", ip.toString().c_str());
  startMdns();

  // Allocate and configure web server
  webServer = new AsyncWebServer(80);

  // Route: main page
  webServer->on("/", HTTP_GET, [](AsyncWebServerRequest *request) {
    request->send(200, "text/html", INDEX_HTML);
  });

  // Route: SD info JSON — validates SD mount before access
  webServer->on("/api/info", HTTP_GET, [](AsyncWebServerRequest *request) {
    if (!globalSDState.isMounted) {
      request->send(200, "application/json", "{\"error\":\"SD card not mounted\",\"total\":0,\"used\":0,\"free\":0}");
      return;
    }
    uint64_t total = 0, used = 0;
    if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
      total = SD.totalBytes();
      used  = SD.usedBytes();
      xSemaphoreGive(spiMutex);
    }
    char buf[128];
    snprintf(buf, sizeof(buf),
             "{\"total\":%llu,\"used\":%llu,\"free\":%llu}",
             total, used, total - used);
    request->send(200, "application/json", buf);
  });

  // Route: file list JSON — validates SD mount before scan
  webServer->on("/api/files", HTTP_GET, [](AsyncWebServerRequest *request) {
    if (!globalSDState.isMounted) {
      request->send(200, "application/json", "{\"error\":\"SD card not mounted\"}");
      return;
    }
    String json = "[";
    json.reserve(4096);
    bool first = true;
    // Release spiMutex every few entries: each openNextFile() reads the card, and
    // with hundreds of files one long hold stalled the display, the touch and
    // this async_tcp task (watchdog). The SD monitor doesn't remount in WiFi mode,
    // so the directory handle stays valid between batches.
    const int BATCH = 16;
    if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
      File root = SD.open("/");
      if (root) {
        int inBatch = 0;
        File f = root.openNextFile();
        while (f) {
          if (!f.isDirectory()) {
            String name = f.name();
            // Only what the other routes accept (.jpg/.avi, printable ASCII,
            // <= 64 chars): anything else could be listed but not opened.
            String valid;
            bool isAvi = false;
            if (validateFileParam(name, valid, &isAvi)) {
              if (!first) json += ",";
              first = false;
              json += "{\"name\":\"";
              json += jsonEscape(valid.substring(1));
              json += "\",\"size\":";
              json += String((unsigned long)f.size());
              json += ",\"isVideo\":";
              json += isAvi ? "true" : "false";
              json += "}";
            }
          }
          f.close();
          if (++inBatch >= BATCH) {
            inBatch = 0;
            xSemaphoreGive(spiMutex);
            vTaskDelay(1);
            xSemaphoreTake(spiMutex, portMAX_DELAY);
          }
          f = root.openNextFile();
        }
        root.close();
      }
      xSemaphoreGive(spiMutex);
    }
    json += "]";
    request->send(200, "application/json", json);
  });

  // Route: download file (Content-Length aware, forced download via HTML download attr)
  // Uses shared_ptr<File> so the file is auto-closed if client disconnects mid-transfer.
  // Content-Length is set explicitly so browsers can show download progress.
  webServer->on("/api/download", HTTP_GET, [](AsyncWebServerRequest *request) {
    if (!request->hasParam("file")) {
      request->send(400, "text/plain", "Missing file param");
      return;
    }
    if (!globalSDState.isMounted) {
      request->send(503, "text/plain", "SD card not mounted");
      return;
    }
    String filename;
    bool isAviDl = false;
    if (!validateFileParam(request->getParam("file")->value(), filename, &isAviDl)) {
      request->send(400, "text/plain", "Invalid file name");
      return;
    }

    // Open file and read its size — shared_ptr ensures RAII cleanup
    auto fp = std::make_shared<File>();
    bool opened = false;
    size_t fileSize = 0;
    if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
      *fp = SD.open(filename, FILE_READ);
      opened = (bool)*fp;
      if (opened) fileSize = fp->size();
      xSemaphoreGive(spiMutex);
    }
    if (!opened) {
      request->send(404, "text/plain", "File not found");
      return;
    }

    String contentType = isAviDl ? "video/avi" : "image/jpeg";

    // Extract just the basename for the Content-Disposition header
    String basename = filename;
    int slash = basename.lastIndexOf('/');
    if (slash >= 0) basename = basename.substring(slash + 1);

    // Use chunked response but set Content-Length header explicitly.
    // This lets browsers know the total size for download progress bars.
    AsyncWebServerResponse *response = request->beginChunkedResponse(
      contentType.c_str(),
      [fp](uint8_t *buffer, size_t maxLen, size_t index) -> size_t {
        if (!*fp) return 0;
        size_t bytesRead = 0;
        if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
          bytesRead = fp->read(buffer, maxLen);
          if (bytesRead == 0) {
            fp->close();
          }
          xSemaphoreGive(spiMutex);
        }
        return bytesRead;
      }
    );
    // Force browser to save with the original filename (e.g. vid_1.avi, hd_pic_2.jpg)
    response->addHeader("Content-Disposition", "attachment; filename=\"" + basename + "\"");
    response->addHeader("Content-Length", String(fileSize));
    request->send(response);
  });

  // Route: preview file inline (for thumbnail <img> tags — no Content-Disposition)
  // For .jpg files: streams the full file as before.
  // For .avi files: extracts frame 12 JPEG from MOVI list and sends it.
  webServer->on("/api/preview", HTTP_GET, [](AsyncWebServerRequest *request) {
    if (!request->hasParam("file")) {
      request->send(400, "text/plain", "Missing file param");
      return;
    }
    if (!globalSDState.isMounted) {
      request->send(503, "text/plain", "SD not mounted");
      return;
    }
    String filename;
    bool isAvi = false;
    if (!validateFileParam(request->getParam("file")->value(), filename, &isAvi)) {
      request->send(400, "text/plain", "Invalid file name");
      return;
    }

    // Fast path: the gallery thumbnail saved in /.thumbs, encoded as a small JPEG
    // (~3-4 KB instead of a 30-60 KB photo; the page shows them at 80x45).
    {
      const size_t pixBytes = (size_t)THUMB_W * THUMB_H * 2;
      uint16_t *pix = (uint16_t*)ps_malloc(pixBytes);
      uint8_t *jpg = nullptr;
      size_t jpgLen = 0;
      bool ok = pix && thumbReadFile(filename.c_str(), pix);
      if (ok) {
        // Sprite pixels are byte-swapped RGB565 (big-endian), as the camera's
        // RGB565, which is what fmt2jpg expects.
        ok = fmt2jpg((uint8_t*)pix, pixBytes, THUMB_W, THUMB_H, PIXFORMAT_RGB565, 85, &jpg, &jpgLen);
      }
      free(pix);
      if (ok && jpg && jpgLen > 0) {
        auto bufPtr = std::shared_ptr<uint8_t>(jpg, free);
        AsyncWebServerResponse *response = request->beginResponse(
          "image/jpeg", jpgLen,
          [bufPtr, jpgLen](uint8_t *buffer, size_t maxLen, size_t index) -> size_t {
            if (index >= jpgLen) return 0;
            size_t n = jpgLen - index;
            if (n > maxLen) n = maxLen;
            memcpy(buffer, bufPtr.get() + index, n);
            return n;
          }
        );
        response->addHeader("Cache-Control", "max-age=300");
        request->send(response);
        return;
      }
      if (jpg) free(jpg);
    }

    if (isAvi) {
      // AVI video thumbnail: extract a single JPEG frame into PSRAM, send it.
      // We use a temporary ps_malloc buffer because the async callback would need
      // the file open across multiple chunks — but we want to extract and close.
      uint8_t *thumbBuf = (uint8_t*)ps_malloc(REC_BUF_SIZE);
      if (!thumbBuf) {
        request->send(500, "text/plain", "PSRAM alloc failed");
        return;
      }
      size_t thumbLen = 0;
      if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
        File aviFile = SD.open(filename, FILE_READ);
        if (aviFile) {
          thumbLen = extractAVIFrame(aviFile, thumbBuf, REC_BUF_SIZE, 12);
          aviFile.close();
        }
        xSemaphoreGive(spiMutex);
      }
      if (thumbLen == 0) {
        free(thumbBuf);
        request->send(404, "text/plain", "No frame found");
        return;
      }
      // Wrap buffer in shared_ptr for automatic cleanup after response
      auto bufPtr = std::shared_ptr<uint8_t>(thumbBuf, free);
      size_t totalLen = thumbLen;
      AsyncWebServerResponse *response = request->beginChunkedResponse(
        "image/jpeg",
        [bufPtr, totalLen](uint8_t *buffer, size_t maxLen, size_t index) -> size_t {
          if (index >= totalLen) return 0;
          size_t remain = totalLen - index;
          size_t toSend = (remain < maxLen) ? remain : maxLen;
          memcpy(buffer, bufPtr.get() + index, toSend);
          return toSend;
        }
      );
      response->addHeader("Cache-Control", "max-age=300");
      request->send(response);
    } else {
      // JPEG photo: read the whole file under one spiMutex take, then serve it
      // from PSRAM. Streaming took the shared SPI bus once per TCP chunk (~1.4 KB,
      // 30-40 times per photo), competing with the camera and display.
      size_t fileLen = 0;
      uint8_t *photoBuf = nullptr;
      bool found = false;
      if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
        File f = SD.open(filename, FILE_READ);
        if (f) {
          found = true;
          fileLen = f.size();
          if (fileLen > 0 && fileLen <= PREVIEW_MAX_BYTES) {
            photoBuf = (uint8_t*)ps_malloc(fileLen);
            if (photoBuf && f.read(photoBuf, fileLen) != fileLen) { free(photoBuf); photoBuf = nullptr; }
          }
          f.close();
        }
        xSemaphoreGive(spiMutex);
      }
      if (!found) {
        request->send(404, "text/plain", "Not found");
        return;
      }
      if (!photoBuf) {
        request->send(500, "text/plain", "Photo too large or out of memory");
        return;
      }
      auto bufPtr = std::shared_ptr<uint8_t>(photoBuf, free);
      AsyncWebServerResponse *response = request->beginResponse(
        "image/jpeg", fileLen,
        [bufPtr, fileLen](uint8_t *buffer, size_t maxLen, size_t index) -> size_t {
          if (index >= fileLen) return 0;
          size_t n = fileLen - index;
          if (n > maxLen) n = maxLen;
          memcpy(buffer, bufPtr.get() + index, n);
          return n;
        }
      );
      // Cache thumbnails in browser for 5 min — avoid re-downloading on page reload
      response->addHeader("Cache-Control", "max-age=300");
      request->send(response);
    }
  });

  // Route: delete file — validates SD mount
  webServer->on("/api/delete", HTTP_DELETE, [](AsyncWebServerRequest *request) {
    if (!request->hasParam("file")) {
      request->send(400, "application/json", "{\"ok\":false,\"msg\":\"Missing file param\"}");
      return;
    }
    if (!globalSDState.isMounted) {
      request->send(200, "application/json", "{\"ok\":false,\"msg\":\"SD card not mounted\"}");
      return;
    }
    String filename;
    if (!validateFileParam(request->getParam("file")->value(), filename)) {
      request->send(400, "application/json", "{\"ok\":false,\"msg\":\"Invalid file name\"}");
      return;
    }

    bool ok = false;
    if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
      ok = SD.remove(filename);
      xSemaphoreGive(spiMutex);
    }
    if (ok) {
      thumbRemoveFile(filename.c_str());
      request->send(200, "application/json", "{\"ok\":true}");
      Serial.printf("[WIFI] Deleted: %s\n", filename.c_str());
    } else {
      request->send(200, "application/json", "{\"ok\":false,\"msg\":\"Delete failed\"}");
    }
  });

  // Route: current WiFi settings (never exposes the password itself)
  webServer->on("/api/wifi", HTTP_GET, [](AsyncWebServerRequest *request) {
    String ssid, pass;
    loadWiFiCredentials(ssid, pass);
    String json = "{\"ssid\":\"" + jsonEscape(ssid) + "\",\"hasPass\":" + (pass.length() ? "true" : "false") + "}";
    request->send(200, "application/json", json);
  });

  // Route: change SSID/password (form fields "ssid", "pass"). Empty pass = open network.
  // Responds first; the AP restarts ~1.5 s later from its own task.
  webServer->on("/api/wifi", HTTP_POST, [](AsyncWebServerRequest *request) {
    if (!request->hasParam("ssid", true)) {
      request->send(400, "application/json", "{\"ok\":false,\"msg\":\"Missing ssid\"}");
      return;
    }
    String ssid = request->getParam("ssid", true)->value();
    String pass = request->hasParam("pass", true) ? request->getParam("pass", true)->value() : "";
    if (ssid.length() < 1 || ssid.length() > 32 || hasControlChars(ssid)) {
      request->send(400, "application/json", "{\"ok\":false,\"msg\":\"SSID must be 1-32 characters\"}");
      return;
    }
    if (pass.length() != 0 && (pass.length() < 8 || pass.length() > 63)) {
      request->send(400, "application/json", "{\"ok\":false,\"msg\":\"Password must be 8-63 characters or empty\"}");
      return;
    }
    if (hasControlChars(pass)) {
      request->send(400, "application/json", "{\"ok\":false,\"msg\":\"Invalid characters in password\"}");
      return;
    }
    bool expected = false;
    if (!wifiRestartPending.compare_exchange_strong(expected, true)) {
      request->send(409, "application/json", "{\"ok\":false,\"msg\":\"Restart already in progress\"}");
      return;
    }
    saveWiFiCredentials(ssid, pass);
    Serial.printf("[WIFI] Credentials updated via portal (SSID '%s', %s)\n", ssid.c_str(), pass.length() ? "WPA2" : "open");
    request->send(200, "application/json", "{\"ok\":true}");
    if (xTaskCreate(wifiRestartTask, "wifiRestart", 4096, nullptr, 1, nullptr) != pdPASS) {
      wifiRestartPending = false;
      Serial.println("[ERR] Could not start WiFi restart task");
    }
  });

  // Route: set the system clock from the browser. `t` = epoch seconds already shifted by the
  // browser's timezone offset, so with TZ left at UTC time()/localtime() give the user's wall clock.
  webServer->on("/api/time", HTTP_POST, [](AsyncWebServerRequest *request) {
    if (!request->hasParam("t", true)) {
      request->send(400, "application/json", "{\"ok\":false,\"msg\":\"Missing t\"}");
      return;
    }
    long long t = strtoll(request->getParam("t", true)->value().c_str(), nullptr, 10);
    // Sanity range: 2024-01-01 .. 2100-01-01
    if (t < 1704067200LL || t > 4102444800LL) {
      request->send(400, "application/json", "{\"ok\":false,\"msg\":\"Time out of range\"}");
      return;
    }
    clockSet((time_t)t);   // system clock + DS3231 (if present)
    struct tm tmv;
    time_t now = (time_t)t;
    gmtime_r(&now, &tmv);
    Serial.printf("[WIFI] Clock set from browser: %04d-%02d-%02d %02d:%02d:%02d\n",
                  tmv.tm_year + 1900, tmv.tm_mon + 1, tmv.tm_mday, tmv.tm_hour, tmv.tm_min, tmv.tm_sec);
    request->send(200, "application/json", "{\"ok\":true}");
  });

  // ---- Files tab: browse the whole card ----
  // List one folder: {"path":"/x","entries":[{"n":name,"d":isDir,"s":size,"t":mtime}],"more":bool}
  webServer->on("/api/fs/list", HTTP_GET, [](AsyncWebServerRequest *request) {
    if (!globalSDState.isMounted) {
      request->send(503, "application/json", "{\"error\":\"SD card not mounted\"}");
      return;
    }
    String path;
    if (!validatePathParam(request->hasParam("path") ? request->getParam("path")->value() : "/", path, true)) {
      request->send(400, "application/json", "{\"error\":\"Invalid path\"}");
      return;
    }
    static const int MAX_ENTRIES = 1000;   // bounds the response (heap)
    String json = "{\"path\":\"" + jsonEscape(path) + "\",\"entries\":[";
    json.reserve(8192);
    bool first = true, more = false, isDir = true;
    int count = 0;
    if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
      File d = SD.open(path);
      isDir = d && d.isDirectory();
      if (isDir) {
        int n = 0;
        File f = d.openNextFile();
        while (f) {
          if (count >= MAX_ENTRIES) { more = true; f.close(); break; }
          String name = f.name();
          int slash = name.lastIndexOf('/');
          if (slash >= 0) name = name.substring(slash + 1);
          if (name.length() && !hasJsonUnsafeChars(name)) {
            if (!first) json += ",";
            first = false;
            json += "{\"n\":\"" + jsonEscape(name) + "\",\"d\":" + (f.isDirectory() ? "1" : "0");
            json += ",\"s\":" + String((unsigned long)(f.isDirectory() ? 0 : f.size()));
            json += ",\"t\":" + String((unsigned long)f.getLastWrite()) + "}";
            count++;
          }
          f.close();
          // A folder with thousands of entries (e.g. /.thumbs) takes seconds:
          // keep async_tcp's task watchdog fed while this handler runs in it.
          if (n % 32 == 31) esp_task_wdt_reset();
          fsYield(n);
          f = d.openNextFile();
        }
      }
      if (d) d.close();
      xSemaphoreGive(spiMutex);
    }
    if (!isDir) {
      request->send(404, "application/json", "{\"error\":\"Folder not found\"}");
      return;
    }
    json += String("],\"more\":") + (more ? "true" : "false") + "}";
    request->send(200, "application/json", json);
  });

  // Download any file (same streaming as /api/download)
  webServer->on("/api/fs/download", HTTP_GET, [](AsyncWebServerRequest *request) {
    String path;
    if (!request->hasParam("path") || !validatePathParam(request->getParam("path")->value(), path, false)) {
      request->send(400, "text/plain", "Invalid path");
      return;
    }
    if (!globalSDState.isMounted) {
      request->send(503, "text/plain", "SD card not mounted");
      return;
    }
    auto fp = std::make_shared<File>();
    bool opened = false;
    size_t fileSize = 0;
    if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
      *fp = SD.open(path, FILE_READ);
      opened = (bool)*fp && !fp->isDirectory();
      if (opened) fileSize = fp->size();
      else if (*fp) fp->close();
      xSemaphoreGive(spiMutex);
    }
    if (!opened) {
      request->send(404, "text/plain", "File not found");
      return;
    }
    // ASCII-only name for the header (the browser keeps the extension)
    String basename = path.substring(path.lastIndexOf('/') + 1);
    for (size_t i = 0; i < basename.length(); i++)
      if ((uint8_t)basename[i] > 0x7E) basename.setCharAt(i, '_');
    AsyncWebServerResponse *response = request->beginChunkedResponse(
      "application/octet-stream",
      [fp](uint8_t *buffer, size_t maxLen, size_t index) -> size_t {
        if (!*fp) return 0;
        size_t bytesRead = 0;
        if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
          bytesRead = fp->read(buffer, maxLen);
          if (bytesRead == 0) fp->close();
          xSemaphoreGive(spiMutex);
        }
        return bytesRead;
      });
    response->addHeader("Content-Disposition", "attachment; filename=\"" + basename + "\"");
    response->addHeader("Content-Length", String(fileSize));
    request->send(response);
  });

  // Delete a file now, or start deleting a folder with everything in it
  // (poll /api/fs/job). "/" can't be deleted.
  webServer->on("/api/fs/delete", HTTP_POST, [](AsyncWebServerRequest *request) {
    String path;
    if (!request->hasParam("path", true) || !validatePathParam(request->getParam("path", true)->value(), path, false)) {
      request->send(400, "application/json", "{\"ok\":false,\"msg\":\"Invalid path\"}");
      return;
    }
    if (!globalSDState.isMounted) {
      request->send(503, "application/json", "{\"ok\":false,\"msg\":\"SD card not mounted\"}");
      return;
    }
    if (fsJob.running) {
      request->send(409, "application/json", "{\"ok\":false,\"msg\":\"A folder is still being processed\"}");
      return;
    }
    const int dir = fsIsDir(path);
    if (dir < 0) {
      request->send(404, "application/json", "{\"ok\":false,\"msg\":\"Not found\"}");
      return;
    }
    if (dir == 1) {
      if (!fsStartJob(path, false)) {
        request->send(409, "application/json", "{\"ok\":false,\"msg\":\"Busy\"}");
        return;
      }
      Serial.printf("[WIFI] Deleting folder %s\n", path.c_str());
      request->send(200, "application/json", "{\"ok\":true,\"job\":true}");
      return;
    }
    bool ok = false;
    if (xSemaphoreTake(spiMutex, portMAX_DELAY)) {
      ok = SD.remove(path);
      xSemaphoreGive(spiMutex);
    }
    if (ok) {
      if (path.lastIndexOf('/') == 0) thumbRemoveFile(path.c_str());   // root photo/video: its thumbnail too
      Serial.printf("[WIFI] Deleted: %s\n", path.c_str());
      request->send(200, "application/json", "{\"ok\":true}");
    } else {
      request->send(200, "application/json", "{\"ok\":false,\"msg\":\"Delete failed\"}");
    }
  });

  // Count what a folder holds before confirming its deletion (poll /api/fs/job)
  webServer->on("/api/fs/count", HTTP_POST, [](AsyncWebServerRequest *request) {
    String path;
    if (!request->hasParam("path", true) || !validatePathParam(request->getParam("path", true)->value(), path, false)) {
      request->send(400, "application/json", "{\"ok\":false,\"msg\":\"Invalid path\"}");
      return;
    }
    if (!globalSDState.isMounted || !fsStartJob(path, true)) {
      request->send(409, "application/json", "{\"ok\":false,\"msg\":\"Busy or no SD card\"}");
      return;
    }
    request->send(200, "application/json", "{\"ok\":true,\"job\":true}");
  });

  webServer->on("/api/fs/job", HTTP_GET, [](AsyncWebServerRequest *request) {
    char buf[160];
    snprintf(buf, sizeof(buf), "{\"running\":%s,\"dry\":%s,\"files\":%d,\"dirs\":%d,\"failed\":%d}",
             fsJob.running ? "true" : "false", fsJob.dry ? "true" : "false",
             fsJob.files.load(), fsJob.dirs.load(), fsJob.failed.load());
    request->send(200, "application/json", buf);
  });

  // Route: firmware update (multipart upload of firmware.bin). The upload handler
  // writes the flash as chunks arrive; this one only reports the result.
  webServer->on("/api/update", HTTP_POST,
    [](AsyncWebServerRequest *request) {
      if (otaPortalOk) {
        otaPortalOk = false;
        request->send(200, "application/json", "{\"ok\":true}");
        otaDoneScreen();
        if (xTaskCreate(otaRebootTask, "otaReboot", 3072, nullptr, 1, nullptr) != pdPASS) ESP.restart();
        return;
      }
      String msg = otaPortalErr.length() ? otaPortalErr : String("No firmware received");
      request->send(400, "application/json", "{\"ok\":false,\"msg\":\"" + jsonEscape(msg) + "\"}");
    },
    otaUploadChunk);

  webServer->begin();
  Serial.println("[WIFI] Web server started on port 80.");
  startOta();

  // Draw QR code + text credentials on TFT
  drawWiFiQRScreen(ip);
}

// Stop WiFi mode: tear down server + AP, reinit camera, return to IDLE.
void stopWiFiMode() {
  if (appState != STATE_WIFI_MODE) return;

  Serial.println("[WIFI] Exiting WiFi mode...");

  stopOta();

  if (webServer) {
    webServer->end();
    delete webServer;
    webServer = nullptr;
  }

  MDNS.end();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_OFF);
  Serial.println("[WIFI] AP stopped.");

  // Back to the main menu (like every other screen's "back"), with WiFi Transfer
  // still selected. The camera stays off, as in all menus; it is re-initialised
  // when the menu exits to the viewfinder.
  menuMainSelection = 1;
  galleryNeedsRedraw = true;
  appState = STATE_MENU_MAIN;
  if (taskDisplayHandle) xTaskNotifyGive(taskDisplayHandle);
  Serial.println("[WIFI] Back to menu.");
}
