#include "wifi_mgr.h"

#include <DNSServer.h>
#include <WebServer.h>
#include <WiFi.h>

#include "config.h"
#include "storage.h"

static WebServer server(80);
static DNSServer dns;
static bool g_portal = false;
static String g_staSsid;
static String g_staPass;
static unsigned long g_lastRetry = 0;

static const char PORTAL_HTML[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="zh-CN"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>设备配网</title>
<style>
:root{color-scheme:dark}
*{box-sizing:border-box}
body{margin:0;min-height:100vh;background:#0A0F14;color:#E7EEF6;
font:15px/1.5 -apple-system,"PingFang SC","Microsoft YaHei",sans-serif;
display:flex;align-items:center;justify-content:center;padding:24px}
.card{width:100%;max-width:380px;background:#141B23;border:1px solid rgba(255,255,255,.08);
border-radius:14px;padding:24px}
h1{margin:0 0 4px;font-size:20px}
.sub{margin:0 0 20px;color:#8FA3B8;font-size:13px}
label{display:block;margin:14px 0 6px;color:#A9B7C6;font-size:13px}
input{width:100%;padding:12px;border-radius:8px;border:1px solid rgba(255,255,255,.14);
background:#0F1620;color:#E7EEF6;font-size:15px}
button{width:100%;margin-top:20px;padding:13px;border:0;border-radius:8px;
background:#22C55E;color:#04210F;font-weight:600;font-size:15px}
button:active{opacity:.85}
.tip{margin-top:14px;color:#6F8296;font-size:12px;line-height:1.6}
.id{margin-top:16px;padding-top:14px;border-top:1px solid rgba(255,255,255,.08);
color:#8FA3B8;font-size:12px;font-family:ui-monospace,Consolas,monospace}
</style></head><body>
<div class="card">
<h1>设备配网</h1>
<p class="sub">选择或输入要连接的 WiFi，保存后设备自动重启</p>
<form method="POST" action="/save">
  <label for="ssid">WiFi 名称</label>
  <input id="ssid" name="ssid" list="nets" placeholder="点击选择或手动输入" autocomplete="off" required>
  <datalist id="nets"></datalist>
  <label for="pass">WiFi 密码</label>
  <input id="pass" name="pass" type="password" placeholder="无密码可留空">
  <button type="submit">保存并连接</button>
</form>
<p class="tip">保存后设备会断开热点并尝试连接新网络。若连接失败，长按 BOOT 键 5 秒可再次进入配网。</p>
<div class="id">设备编号：%DEVICE_ID%</div>
</div>
<script>
fetch('/scan').then(function(r){return r.json();}).then(function(list){
  var dl=document.getElementById('nets');
  list.forEach(function(n){
    var o=document.createElement('option');
    o.value=n.ssid;
    o.label=n.ssid+'  '+n.rssi+'dBm';
    dl.appendChild(o);
  });
}).catch(function(){});
</script>
</body></html>)HTML";

static const char SAVED_HTML[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="zh-CN"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>已保存</title>
<style>
:root{color-scheme:dark}
body{margin:0;min-height:100vh;background:#0A0F14;color:#E7EEF6;
font:15px/1.6 -apple-system,"PingFang SC","Microsoft YaHei",sans-serif;
display:flex;align-items:center;justify-content:center;padding:24px;text-align:center}
h1{font-size:20px;margin:0 0 8px;color:#22C55E}
p{color:#8FA3B8;margin:0}
</style></head><body>
<div><h1>保存成功</h1><p>设备正在重启并连接新的 WiFi，此热点即将关闭。</p></div>
</body></html>)HTML";

static String escapeJson(const String &s) {
  String out;
  for (size_t i = 0; i < s.length(); i++) {
    char c = s[i];
    if (c == '"' || c == '\\') {
      out += '\\';
      out += c;
    } else if ((uint8_t)c < 0x20) {
      out += ' ';
    } else {
      out += c;
    }
  }
  return out;
}

static void handleRoot() {
  String page = FPSTR(PORTAL_HTML);
  page.replace("%DEVICE_ID%", deviceId());
  server.send(200, "text/html; charset=utf-8", page);
}

static void handleScan() {
  int n = WiFi.scanNetworks();
  String json = "[";
  for (int i = 0; i < n; i++) {
    if (i > 0) json += ",";
    json += "{\"ssid\":\"" + escapeJson(WiFi.SSID(i)) + "\",\"rssi\":" + String(WiFi.RSSI(i)) + "}";
  }
  json += "]";
  WiFi.scanDelete();
  server.send(200, "application/json", json);
}

static void handleSave() {
  String ssid = server.arg("ssid");
  String pass = server.arg("pass");
  if (ssid.isEmpty()) {
    server.send(400, "text/plain; charset=utf-8", "WiFi 名称不能为空");
    return;
  }
  saveWifi(ssid, pass);
  server.send(200, "text/html; charset=utf-8", FPSTR(SAVED_HTML));
  delay(1000);
  ESP.restart();
}

static void handleNotFound() {
  server.sendHeader("Location", String("http://") + WiFi.softAPIP().toString() + "/", true);
  server.send(302, "text/plain", "");
}

static void startPortal() {
  WiFi.mode(WIFI_AP);
  WiFi.softAP(wifiMgr::apSsid().c_str());
  delay(200);
  IPAddress ip = WiFi.softAPIP();

  dns.start(53, "*", ip);
  server.on("/", handleRoot);
  server.on("/scan", handleScan);
  server.on("/save", HTTP_POST, handleSave);
  server.onNotFound(handleNotFound);
  server.begin();
  g_portal = true;

  Serial.printf("[wifi] 配网热点: %s  地址: %s\n", wifiMgr::apSsid().c_str(),
                ip.toString().c_str());
}

static void connectSta() {
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(g_staSsid.c_str(), g_staPass.c_str());

  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < STA_CONNECT_TIMEOUT_MS) {
    delay(100);
  }

  if (WiFi.status() == WL_CONNECTED) {
    configTime(8 * 3600, 0, "ntp.aliyun.com", "pool.ntp.org");
    Serial.printf("[wifi] 已连接 %s, IP %s\n", WiFi.SSID().c_str(), WiFi.localIP().toString().c_str());
  } else {
    Serial.println("[wifi] 连接超时，后台自动重试");
  }
  g_lastRetry = millis();
}

namespace wifiMgr {

void begin() {
  loadWifi(g_staSsid, g_staPass);
  if (g_staSsid.isEmpty()) {
    startPortal();
    return;
  }
  connectSta();
}

void loop() {
  if (g_portal) {
    dns.processNextRequest();
    server.handleClient();
    return;
  }
  if (WiFi.status() != WL_CONNECTED && millis() - g_lastRetry >= STA_RETRY_MS) {
    g_lastRetry = millis();
    WiFi.reconnect();
  }
}

bool portalActive() { return g_portal; }

bool staConnected() { return WiFi.status() == WL_CONNECTED; }

String currentSsid() {
  if (g_portal) return apSsid();
  if (WiFi.status() == WL_CONNECTED) return WiFi.SSID();
  return "";
}

String apSsid() { return deviceId() + AP_SUFFIX; }

String localIp() { return WiFi.localIP().toString(); }

}  // namespace wifiMgr
