#pragma once
#include <pgmspace.h>

static const char PORTAL_HTML[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<title>Vault Portal</title>
<style>
:root{--bg:#000000;--card:#0E1013;--well:#07080A;--line:#181B20;--txt:#FFFFFF;--dim:#A1A1AA;--mut:#71717A;--accent:#10B981;--green:#047857;--red:#DC2626}
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
body{margin:0;background:var(--bg);color:var(--txt);font-family:-apple-system,Segoe UI,Roboto,sans-serif;font-size:14px;line-height:1.4}
.wrap{max-width:380px;margin:0 auto;padding:16px 16px 86px;min-height:100vh}
h1{font-size:19px;font-weight:700;letter-spacing:-.2px;margin:0}
.mut{color:var(--dim);font-size:12px}
input,textarea{width:100%;background:var(--well);color:var(--txt);border:1px solid var(--line);border-radius:16px;padding:11px 14px;font-size:14px;font-family:inherit;outline:none}
input:focus,textarea:focus{border-color:var(--accent)}
button{min-height:42px;border:0;border-radius:9999px;padding:10px 18px;font-size:13px;font-weight:600;cursor:pointer;background:var(--green);color:#FFFFFF}
button.txt{min-height:0;background:none;padding:4px 6px;color:var(--dim);font-weight:500}
button.txt:hover{color:var(--txt)}
button.ghost{background:var(--card);color:var(--txt);border:1px solid var(--line)}
button.danger{background:var(--red);color:#FFFFFF}
button:focus-visible{outline:2px solid var(--accent);outline-offset:2px}
.card{background:var(--card);border:1px solid var(--line);border-radius:22px;padding:16px;margin-bottom:12px}
.row{display:flex;gap:8px;align-items:center}
.head{display:flex;justify-content:space-between;align-items:baseline;padding-bottom:12px;margin-bottom:12px;border-bottom:1px solid var(--line)}
.bar{margin-bottom:14px}
.bar input{background:var(--card);border-radius:9999px;padding:10px 16px}
.entry .t{font-size:15px;font-weight:600}
.entry .u{color:var(--dim);font-size:12px;margin-top:2px;word-break:break-word}
.pw{font-family:ui-monospace,Consolas,monospace;background:var(--well);border-radius:14px;padding:9px 13px;margin-top:10px;display:flex;justify-content:space-between;align-items:center;gap:8px}
.pw span{min-width:0;overflow:hidden;text-overflow:ellipsis;white-space:nowrap;color:#E4E4E7}
.acts{display:flex;align-items:center;margin-top:10px;padding-top:8px;border-top:1px solid var(--line)}
.acts button{flex:1;background:none;border:0;min-height:28px;padding:4px;font-size:12px;font-weight:500;color:var(--dim)}
.acts button.del{color:#F87171}
.acts .sep{width:1px;height:14px;background:var(--line)}
.dock{position:fixed;left:0;right:0;bottom:0;background:rgba(0,0,0,.94);border-top:1px solid var(--line);padding:10px 16px;z-index:8}
.dock-in{max-width:348px;margin:0 auto;display:flex;gap:8px;align-items:center}
.dock-in button.ghost{min-height:40px;padding:8px 14px;flex:1}
.dock-in button.add{min-height:40px;padding:8px 18px;flex:1.2}
.overlay{position:fixed;inset:0;background:rgba(0,0,0,.92);display:flex;align-items:center;justify-content:center;padding:18px;z-index:9}
.modal{background:var(--card);border:1px solid #1E2228;border-radius:26px;padding:22px;width:100%;max-width:348px}
label{display:block;font-size:11px;color:var(--mut);margin:10px 2px 4px;font-weight:600;text-transform:uppercase;letter-spacing:.5px}
.gate input{letter-spacing:6px;text-align:center;font-size:22px;margin-top:14px;border-radius:9999px}
.hidden{display:none}
.toast{position:fixed;bottom:74px;left:50%;transform:translateX(-50%);background:var(--card);border:1px solid #1E2228;border-radius:9999px;padding:8px 16px;font-size:12px;color:var(--txt);z-index:20}
</style>
</head>
<body>

<div id="gate" class="overlay">
 <div class="modal">
  <h1>Verify Access</h1>
  <p class="mut" style="margin:6px 0 0">Enter the 6-digit code shown on screen.</p>
  <input id="gcode" class="gate" inputmode="numeric" maxlength="6" placeholder="------">
  <button style="width:100%;margin-top:14px" onclick="unlock()">Unlock</button>
  <div id="gerr" class="mut" style="color:#FCA5A5;margin-top:10px"></div>
 </div>
</div>

<div id="app" class="wrap hidden">
 <div class="head">
  <h1>Passwords</h1>
  <span id="cnt" class="mut">0 entries</span>
 </div>
 <div class="bar">
  <input id="q" placeholder="Search entries..." oninput="render()">
 </div>
 <div id="list"></div>
 <div class="dock">
  <div class="dock-in">
   <button class="ghost" onclick="openImport()">Import</button>
   <button class="ghost" onclick="doExport()">Export</button>
   <button class="add" onclick="openAdd()">+ Add</button>
  </div>
 </div>
</div>

<div id="modal" class="overlay hidden">
 <div class="modal">
  <h1 id="mtitle">Add Entry</h1>
  <input type="hidden" id="mid">
  <label for="mt">Title</label><input id="mt" placeholder="GitHub">
  <label for="mu">Username</label><input id="mu" placeholder="you@example.com">
  <label for="mp">Password</label>
  <div class="row"><input id="mp"><button class="txt" type="button" onclick="genInto()">Gen</button></div>
  <label for="murl">URL</label><input id="murl" placeholder="github.com">
  <div class="row" style="margin-top:14px"><button class="ghost" style="flex:1" onclick="closeModal()">Cancel</button><button style="flex:1" onclick="save()">Save</button></div>
 </div>
</div>

<div id="imp" class="overlay hidden">
 <div class="modal">
  <h1>Import CSV</h1>
  <p class="mut">One per line: title, username, password, url. Chrome headers auto-detect.</p>
  <textarea id="ibulk" style="min-height:130px;white-space:pre;font-family:ui-monospace,monospace;font-size:12px" placeholder="GitHub,me@x.com,secret,github.com"></textarea>
  <div class="row" style="margin-top:14px"><button class="ghost" style="flex:1" onclick="closeImport()">Cancel</button><button style="flex:1" onclick="doImport()">Import</button></div>
 </div>
</div>

<div id="confirm" class="overlay hidden">
 <div class="modal">
  <h1>Delete Entry?</h1>
  <p class="mut" id="cfMsg"></p>
  <div class="row" style="margin-top:14px"><button class="ghost" style="flex:1" onclick="cfNo()">Cancel</button><button class="danger" style="flex:1" onclick="cfYes()">Delete</button></div>
 </div>
</div>

<div id="toast" class="toast hidden"></div>

<script>
var CODE="",DATA=[];
function $(i){return document.getElementById(i)}
function toast(m){var t=$("toast");t.textContent=m;t.classList.remove("hidden");setTimeout(function(){t.classList.add("hidden")},1800)}
function api(p){return fetch(p+(p.indexOf("?")<0?"?":"&")+"code="+encodeURIComponent(CODE))}
function post(p,o){o.code=CODE;return fetch(p,{method:"POST",body:new URLSearchParams(o)})}
function esc(s){return(s||"").replace(/[&<>"]/g,function(c){return{"&":"&amp;","<":"&lt;",">":"&gt;","\"":"&quot;"}[c]})}

function unlock(){CODE=$("gcode").value.trim();load(true)}
function load(first){
 api("/list").then(function(r){if(!r.ok)throw 0;return r.json()}).then(function(d){
  DATA=d;$("gate").classList.add("hidden");$("app").classList.remove("hidden");render();
 }).catch(function(){if(first)$("gerr").textContent="Wrong code or not connected."});
}

function render(){
 var q=$("q").value.toLowerCase(),L=$("list");L.innerHTML="";var n=0;
 $("cnt").textContent=DATA.length+(DATA.length===1?" entry":" entries");
 DATA.filter(function(e){return !q||(e.title+e.user+e.url).toLowerCase().indexOf(q)>=0}).forEach(function(e){
  n++;var c=document.createElement("div");c.className="card entry";
  c.innerHTML='<div class="t">'+esc(e.title)+'</div>'+
   (e.user?'<div class="u">'+esc(e.user)+'</div>':'')+
   (e.url?'<div class="u">'+esc(e.url)+'</div>':'')+
   '<div class="pw"><span data-pw="0">&bull;&bull;&bull;&bull;&bull;&bull;&bull;&bull;</span>'+
   '<span class="row" style="flex:0 0 auto;gap:4px"><button class="txt" onclick="rev(this)">Show</button>'+
   '<button class="txt" onclick="cp(this)">Copy</button></span></div>'+
   '<div class="acts"><button onclick="openEdit('+e.id+')">Edit</button><span class="sep"></span>'+
   '<button class="del" onclick="del('+e.id+')">Delete</button></div>';
  c._pw=e.pass;L.appendChild(c);
 });
 if(!n)L.innerHTML='<p class="mut" style="text-align:center">No entries found.</p>';
}

function rev(b){
 var c=b.closest(".entry"),s=c.querySelector("[data-pw]");
 if(s.getAttribute("data-pw")==="0"){s.textContent=c._pw;s.setAttribute("data-pw","1");b.textContent="Hide"}
 else{s.innerHTML="&bull;&bull;&bull;&bull;&bull;&bull;&bull;&bull;";s.setAttribute("data-pw","0");b.textContent="Show"}
}

function fallbackCopy(t){
 var ta=document.createElement("textarea");ta.value=t;
 ta.style.position="fixed";ta.style.top="0";ta.style.left="0";ta.style.opacity="0";
 document.body.appendChild(ta);ta.focus();ta.select();ta.setSelectionRange(0,t.length);
 var ok=false;try{ok=document.execCommand("copy")}catch(e){}
 document.body.removeChild(ta);
 toast(ok?"Password copied":"Copy blocked, long-press to copy");
}

function copyText(t){
 // Plain HTTP captive portal falls back to hidden textarea + execCommand.
 if(window.isSecureContext&&navigator.clipboard&&navigator.clipboard.writeText){
  navigator.clipboard.writeText(t).then(function(){toast("Password copied")},function(){fallbackCopy(t)});
 }else{fallbackCopy(t)}
}
function cp(b){copyText(b.closest(".entry")._pw)}

function openAdd(){$("mtitle").textContent="Add Entry";$("mid").value="";$("mt").value="";$("mu").value="";$("mp").value="";$("murl").value="";$("modal").classList.remove("hidden")}
function openEdit(id){var e=DATA.find(function(x){return x.id===id});if(!e)return;
 $("mtitle").textContent="Edit Entry";$("mid").value=e.id;$("mt").value=e.title;$("mu").value=e.user;$("mp").value=e.pass;$("murl").value=e.url;$("modal").classList.remove("hidden")}
function closeModal(){$("modal").classList.add("hidden")}

function save(){
 var id=$("mid").value,t=$("mt").value.trim(),u=$("mu").value.trim(),pw=$("mp").value,url=$("murl").value.trim();
 if(!t){toast("Title required");$("mt").focus();return}
 if(!u){toast("Username required");$("mu").focus();return}
 if(!pw){toast("Password required");$("mp").focus();return}
 var o={title:t,user:u,pass:pw,url:url};
 var p=id?post("/edit",Object.assign({id:id},o)):post("/save",o);
 p.then(function(r){if(!r.ok)throw 0;closeModal();toast("Saved");setTimeout(load,350)}).catch(function(){toast("Save failed")});
}

var cfCb=null;
function confirmBox(msg,cb){$("cfMsg").textContent=msg;cfCb=cb;$("confirm").classList.remove("hidden")}
function cfNo(){$("confirm").classList.add("hidden");cfCb=null}
function cfYes(){$("confirm").classList.add("hidden");var c=cfCb;cfCb=null;if(c)c()}
function del(id){confirmBox("Delete this entry permanently?",function(){
 post("/delete",{id:id}).then(function(r){if(!r.ok)throw 0;toast("Deleted");setTimeout(load,350)}).catch(function(){toast("Delete failed")})})}

function genInto(){
 var L=16,ch="ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnpqrstuvwxyz23456789!@#$%&*?",a=new Uint32Array(L),s="";
 crypto.getRandomValues(a);for(var i=0;i<L;i++)s+=ch[a[i]%ch.length];
 $("mp").value=s;$("mp").type="text";
}

function openImport(){$("ibulk").value="";$("imp").classList.remove("hidden")}
function closeImport(){$("imp").classList.add("hidden")}
function doImport(){post("/save",{bulk:$("ibulk").value}).then(function(r){if(!r.ok)throw 0;closeImport();toast("Imported");setTimeout(load,500)}).catch(function(){toast("Import failed")})}
function doExport(){window.location="/export?code="+encodeURIComponent(CODE)}
$("gcode").addEventListener("keydown",function(e){if(e.key==="Enter")unlock()});
</script>
</body>
</html>)HTML";
