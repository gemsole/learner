#pragma once
#include <Arduino.h>

static const char INDEX_HTML[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="zh-CN">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<meta name="theme-color" content="#0B0F14">
<title>ESP32 屏幕控制</title>
<style>
:root{
  --bg:#0B0F14; --card:#141A21; --line:#1F2A35; --line2:#22303C;
  --brand:#22D3EE; --brand-dim:rgba(34,211,238,.14);
  --text:#E6EDF3; --muted:#8B98A5; --ok:#34D399; --err:#F87171;
  --r:14px; --r-sm:10px;
}
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
html,body{height:100%}
body{
  margin:0;background:var(--bg);color:var(--text);
  font:14px/1.5 -apple-system,BlinkMacSystemFont,"PingFang SC","Microsoft YaHei",sans-serif;
  padding:calc(12px + env(safe-area-inset-top)) 12px calc(20px + env(safe-area-inset-bottom));
}
.app{max-width:420px;margin:0 auto;display:flex;flex-direction:column;gap:12px}
.bar{display:flex;align-items:center;justify-content:space-between;padding:2px 4px}
.brand{display:flex;align-items:center;gap:8px;font-size:16px;font-weight:600;letter-spacing:.2px}
.dot{width:8px;height:8px;border-radius:50%;background:var(--ok);box-shadow:0 0 0 3px rgba(52,211,153,.15)}
.meta{display:flex;gap:10px;font-size:12px;color:var(--muted)}
.meta b{color:var(--text);font-weight:500;font-family:ui-monospace,Menlo,Consolas,monospace}
.card{background:var(--card);border:1px solid var(--line);border-radius:var(--r);padding:16px}
.warn{display:none;background:rgba(248,113,113,.1);border:1px solid rgba(248,113,113,.35);
  color:#FCA5A5;font-size:12px;border-radius:var(--r-sm);padding:10px 12px;line-height:1.6}
.screen-wrap{display:flex;flex-direction:column;align-items:center;gap:10px}
.screen{position:relative;width:128px;height:160px;border-radius:10px;overflow:hidden;
  border:1px solid var(--line2);background:#000;flex:none}
.mq{position:absolute;left:0;top:50%;white-space:nowrap;font-weight:600;
  transform:translate(0,-50%);will-change:transform}
.cap{font-size:12px;color:var(--muted)}
.lb{display:flex;align-items:center;justify-content:space-between;font-size:12px;color:var(--muted);margin-bottom:8px}
.val{font-family:ui-monospace,Menlo,Consolas,monospace;color:var(--text)}
textarea{width:100%;min-height:64px;resize:none;background:#0E1319;color:var(--text);
  border:1px solid var(--line);border-radius:var(--r-sm);padding:12px;font:inherit;outline:none}
textarea:focus{border-color:var(--brand)}
button{font:inherit;color:inherit;background:none;border:none;cursor:pointer}
.primary{width:100%;height:46px;margin-top:12px;border-radius:var(--r-sm);
  background:var(--brand);color:#04222B;font-weight:600;font-size:15px}
.primary:disabled{opacity:.55}
.primary:active{transform:scale(.99)}
.row{display:flex;align-items:center;justify-content:space-between;margin:14px 0 8px}
.row:first-child{margin-top:0}
input[type=range]{width:100%;height:28px;margin:0;accent-color:var(--brand);background:transparent}
.seg{display:flex;gap:4px;background:#0E1319;border:1px solid var(--line);border-radius:var(--r-sm);padding:4px}
.seg button{padding:6px 14px;border-radius:7px;font-size:12px;color:var(--muted)}
.seg button.on{background:var(--brand);color:#04222B;font-weight:600}
.colors{display:flex;gap:16px}
.sw{display:flex;align-items:center;gap:8px;font-size:12px;color:var(--muted)}
.sw input{width:40px;height:40px;padding:0;border:1px solid var(--line);border-radius:var(--r-sm);
  background:none;cursor:pointer}
.themes{display:flex;flex-wrap:wrap;gap:8px;margin-top:14px}
.themes button{padding:6px 12px;border-radius:999px;border:1px solid var(--line);
  font-size:12px;color:var(--muted);display:flex;align-items:center;gap:6px}
.themes button i{width:10px;height:10px;border-radius:3px;display:inline-block}
.themes button.on{border-color:var(--brand);color:var(--text);background:var(--brand-dim)}
.foot{text-align:center;font-size:12px;color:var(--muted);line-height:1.8;padding-top:4px}
.toast{position:fixed;left:50%;bottom:calc(28px + env(safe-area-inset-bottom));transform:translate(-50%,12px);
  background:#182129;border:1px solid var(--line2);color:var(--text);font-size:13px;
  padding:10px 16px;border-radius:999px;opacity:0;pointer-events:none;transition:.22s;z-index:9}
.toast.show{opacity:1;transform:translate(-50%,0)}
.toast.err{border-color:rgba(248,113,113,.5);color:#FCA5A5}
</style>
</head>
<body>
<div class="app">
  <div class="bar">
    <div class="brand"><span class="dot"></span>ESP32 文字屏</div>
    <div class="meta"><span><b id="ip">192.168.4.1</b></span><span id="cli">连接中</span></div>
  </div>

  <div class="warn" id="warn">字库未上传：屏幕仅显示 FONT NOT FOUND。请按「使用指南」把 data 目录写入设备后重启。</div>

  <div class="card screen-wrap">
    <div class="screen" id="screen"><span class="mq" id="mq">欢迎使用</span></div>
    <div class="cap">128 × 160 实时预览</div>
  </div>

  <div class="card">
    <div class="lb"><span>显示文字</span><span id="cnt">0/120</span></div>
    <textarea id="text" rows="2" maxlength="120" placeholder="输入要轮播的文字，支持中英文…"></textarea>
    <button class="primary" id="send">同步到屏幕</button>
  </div>

  <div class="card">
    <div class="row"><span class="lb" style="margin:0">滚动速度</span><span class="val" id="spdVal">42 px/s</span></div>
    <input type="range" id="spd" min="5" max="120" step="1" value="42">

    <div class="row"><span class="lb" style="margin:0">字号</span>
      <div class="seg" id="seg">
        <button data-size="16">小 16</button>
        <button data-size="24" class="on">大 24</button>
      </div>
    </div>

    <div class="row"><span class="lb" style="margin:0">颜色</span>
      <div class="colors">
        <label class="sw"><input type="color" id="fg" value="#22d3ee"><span>文字</span></label>
        <label class="sw"><input type="color" id="bg" value="#0b0f14"><span>背景</span></label>
      </div>
    </div>

    <div class="themes" id="themes">
      <button data-fg="#22D3EE" data-bg="#0B0F14" class="on"><i style="background:#22D3EE"></i>暗夜青</button>
      <button data-fg="#1F2933" data-bg="#F5F1E8"><i style="background:#F5F1E8"></i>暖白纸</button>
      <button data-fg="#FFD166" data-bg="#0A0A0A"><i style="background:#FFD166"></i>黑金黄</button>
      <button data-fg="#FFFFFF" data-bg="#000000"><i style="background:#FFFFFF"></i>极简黑白</button>
    </div>
  </div>

  <div class="foot">热点 <b>ESP32_Display_Control</b><br>http://192.168.4.1 · http://esp32.local</div>
</div>
<div class="toast" id="toast"></div>

<script>
(function(){
  var $ = function(id){ return document.getElementById(id); };
  var state = { text:'欢迎使用 ESP32 文字轮播屏', speed:42, size:24, fg:'#22d3ee', bg:'#0b0f14' };
  var localUntil = 0;
  var styleTimer = null;
  var cv = document.createElement('canvas');
  var ctx = cv.getContext('2d');
  var textW = 0, off = 0, lastTs = 0, running = false;

  function hex(v){ return (v || '#000000').toLowerCase(); }

  function measure(t, size){
    ctx.font = '600 ' + size + 'px "PingFang SC","Microsoft YaHei",sans-serif';
    return Math.ceil(ctx.measureText(t).width);
  }

  function applyPreview(){
    var mq = $('mq'), sc = $('screen');
    sc.style.background = state.bg;
    mq.style.color = state.fg;
    mq.style.fontSize = state.size + 'px';
    mq.textContent = state.text || ' ';
    textW = measure(state.text || ' ', state.size);
    off = 0; lastTs = 0;
    running = true;
    if (textW <= 128) {
      mq.style.transform = 'translate(' + Math.floor((128 - textW) / 2) + 'px,-50%)';
    } else {
      mq.style.transform = 'translate(128px,-50%)';
    }
  }

  function loop(ts){
    if (running && textW > 128) {
      if (!lastTs) lastTs = ts;
      var dt = Math.min(0.1, (ts - lastTs) / 1000);
      lastTs = ts;
      var travel = textW + 24;
      off += state.speed * dt;
      if (off >= travel) off -= travel;
      $('mq').style.transform = 'translate(' + (128 - Math.round(off)) + 'px,-50%)';
    }
    requestAnimationFrame(loop);
  }

  function syncControls(){
    $('text').value = state.text;
    $('cnt').textContent = Array.from(state.text).length + '/120';
    $('spd').value = state.speed;
    $('spdVal').textContent = state.speed + ' px/s';
    $('fg').value = hex(state.fg);
    $('bg').value = hex(state.bg);
    var segs = document.querySelectorAll('#seg button');
    for (var i = 0; i < segs.length; i++) {
      segs[i].className = (Number(segs[i].dataset.size) === Number(state.size)) ? 'on' : '';
    }
    var th = document.querySelectorAll('#themes button');
    for (var k = 0; k < th.length; k++) {
      var same = hex(th[k].dataset.fg) === hex(state.fg) && hex(th[k].dataset.bg) === hex(state.bg);
      th[k].className = same ? 'on' : '';
    }
    applyPreview();
  }

  function toast(msg, isErr){
    var t = $('toast');
    t.textContent = msg;
    t.className = 'toast show' + (isErr ? ' err' : '');
    clearTimeout(toast.tm);
    toast.tm = setTimeout(function(){ t.className = 'toast'; }, 1800);
  }

  function pushStyle(){
    clearTimeout(styleTimer);
    styleTimer = setTimeout(function(){
      var body = new URLSearchParams();
      body.set('speed', state.speed);
      body.set('size', state.size);
      body.set('fg', state.fg);
      body.set('bg', state.bg);
      fetch('/api/style', { method:'POST', body:body }).then(function(){
        localUntil = Date.now() + 1200;
      }).catch(function(){});
    }, 300);
  }

  async function sendText(){
    var text = $('text').value.trim();
    if (!text) { toast('文字不能为空', true); return; }
    var btn = $('send');
    btn.disabled = true; btn.textContent = '同步中…';
    try {
      var body = new URLSearchParams();
      body.set('text', text);
      var r = await fetch('/api/text', { method:'POST', body:body });
      var j = await r.json();
      if (j.ok) {
        state.text = text;
        localUntil = Date.now() + 1500;
        applyPreview();
        toast('已同步到屏幕');
      } else {
        toast('提交失败', true);
      }
    } catch (e) {
      toast('网络异常，请重试', true);
    }
    btn.disabled = false; btn.textContent = '同步到屏幕';
  }

  async function loadState(){
    try {
      var r = await fetch('/api/state', { cache:'no-store' });
      var s = await r.json();
      $('cli').textContent = s.clients + ' 台在线';
      $('ip').textContent = s.ip || '192.168.4.1';
      $('warn').style.display = s.font ? 'none' : 'block';

      if (Date.now() < localUntil) return;
      var ae = document.activeElement;
      if (ae && (ae.tagName === 'TEXTAREA' || ae.tagName === 'INPUT')) return;

      state.text = s.text;
      state.speed = Number(s.speed) || 42;
      state.size = Number(s.size) || 24;
      state.fg = hex(s.fg);
      state.bg = hex(s.bg);
      syncControls();
    } catch (e) {
      $('cli').textContent = '未连接';
    }
  }

  $('text').addEventListener('input', function(){
    state.text = this.value;
    $('cnt').textContent = Array.from(this.value).length + '/120';
    applyPreview();
  });

  $('send').addEventListener('click', sendText);

  $('spd').addEventListener('input', function(){
    state.speed = Number(this.value);
    $('spdVal').textContent = state.speed + ' px/s';
    applyPreview();
    pushStyle();
  });

  document.querySelectorAll('#seg button').forEach(function(b){
    b.addEventListener('click', function(){
      state.size = Number(b.dataset.size);
      document.querySelectorAll('#seg button').forEach(function(x){ x.className = ''; });
      b.className = 'on';
      applyPreview();
      pushStyle();
    });
  });

  ['fg','bg'].forEach(function(id){
    $(id).addEventListener('input', function(){
      state[id] = this.value;
      document.querySelectorAll('#themes button').forEach(function(x){ x.className = ''; });
      applyPreview();
      pushStyle();
    });
  });

  document.querySelectorAll('#themes button').forEach(function(b){
    b.addEventListener('click', function(){
      state.fg = hex(b.dataset.fg);
      state.bg = hex(b.dataset.bg);
      document.querySelectorAll('#themes button').forEach(function(x){ x.className = ''; });
      b.className = 'on';
      $('fg').value = state.fg;
      $('bg').value = state.bg;
      applyPreview();
      pushStyle();
    });
  });

  applyPreview();
  requestAnimationFrame(loop);
  loadState();
  setInterval(loadState, 3000);
})();
</script>
</body>
</html>
)HTML";
