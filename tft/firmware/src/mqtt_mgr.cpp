#include "mqtt_mgr.h"

#include <ctime>

#include "config.h"

MqttManager *MqttManager::s_instance = nullptr;

// ---------- 轻量 JSON 取值（指令格式固定，无需完整解析库） ----------
static String jsonStringValue(const String &src, const char *key) {
  String pattern = String("\"") + key + "\"";
  int k = src.indexOf(pattern);
  if (k < 0) return "";
  int colon = src.indexOf(':', k + pattern.length());
  if (colon < 0) return "";
  int q1 = src.indexOf('"', colon + 1);
  if (q1 < 0) return "";
  int q2 = src.indexOf('"', q1 + 1);
  if (q2 < 0) return "";
  return src.substring(q1 + 1, q2);
}

static long jsonLongValue(const String &src, const char *key) {
  String pattern = String("\"") + key + "\"";
  int k = src.indexOf(pattern);
  if (k < 0) return 0;
  int colon = src.indexOf(':', k + pattern.length());
  if (colon < 0) return 0;

  int i = colon + 1;
  int len = src.length();
  while (i < len && (src[i] == ' ' || src[i] == '\t')) i++;

  bool negative = false;
  if (i < len && src[i] == '-') {
    negative = true;
    i++;
  }

  long value = 0;
  bool found = false;
  while (i < len && isDigit(src[i])) {
    value = value * 10 + (src[i] - '0');
    i++;
    found = true;
  }
  if (!found) return 0;
  return negative ? -value : value;
}

static String escapeJson(const String &in) {
  String out;
  for (size_t i = 0; i < in.length(); i++) {
    char c = in[i];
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

void MqttManager::begin(const String &deviceId) {
  s_instance = this;
  id_ = deviceId;
  cmdTopic_ = "tft/" + id_ + "/cmd";
  stateTopic_ = "tft/" + id_ + "/state";

  mqtt_.setServer(MQTT_HOST, MQTT_PORT);
  mqtt_.setBufferSize(MQTT_BUFFER_SIZE);
  mqtt_.setKeepAlive(MQTT_KEEPALIVE_SEC);
  mqtt_.setCallback(&MqttManager::trampoline);
}

bool MqttManager::connected() { return mqtt_.connected(); }

void MqttManager::reconnect() {
  String willPayload = "{\"id\":\"" + id_ + "\",\"online\":false}";
  if (mqtt_.connect(id_.c_str(), MQTT_USER, MQTT_PASS, stateTopic_.c_str(), 1, true,
                    willPayload.c_str())) {
    mqtt_.subscribe(cmdTopic_.c_str(), 1);
    Serial.printf("[mqtt] 已连接 %s:%d\n", MQTT_HOST, MQTT_PORT);
  } else {
    Serial.printf("[mqtt] 连接失败 state=%d\n", mqtt_.state());
  }
}

void MqttManager::loop() {
  if (WiFi.status() != WL_CONNECTED) {
    return;
  }
  if (!mqtt_.connected()) {
    if (millis() - lastAttempt_ >= MQTT_RETRY_MS) {
      lastAttempt_ = millis();
      reconnect();
    }
    return;
  }
  mqtt_.loop();
}

void MqttManager::trampoline(char *topic, uint8_t *payload, unsigned int len) {
  if (s_instance) {
    s_instance->onMessage(payload, len);
  }
}

void MqttManager::onMessage(uint8_t *payload, unsigned int len) {
  if (len == 0 || len > 256) {
    return;
  }

  String raw((const char *)payload, len);
  raw.trim();

  String action;
  long seq = 0;

  if (raw.startsWith("{")) {
    action = jsonStringValue(raw, "action");
    seq = jsonLongValue(raw, "seq");
  } else {
    action = raw;
  }

  if (action != "off" && action != "cyan" && action != "green" && action != "blue" &&
      action != "status") {
    Serial.printf("[mqtt] 未知指令: %s\n", action.c_str());
    return;
  }

  if (handler_) {
    handler_(action, seq);
  }
}

void MqttManager::publishState(const Counts &counts, const String &action,
                               const String &wifiSsid, int32_t rssi, long seq, bool retain) {
  if (!mqtt_.connected()) {
    return;
  }

  time_t now = time(nullptr);
  uint32_t ts = (now > 1600000000) ? (uint32_t)now : 0;

  char buf[MQTT_BUFFER_SIZE];
  int n = snprintf(buf, sizeof(buf),
                   "{\"id\":\"%s\",\"online\":true,\"action\":\"%s\",\"seq\":%ld,"
                   "\"counts\":{\"cyan\":%lu,\"green\":%lu,\"blue\":%lu,\"off\":%lu},"
                   "\"wifi\":\"%s\",\"rssi\":%d,\"ip\":\"%s\",\"ts\":%lu}",
                   id_.c_str(), action.c_str(), seq, (unsigned long)counts.cyan,
                   (unsigned long)counts.green, (unsigned long)counts.blue,
                   (unsigned long)counts.off, escapeJson(wifiSsid).c_str(), (int)rssi,
                   WiFi.localIP().toString().c_str(), (unsigned long)ts);

  if (n <= 0) {
    return;
  }
  mqtt_.publish(stateTopic_.c_str(), (const uint8_t *)buf, (unsigned int)n, retain);
}
