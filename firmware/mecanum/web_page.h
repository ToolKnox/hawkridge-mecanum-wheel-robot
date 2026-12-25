// Mecanum Wheel Robot firmware - the joystick page served at http://192.168.4.1/ (spec section 8).
// Copyright (c) 2026 Hawkridge. MIT licence, see firmware/LICENSE.
// One HTML file with inline JS and CSS, no external resources. Hold the phone sideways.
#pragma once

static const char WEB_PAGE[] = R"HTML(<!doctype html>
<html><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1,user-scalable=no">
<title>Mecanum Robot</title><link rel="icon" href="data:,">
<style>
body{font-family:sans-serif;margin:0;padding:8px;background:#20242a;color:#eee;user-select:none;-webkit-user-select:none}
.row{display:flex;gap:10px;align-items:center;justify-content:space-between;flex-wrap:wrap}
.pad{position:relative;background:#353b44;border-radius:50%;width:190px;height:190px;touch-action:none}
.hpad{position:relative;background:#353b44;border-radius:40px;width:220px;height:80px;touch-action:none}
.knob{position:absolute;width:64px;height:64px;border-radius:50%;background:#8ab4f8;left:50%;top:50%;
margin:-32px 0 0 -32px;pointer-events:none}
#stop{background:#d00;color:#fff;font-weight:bold;font-size:26px;border:0;border-radius:10px;padding:18px 30px}
#st{font-size:14px;margin:6px 0}
label{font-size:15px}
#arm{width:28px;height:28px;vertical-align:middle}
button{font-size:15px;padding:7px 10px;margin:2px}
details{background:#2b3038;border-radius:8px;padding:6px;margin-top:8px}
input[type=number]{width:70px}
#msg{color:#fc6;font-size:14px;min-height:18px}
</style></head><body>
<div class="row">
<label><input type="checkbox" id="arm"> ARM</label>
<button id="stop">STOP</button>
<label>Speed <input type="range" id="speed" min="20" max="100" value="60"> <span id="speedv">60</span> %</label>
</div>
<div id="st">...</div><div id="msg"></div>
<div class="row">
<div><div class="pad" id="stick"><div class="knob" id="sk"></div></div><small>move: forward / sideways</small></div>
<div><div class="hpad" id="turn"><div class="knob" id="tk"></div></div><small>turn</small></div>
</div>
<details><summary>Test and settings (robot idle, armed off)</summary>
<div>Wheel test: <select id="tw"><option>FL</option><option>FR</option><option>RL</option><option>RR</option></select>
% <input type="number" id="tp" value="30"> ms <input type="number" id="tm" value="500">
<button onclick="cmd('wheel '+v('tw')+' '+v('tp')+' '+v('tm'))">Run</button></div>
<div>Drive test: fwd <input type="number" id="df" value="40"> right <input type="number" id="dr" value="0">
turn <input type="number" id="dt" value="0"> ms <input type="number" id="dm" value="1000">
<button onclick="cmd('drive '+v('df')+' '+v('dr')+' '+v('dt')+' '+v('dm'))">Run</button></div>
<div><button onclick="cmd('pattern square')">Pattern square</button></div>
<div id="sets"></div>
<button onclick="cmd('save')">Save settings</button>
</details>
<script>
var names=['speed','accel','decel','trim_fl','trim_fr','trim_rl','trim_rr','inv_fl','inv_fr','inv_rl','inv_rr'];
var tok=null,seq=0,busy=false,timer=null,f=0,r=0,t=0,loaded=false,armedAt=0;
function $(i){return document.getElementById(i);}
function v(i){return $(i).value.trim();}
function msg(s){$('msg').textContent=s;}
function post(u,b){return fetch(u,{method:'POST',headers:{'Content-Type':'text/plain'},body:b||''}).then(function(x){return x.json();});}
function cmd(c){post('/api/cmd',c).then(function(j){msg(c+': '+j.reply);});}
function setv(n,val){post('/api/set',n+'='+val).then(function(j){msg(n+': '+j.reply);});}
function local(why){tok=null;$('arm').checked=false;if(timer){clearInterval(timer);timer=null;}if(why)msg(why);}
function send(){
 if(!tok||busy)return;busy=true;seq=(seq+1)%65536;
 fetch('/api/drive?f='+f+'&r='+r+'&t='+t+'&s='+seq+'&k='+tok).then(function(x){return x.json();}).then(function(j){
  if(j.reply=='ERR disarmed'||j.reply=='ERR token')local('disarmed by the robot');
 }).catch(function(){}).then(function(){busy=false;});
}
function stopAll(){local('');navigator.sendBeacon?navigator.sendBeacon('/api/stop','stop'):post('/api/stop');}
$('stop').onclick=function(){stopAll();msg('STOP sent');};
$('arm').onchange=function(){
 if(this.checked){post('/api/arm').then(function(j){
   if(j.token){tok=j.token;seq=0;armedAt=Date.now();timer=setInterval(send,50);msg('armed');}else local('arm: '+j.reply);});}
 else if(tok){var k=tok;local('disarmed');post('/api/disarm?k='+k);}
};
document.addEventListener('visibilitychange',function(){if(document.hidden)stopAll();});
window.addEventListener('pagehide',stopAll);
function pad(el,knob,both,cb){
 var id=null;
 function upd(e){var b=el.getBoundingClientRect(),cx=b.left+b.width/2,cy=b.top+b.height/2;
  var R=both?b.width/2-32:b.width/2-40,dx=e.clientX-cx,dy=both?e.clientY-cy:0,d=Math.sqrt(dx*dx+dy*dy);
  if(d>R){dx=dx*R/d;dy=dy*R/d;}knob.style.transform='translate('+dx+'px,'+dy+'px)';
  cb(Math.round(dx*100/R),Math.round(-dy*100/R));}
 function end(e){if(e.pointerId!==id)return;id=null;knob.style.transform='';cb(0,0);}
 el.addEventListener('pointerdown',function(e){id=e.pointerId;el.setPointerCapture(id);upd(e);});
 el.addEventListener('pointermove',function(e){if(e.pointerId===id)upd(e);});
 el.addEventListener('pointerup',end);el.addEventListener('pointercancel',end);
}
pad($('stick'),$('sk'),true,function(x,y){r=x;f=y;});
pad($('turn'),$('tk'),false,function(x){t=x;});
$('speed').oninput=function(){$('speedv').textContent=this.value;};
$('speed').onchange=function(){$('s_speed').value=this.value;setv('speed',this.value);};
var h='';for(var i=0;i<names.length;i++){h+='<div>'+names[i]+' <input type="number" id="s_'+names[i]+'"> <button onclick="setv(\''+names[i]+'\',v(\'s_'+names[i]+'\'))">Set</button></div>';}
$('sets').innerHTML=h;
function poll(){fetch('/api/status').then(function(x){return x.json();}).then(function(s){
 $('st').innerHTML='State <b>'+s.state+'</b> &middot; battery '+s.vbat+' V &middot; duty_max '+s.duty_max+' &middot; '+s.cps+' cmd/s &middot; last stop: '+s.reason;
 if(tok&&s.state!='ARMED'&&s.state!='DRIVE'&&Date.now()-armedAt>600)local('robot stopped: '+s.reason);
 if(!loaded){loaded=true;for(var k=0;k<names.length;k++)$('s_'+names[k]).value=s.set[names[k]];$('speed').value=s.set.speed;$('speedv').textContent=s.set.speed;}
}).catch(function(){}).then(function(){setTimeout(poll,250);});}
poll();
</script></body></html>
)HTML";
