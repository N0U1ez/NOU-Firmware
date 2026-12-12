// The single page served by the Web UI (kept small: it lives in flash).
#pragma once
#include <pgmspace.h>

static const char kWebPage[] PROGMEM = R"HTML(<!doctype html><html><head><meta charset=utf-8>
<meta name=viewport content="width=device-width,initial-scale=1"><title>NOU Firmware</title>
<style>:root{color-scheme:dark}body{font:15px system-ui,sans-serif;margin:0;background:#0b1220;color:#e6edf7}
header{padding:12px 16px;background:#111a2e;display:flex;gap:12px;align-items:center}
h1{font-size:18px;margin:0;color:#4cc9f0}h3{margin:22px 0 6px}main{padding:16px;max-width:920px;margin:auto}
button,input,select{font:inherit;padding:7px 12px;border-radius:8px;border:1px solid #2a3a5e;background:#17233f;color:inherit}
button{cursor:pointer}button:hover{background:#1f3158}table{width:100%;border-collapse:collapse}
td{padding:7px 6px;border-bottom:1px solid #1d2a47}a{color:#4cc9f0;text-decoration:none;cursor:pointer}
.row{display:flex;gap:8px;flex-wrap:wrap;margin:10px 0;align-items:center}.dim{color:#8ea0c0}
#login{max-width:320px;margin:60px auto;text-align:center}td.r{text-align:right;white-space:nowrap}</style></head><body>
<div id=login><h1>NOU Firmware</h1><p class=dim>Enter the PIN shown on the device</p>
<div class=row style="justify-content:center"><input id=pin inputmode=numeric maxlength=6 size=8 autofocus>
<button onclick=login()>Unlock</button></div><p id=err class=dim></p></div>
<div id=app hidden><header><h1>NOU Firmware</h1><span id=st class=dim></span></header><main>
<div class=row><button onclick="vol='sd';ls('/')">SD card</button><button onclick="vol='fl';ls('/')">Flash</button><span id=path class=dim></span></div>
<div class=row><input type=file id=f multiple><button onclick=up()>Upload here</button><button onclick=mk()>New folder</button><button onclick=ls(path)>Refresh</button></div>
<table id=t></table>
<h3>Device</h3><div class=row><select id=th></select><button onclick=setTheme()>Apply theme</button>
<select id=led><option value=0>LEDs off</option><option value=1>Solid</option><option value=2>Breathe</option><option value=3>Rainbow</option><option value=4>Chase</option></select>
<button onclick=setLed()>Set LEDs</button><button onclick="pw('restart')">Restart</button><button onclick="pw('shutdown')">Shut down</button></div>
</main></div>
<script>
var vol='sd',path='/';
function $(i){return document.getElementById(i)}
function q(p){return '?vol='+vol+'&path='+encodeURIComponent(p)}
async function api(u,o){var r=await fetch(u,o);if(r.status==401){location.reload();throw 0}return r}
async function login(){var r=await fetch('/login?pin='+$('pin').value,{method:'POST'});
 if(r.ok){$('login').hidden=true;$('app').hidden=false;init()}else $('err').textContent=r.status==429?'Too many tries, wait a minute':'Wrong PIN'}
async function init(){var s=await (await api('/api/status')).json();
 $('st').textContent=s.fw+'  |  battery '+s.bat+'%  |  free heap '+s.heap+' KB';
 var t=await (await api('/api/themes')).json();$('th').innerHTML=t.map(function(n,i){return '<option value='+i+'>'+n+'</option>'}).join('');ls('/')}
async function ls(p){path=p;$('path').textContent=(vol=='sd'?'SD card':'Flash')+' '+p;
 var r=await api('/api/list'+q(p));if(!r.ok){$('t').innerHTML='<tr><td class=dim>Not available</td></tr>';return}
 var a=await r.json(),h='';if(p!='/')h+='<tr><td><a onclick="ls(up_(path))">..</a></td><td></td><td></td></tr>';
 a.forEach(function(e){var fp=(p=='/'?'':p)+'/'+e.n;
  h+='<tr><td>'+(e.d?'<a onclick="ls(\''+fp+'\')">'+e.n+'/</a>':'<a href="/api/get'+q(fp)+'">'+e.n+'</a>')+'</td><td class=dim>'+(e.d?'':fmt(e.s))+
  '</td><td class=r><a onclick="mv(\''+fp+'\')">rename</a> &nbsp; <a onclick="rm(\''+fp+'\')">delete</a></td></tr>'});$('t').innerHTML=h}
function up_(p){var i=p.lastIndexOf('/');return i<=0?'/':p.substring(0,i)}
function fmt(n){return n<1024?n+' B':n<1048576?(n/1024).toFixed(1)+' KB':(n/1048576).toFixed(1)+' MB'}
async function up(){var fs=$('f').files;for(var i=0;i<fs.length;i++){var d=new FormData();d.append('f',fs[i],fs[i].name);
 await api('/api/upload'+q(path),{method:'POST',body:d})}$('f').value='';ls(path)}
async function mk(){var n=prompt('Folder name');if(n){await api('/api/mkdir'+q((path=='/'?'':path)+'/'+n),{method:'POST'});ls(path)}}
async function rm(p){if(confirm('Delete '+p+'?')){await api('/api/rm'+q(p),{method:'POST'});ls(path)}}
async function mv(p){var n=prompt('New name',p.substring(p.lastIndexOf('/')+1));if(n){await api('/api/mv'+q(p)+'&to='+encodeURIComponent(up_(p)=='/'?'/'+n:up_(p)+'/'+n),{method:'POST'});ls(path)}}
async function setTheme(){await api('/api/theme?i='+$('th').value,{method:'POST'})}
async function setLed(){await api('/api/led?mode='+$('led').value,{method:'POST'})}
async function pw(a){if(confirm(a+' the device?'))await api('/api/power?action='+a,{method:'POST'})}
$('pin').addEventListener('keydown',function(e){if(e.key=='Enter')login()});
fetch('/api/status').then(function(r){if(r.ok){$('login').hidden=true;$('app').hidden=false;init()}});
</script></body></html>)HTML";
