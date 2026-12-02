#pragma once
#include <Arduino.h>

// 手机控制页面。纯 HTML + CSS，无 JS、无外部依赖，按手机竖屏排版。
// 配色沿用屏幕上的深酒红底 + 金色，夜里不刺眼。

static const char WEB_PAGE_HEAD[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="zh-CN"><head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<meta name="theme-color" content="#150404">
<title>滚动字幕</title>
<style>
  :root{--bg:#150404;--card:#1f0a08;--line:#3a1a15;--gold:#ffd76a;--text:#f3e9dc;--muted:#b9a397}
  *{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
  body{margin:0;padding:22px 16px 40px;background:var(--bg);color:var(--text);
       font:16px/1.6 -apple-system,BlinkMacSystemFont,"PingFang SC","Microsoft YaHei",sans-serif}
  h1{margin:0 0 6px;font-size:18px;font-weight:600;color:var(--gold)}
  .sub{margin:0 0 18px;font-size:13px;color:var(--muted)}
  textarea{display:block;width:100%;min-height:112px;padding:12px;border-radius:10px;
           border:1px solid var(--line);background:var(--card);color:var(--text);
           font-size:17px;line-height:1.55;resize:vertical;outline:none}
  textarea:focus{border-color:var(--gold)}
  button{width:100%;margin-top:14px;padding:14px;border:0;border-radius:10px;
         background:var(--gold);color:#3a1a00;font-size:17px;font-weight:600}
  button:active{opacity:.85}
  .ok{margin:0 0 16px;padding:10px 12px;border-radius:8px;background:#1e3a24;color:#9ff0b0;font-size:14px}
  .err{margin:0 0 16px;padding:10px 12px;border-radius:8px;background:#3a1614;color:#ffb3aa;font-size:14px}
  .meta{margin:14px 0 0;font-size:13px;color:var(--muted)}
</style>
</head><body>
<h1>屏幕滚动文字</h1>
<p class="sub">输入内容后点下面的按钮，屏幕会立刻切换</p>
)HTML";

static const char WEB_PAGE_FORM_OPEN[] PROGMEM = R"HTML(<form method="POST" action="/set">
<textarea name="text" maxlength="128" required autofocus placeholder="在这里输入要滚动显示的文字">)HTML";

static const char WEB_PAGE_FORM_CLOSE[] PROGMEM = R"HTML(</textarea>
<button type="submit">更新屏幕</button>
</form>
<p class="meta">最多 128 个字符，支持简体中文、数字、英文和常用标点</p>
</body></html>)HTML";
