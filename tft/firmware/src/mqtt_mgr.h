#pragma once

#include <Arduino.h>
#include <PubSubClient.h>
#include <WiFi.h>

#include <functional>

#include "storage.h"

class MqttManager {
 public:
  void begin(const String &deviceId);
  void loop();
  bool connected();
  void publishState(const Counts &counts, const String &action, const String &wifiSsid,
                    int32_t rssi, long seq, bool retain);
  void setCommandHandler(std::function<void(const String &action, long seq)> cb) {
    handler_ = cb;
  }

 private:
  void reconnect();
  void onMessage(uint8_t *payload, unsigned int len);
  static void trampoline(char *topic, uint8_t *payload, unsigned int len);

  static MqttManager *s_instance;

  WiFiClient net_;
  PubSubClient mqtt_{net_};
  String id_;
  String cmdTopic_;
  String stateTopic_;
  unsigned long lastAttempt_ = 0;
  std::function<void(const String &, long)> handler_;
};
