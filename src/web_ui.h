#pragma once

const char INDEX_HTML[] PROGMEM = R"HTML(
<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>E-Ink Slideshow</title>
<style>
body{font:16px system-ui;max-width:680px;margin:30px auto;padding:0 18px;background:#f4f1e8;color:#202020}
.card{background:#fff;border:2px solid #222;border-radius:8px;padding:18px;margin:16px 0;box-shadow:4px 4px #222}
button,input{font:inherit;padding:9px}button{cursor:pointer}li{margin:10px 0}.muted{color:#666}
progress{width:100%}code{background:#eee;padding:2px 5px}
</style>
</head>
<body>
<h1>E-Ink Slideshow</h1>
<p id="status">Loading status…</p>
<div class="card">
  <h2>Upload frame</h2>
  <p class="muted">Upload a 128,000-byte <code>.bin</code> made by the converter.</p>
  <input id="file" type="file" accept=".bin">
  <button onclick="upload()">Upload</button>
  <progress id="progress" value="0" max="100"></progress>
  <p id="message"></p>
</div>
<div class="card">
  <h2>Slides</h2>
  <ol id="files"></ol>
</div>
<div class="card">
  <h2>Timing</h2>
  <label>Seconds between completed refreshes:
    <input id="seconds" type="number" min="45" max="86400">
  </label>
  <button onclick="saveInterval()">Save</button>
</div>
<script>
const q=s=>document.querySelector(s);
async function load(){
  const data=await (await fetch('/api/status')).json();
  q('#status').textContent=data.message;
  q('#seconds').value=data.interval;
  const files=await (await fetch('/api/files')).json();
  q('#files').innerHTML=files.length?files.map(
    n=>`<li>${escapeHtml(n)} <button onclick="removeFile('${encodeURIComponent(n)}')">Delete</button></li>`
  ).join(''):'<li>No frames uploaded.</li>';
}
function escapeHtml(s){const e=document.createElement('div');e.textContent=s;return e.innerHTML}
function upload(){
  const file=q('#file').files[0]; if(!file)return alert('Choose a .bin file.');
  const body=new FormData();body.append('frame',file);
  const xhr=new XMLHttpRequest();xhr.open('POST','/upload');
  xhr.upload.onprogress=e=>q('#progress').value=e.lengthComputable?e.loaded/e.total*100:0;
  xhr.onload=()=>{q('#message').textContent=xhr.responseText;load()};
  xhr.onerror=()=>q('#message').textContent='Upload failed.';
  xhr.send(body);
}
async function removeFile(name){
  if(!confirm('Delete this slide?'))return;
  const r=await fetch('/delete?name='+name,{method:'POST'});
  if(!r.ok)alert(await r.text());load();
}
async function saveInterval(){
  const r=await fetch('/interval?seconds='+q('#seconds').value,{method:'POST'});
  if(!r.ok)alert(await r.text());load();
}
load();setInterval(async()=>{
  const data=await (await fetch('/api/status')).json();
  q('#status').textContent=data.message;
},5000);
</script>
</body>
</html>
)HTML";
