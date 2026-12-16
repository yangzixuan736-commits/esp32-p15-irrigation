#pragma once

static const char PAGE[] PROGMEM = R"PAGE(<!doctype html>
<html lang="zh-CN"><head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<title>青芽 · 盆栽浇水站</title>
<style>
*{box-sizing:border-box}
body{margin:0;color:#ecf3f3;background:#0f171d;font:16px/1.5 -apple-system,BlinkMacSystemFont,"PingFang SC","Microsoft YaHei",sans-serif}
main{max-width:600px;margin:0 auto;padding:18px 14px 32px}
header,.row,.spread{display:flex;align-items:center;justify-content:space-between}
header{padding:5px 3px 15px}section{background:#19252e;border:1px solid #2d3b42;border-radius:20px;margin:0 0 13px;padding:16px}
h1,h2,p{margin:0}h1{font-size:24px;font-weight:650}h2{font-size:16px;font-weight:600}
p,small,footer,#link{font-size:14px;color:#abbdc7}p{margin-top:8px}
#link{padding:5px 10px;background:#24343d;border-radius:22px}
#link.good,.accent{color:#a1e4a8}#link.bad,#notice.bad{color:#ffab9b}
#notice{font-size:14px;color:#a1e4a8;min-height:22px;padding:0 4px 10px}
.row{margin:10px -4px 0}.row>*{flex:1;min-width:0;margin:0 4px}
button,input,select{font:inherit}button,select{background:#2a3d47;color:#f1f7f8;border:1px solid #3b505a;border-radius:13px;min-height:48px;padding:10px 8px}
button{cursor:pointer;touch-action:manipulation}button:active{transform:scale(.97)}
button.on,button.primary{color:#0d1c22;background:#a1e4a8;border-color:#a1e4a8;font-weight:bold}
button.danger{border-color:#c16458;background:#512e30;color:#ffc4b9}button:disabled{opacity:.42;cursor:default}
input[type=range]{width:100%;height:38px;margin:8px 0 0;accent-color:#a1e4a8;cursor:pointer}
output,.value{font-variant-numeric:tabular-nums;color:#a1e4a8;font-weight:600}
.big{font-size:40px;line-height:1.2;letter-spacing:-1px;font-weight:600;font-variant-numeric:tabular-nums}
footer{padding:2px 4px}div,button{-webkit-tap-highlight-color:transparent}
@media(max-width:350px){main{padding:12px 8px}section{padding:12px}button{font-size:14px}h1{font-size:22px}.big{font-size:32px}}
#track{height:10px;margin:16px 0;background:#33454b;border-radius:8px;overflow:hidden}
#fill{height:100%;width:0;background:#a1e4a8;transition:width .25s}
#hint{color:#f4cb91}
#stop{width:100%;font-weight:bold;font-size:18px}
details{padding:13px 15px;background:#19252e;border-radius:16px;margin-bottom:14px}
summary{cursor:pointer}
.stat{padding-top:10px}.value{margin-left:12px}
</style></head>
<body><main>
<header><div><small>15 / 青芽</small><h1>盆栽浇水站</h1></div><span id="link">正在连接</span></header>
<div id="notice" role="status" aria-live="polite"></div>
<section>
  <div class="spread"><h2>盆土相对湿度</h2><small id="sensor">读取中</small></div>
  <div class="spread"><span class="big" id="wetness">—</span><span id="tank"></span></div>
  <div id="track"><div id="fill"></div></div>
  <div class="spread"><span id="mode">自动关闭</span><b class="accent" id="pump">—</b></div>
  <p id="hint" role="status">连接后检查传感器和水位。</p>
</section>
<section>
  <button id="stop" class="danger" onclick="act(1)">停泵并关闭自动</button>
  <div class="row"><button id="auto" class="primary" disabled onclick="act(2)">启用自动</button><button id="test" disabled onclick="act(3)">单次试浇</button></div>
  <div class="spread stat"><small>24 小时已用</small><span id="used"></span></div>
  <div class="spread stat"><small>下次可浇</small><span id="cool"></span></div>
  <p>≤ 30% 持续 15 秒才自动浇，≥ 55% 提前停。每次约 1.5 秒以内，至少间隔 30 分钟。</p>
</section>
<details id="cal">
  <summary>两点标定 · <span id="raw"></span></summary>
  <p>先停泵。插入干土等数值稳定后记干点，会清除旧湿点。再插入浇透并沥干的同类土，记湿点。只将探针部分插入土中。</p>
  <div class="row"><button id="dry" disabled onclick="act(4)">记干点</button><button id="wet" disabled onclick="act(5)">记湿点</button></div>
  <p id="points"></p>
</details>
<footer>失联后自动浇水仍会运行。看护试验期间请保留浮球开关和实体断电开关。</footer>
</main>
<script>
'use strict';
var $=function(id){return document.getElementById(id)};
function txt(id,value){$(id).textContent=value}
function message(value,bad){
  txt('notice',value||'');
  $('notice').className=bad?'bad':'';
}
function request(data,done,timeout){
  var x=new XMLHttpRequest(), ended=false;
  function end(err,r){
    if(ended)return;
    ended=true;
    txt('link',err?'连接中断':'已连接');
    $('link').className=err?'bad':'good';
    if(err)message('请检查 Wi-Fi，连回 ESP32-Plant-15 后刷新。',true);
    else if(r.error)message(r.error,true);
    else message('');
    done(err||r.error,r);
  }
  x.open(data?'POST':'GET',data?'/control':'/state',true);
  x.timeout=timeout||2100;
  if(data){
    x.setRequestHeader('Content-Type','application/x-www-form-urlencoded');
    x.setRequestHeader('X-Panel','local');
  }
  x.onload=function(){
    var r;
    try{r=JSON.parse(x.responseText)}catch(e){end(true,{});return}
    end(x.status!==200&&!r.error,r);
  };
  x.onerror=x.ontimeout=x.onabort=function(){end(true,{})};
  x.send(data||null);
}
function active(id,on){$(id).className=on?'on':''}
var changeId=0,pending=0,reading=false;
function send(data){
  var n=++changeId;
  pending++;
  request(data,function(err,s){
    pending--;
    if(!err&&n===changeId)render(s);
  });
}
function refresh(){
  if(pending||reading||document.hidden)return;
  var n=changeId;
  reading=true;
  request(null,function(err,s){
    reading=false;
    if(!err&&n===changeId)render(s);
  });
}
function start(ms){
  refresh();
  setInterval(refresh,ms);
  document.addEventListener('visibilitychange',refresh);
}
var notes=['准备就绪','已停泵，自动已关闭','干点已保存，请记录湿点','标定完成，请核对湿度','两点需相差至少 350，请重新标定','未满足启动或标定条件','本次浇水结束','保护停机，检查后重新启用','自动监测中','请先停泵并关闭自动'];
function duration(t){
  if(t>=3600)return Math.floor(t/3600)+' 小时 '+Math.floor(t%3600/60)+' 分钟';
  if(t>=60)return Math.floor(t/60)+' 分 '+t%60+' 秒';
  return t+' 秒';
}
function render(s){
  var valid=s.moisture>=0,able=s.storage&&!s.stop&&s.tank&&valid;
  txt('sensor',!s.steady?'信号异常或等待稳定':!s.wet?'尚未标定':!valid?'超出标定范围':'已标定');
  txt('wetness',valid?s.moisture+'%':'—');
  $('fill').style.width=(valid?s.moisture:0)+'%';
  txt('tank',s.tank?'水位正常':'缺水 / 浮球断开');
  txt('mode',s.automatic?'自动已启用':'自动已关闭');
  txt('pump',s.running?'泵已接通':'泵已关闭');
  txt('hint',!s.storage?'存储或任务异常，禁止启动':s.stop?'实体停止键按下':s.running?'浇水中':notes[s.note]);
  txt('used',s.used+' / 4 次');
  var t=Math.max(s.cooldown,s.refill);
  var availability='可单次试浇';
  if(s.running) availability='浇水中';
  else if(!able) availability='条件未满足';
  else if(t) availability=duration(t)+' 后';
  else if(s.automatic) availability='自动监测中';
  else if(s.moisture>=55) availability='土壤湿润';
  txt('cool',availability);
  txt('raw','ADC '+s.raw);
  txt('points','干点 '+(s.dry||'—')+'　湿点 '+(s.wet||'—'));
  $('auto').disabled=!able||s.automatic||s.running;
  $('test').disabled=$('auto').disabled||t>0||s.moisture>=55;
  $('dry').disabled=!s.steady||s.automatic||s.running||!s.storage||s.stop;
  $('wet').disabled=$('dry').disabled||!s.dry;
}
function act(a){
  if(a===4&&!confirm('记录当前干点并清除旧湿点？'))return;
  if(a===3&&!confirm('确认泵已浸水且出水管已固定？本次也会扣除一次配额。'))return;
  changeId++;
  pending++;
  request('op='+a,function(e,s){
    pending--;
    if(!e)setTimeout(refresh,160);
  });
}
start(800);
</script></body></html>)PAGE";
