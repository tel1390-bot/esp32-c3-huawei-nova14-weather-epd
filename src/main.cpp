#include <Arduino.h>
#include <WiFi.h>
#include <Preferences.h>
#include <WebServer.h>
#include <time.h>

#include "board.h"
#include "canvas.h"
#include "config.h"
#include "epd_jd79665.h"
#include "ui.h"
#include "weather.h"
#include "icons.h"

RTC_DATA_ATTR static uint16_t g_refreshCount = 0;

// ── 电量 ────────────────────────────────────────────────────
static uint8_t readBatteryPct() {
  analogSetPinAttenuation(PIN_BAT_ADC, ADC_11db);
  int mv = analogReadMilliVolts(PIN_BAT_ADC);
  float v = (mv / 1000.0f) * BAT_DIVIDER;
  if (v > 4.30f) v = 4.30f;
  static const float tbl[][2] = {
      {4.20f, 100}, {4.05f, 85}, {3.95f, 72}, {3.85f, 60}, {3.75f, 46},
      {3.68f, 32}, {3.60f, 20}, {3.50f, 10}, {3.42f, 4},  {3.30f, 0}};
  if (v >= tbl[0][0]) return 100;
  for (int i = 1; i < 10; i++) {
    if (v >= tbl[i][0]) {
      float a = tbl[i - 1][0], b = tbl[i][0];
      float pa = tbl[i - 1][1], pb = tbl[i][1];
      return (uint8_t)(pb + (v - b) * (pa - pb) / (a - b));
    }
  }
  return 0;
}

// ── 配网（仅在 WiFi 连不上时出现）────────────────────────────
static void runPortal() {
  Preferences prefs;
  prefs.begin("wifi", false);
  String ssid = prefs.getString("ssid", WIFI_SSID);
  String pass = prefs.getString("pass", WIFI_PASSWORD);
  prefs.end();

  char ap[32];
  uint8_t mac[6];
  WiFi.macAddress(mac);
  snprintf(ap, sizeof(ap), "WeatherEPD-%02X%02X", mac[4], mac[5]);

  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP(ap);
  WebServer server(80);
  server.on("/", HTTP_GET, [&]() {
    String html = F("<!doctype html><meta name=viewport content=width=device-width>"
                    "<body style='font-family:sans-serif;padding:24px'>"
                    "<h2>墨水屏天气站 配网</h2><form method=post action=/save>"
                    "WiFi 名称<br><input name=s style='width:100%;padding:8px'><br><br>"
                    "WiFi 密码<br><input name=p type=password style='width:100%;padding:8px'><br><br>"
                    "<button style='padding:10px 24px;font-size:16px'>保存并重启</button>"
                    "</form></body>");
    server.send(200, "text/html; charset=utf-8", html);
  });
  server.on("/save", HTTP_POST, [&]() {
    Preferences p2;
    p2.begin("wifi", false);
    p2.putString("ssid", server.arg("s"));
    p2.putString("pass", server.arg("p"));
    p2.end();
    server.send(200, "text/html; charset=utf-8", "<h2>已保存，正在重启…</h2>");
    delay(1500);
    ESP.restart();
  });
  server.begin();

  uiDrawWifiPortal(ap);
  epdDisplay(canvas.buffer());
  epdSleep();

  for (;;) {
    server.handleClient();
    delay(5);
    if (millis() > 15UL * 60 * 1000) ESP.restart();  // 15 分钟没人配网就重启重试
  }
}

// ── WiFi ────────────────────────────────────────────────────
static bool connectWifi() {
  Preferences prefs;
  prefs.begin("wifi", true);
  String ssid = prefs.getString("ssid", WIFI_SSID);
  String pass = prefs.getString("pass", WIFI_PASSWORD);
  prefs.end();

  WiFi.mode(WIFI_STA);
  WiFi.setSleep(true);
  WiFi.begin(ssid.c_str(), pass.c_str());
  Serial.printf("[WiFi] 连接 %s ", ssid.c_str());

  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED) {
    delay(300);
    Serial.print('.');
    if (millis() - t0 > WIFI_TIMEOUT_MS) {
      Serial.println("\n[WiFi] 超时");
      return false;
    }
  }
  Serial.printf("\n[WiFi] 已连接 IP=%s RSSI=%d\n", WiFi.localIP().toString().c_str(), WiFi.RSSI());
  return true;
}

static bool syncTime(struct tm& out) {
  configTzTime(TZ_STRING, NTP_SERVER_1, NTP_SERVER_2);
  for (int i = 0; i < 30; i++) {
    if (getLocalTime(&out, 1000)) return true;
  }
  Serial.println("[NTP] 对时失败");
  return false;
}

// ── 深睡 ────────────────────────────────────────────────────
static void goSleep() {
  WiFi.disconnect(true, true);
  WiFi.mode(WIFI_OFF);
  Serial.printf("[SYS] 进入深睡 %d 分钟\n", SLEEP_MINUTES);
  Serial.flush();
  esp_sleep_enable_timer_wakeup((uint64_t)SLEEP_MINUTES * 60ULL * 1000000ULL);
  esp_deep_sleep_start();
}

// ─────────────────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  delay(150);
  Serial.println("\n\n=== 墨水屏天气站 (ESP32-C3 + 3.98\" 四色) ===");

#ifdef PANEL_TEST
  canvas.begin();
  uiDrawPanelTest();
  epdDisplay(canvas.buffer());
  epdSleep();
  Serial.println("[TEST] 面板测试完成，已进入深睡");
  esp_deep_sleep_start();
#endif

  pinMode(PIN_BTN, INPUT_PULLUP);
  pinMode(PIN_LED, OUTPUT);
  digitalWrite(PIN_LED, HIGH);  // 灭

  // 上电时按住 BOOT 键 3 秒 = 清空 WiFi 配置，重新配网
  if (digitalRead(PIN_BTN) == LOW) {
    uint32_t t = millis();
    while (digitalRead(PIN_BTN) == LOW && millis() - t < 3000) delay(10);
    if (millis() - t >= 3000) {
      Preferences prefs;
      prefs.begin("wifi", false);
      prefs.clear();
      prefs.end();
      Serial.println("[CFG] 已清除 WiFi 配置");
      runPortal();
    }
  }

  g_refreshCount++;

  UiContext ctx;
  ctx.refreshCount = g_refreshCount;
  ctx.batteryPct = readBatteryPct();

  struct tm now;
  memset(&now, 0, sizeof(now));
  ctx.now = &now;

  if (!connectWifi()) {
#if WIFI_FALLBACK_AP
    ctx.batteryPct = 255;
    runPortal();
    return;
#else
    uiDrawError("网络连接失败", "请检查网络后重试", "", ctx);
    epdDisplay(canvas.buffer());
    epdSleep();
    goSleep();
#endif
  }

  bool hasTime = syncTime(now);
  if (!hasTime) {
    // 没对上时间也先把天气画出来，日期位置显示 1月1日
    time_t t = time(nullptr);
    localtime_r(&t, &now);
    if (now.tm_year < 120) {
      memset(&now, 0, sizeof(now));
      now.tm_year = 125;
      now.tm_mon = 0;
      now.tm_mday = 1;
    }
  }

  WeatherData w;
  if (!weatherFetch(w)) {
    Serial.println("[WX] 获取失败");
    uiDrawError("天气获取失败", "请检查网络后重试", hasTime ? "" : "时间获取失败", ctx);
    epdDisplay(canvas.buffer());
    epdSleep();
    goSleep();
  }

  Serial.printf("[WX] %d°C %s 湿度%d%% 风%d级 AQI=%d 未来%d天 %d小时\n", w.temp,
                wmoText(w.code), w.humidity, windLevel(w.windKmh), w.aqi, w.dailyCount,
                w.hourlyCount);

  uiDrawWeather(w, ctx);
  epdDisplay(canvas.buffer());
  epdSleep();

  goSleep();
}

void loop() {}
