#pragma once

#include <WiFi.h>
#include <WebServer.h>

// 每个项目创建自己的局域网。首次上传前请改为私有密码（8～63 个 ASCII 字符）。
constexpr char AP_NAME[] = "ESP32-Plant-15";
constexpr char AP_PASSWORD[] = "Plant-15-Local";
static_assert(sizeof(AP_PASSWORD) >= 9 && sizeof(AP_PASSWORD) <= 64,
              "SoftAP password: 8 to 63 bytes");

WebServer http(80);

inline void respond(const char *json, int status = 200) {
  http.sendHeader("Cache-Control", "no-store");
  http.send(status, "application/json; charset=utf-8", json);
}

inline void reject(const char *message) {
  String error = String("{\"error\":\"") + message + "\"}";
  respond(error.c_str(), 400);
}

// 只接受十进制数字，避免空字符串或拼写错误被当成 0。
inline bool numberArg(const char *name, int low, int high, int &value) {
  String text = http.arg(name);
  if (!text.length() || text.length() > 8) return false;
  int n = 0;
  for (unsigned i = 0; i < text.length(); ++i) {
    if (text[i] < '0' || text[i] > '9') return false;
    n = n * 10 + text[i] - '0';
  }
  if (n < low || n > high) return false;
  value = n;
  return true;
}

inline void beginPanel(const char *page, void (*state)(), void (*control)()) {
  WiFi.mode(WIFI_AP);
  if (!WiFi.softAP(AP_NAME, AP_PASSWORD)) {
    Serial.println("热点启动失败，请检查密码和供电。");
    return;
  }
  Serial.print("SSID: ");
  Serial.println(AP_NAME);
  Serial.print("http://");
  Serial.println(WiFi.softAPIP());
  const char *keys[] = {"X-Panel"};
  http.collectHeaders(keys, 1);
  http.on("/", HTTP_GET, [page]() {
    http.sendHeader("Cache-Control", "no-store");
    http.sendHeader("X-Frame-Options", "DENY");
    http.send_P(200, "text/html; charset=utf-8", page);
  });
  http.on("/state", HTTP_GET, state);
  http.on("/control", HTTP_POST, [control]() {
    // 不开放跨域访问。普通表单或站外链接不能直接触发动作。
    if (http.header("X-Panel") != "local") return reject("请从设备面板操作");
    control();
  });
  http.onNotFound([]() { respond("{\"error\":\"地址错误\"}", 404); });
  http.begin();
}
