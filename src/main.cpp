#include <Arduino.h>
#include <WiFi.h>
#include <Preferences.h>
#include <WebServer.h>
#include <time.h>

#include "board.h"
#include "canvas.h"
#include "config.h"
#include "epd_jd79665.h"
#include "settings.h"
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

// ── 配网 + 设置（仅在 WiFi 连不上或长按 BOOT 时出现）────────────
static String htmlEscape(const String& s) {
  String o;
  o.reserve(s.length() + 8);
  for (size_t i = 0; i < s.length(); i++) {
    char c = s[i];
    if (c == '"') o += "&quot;";
    else if (c == '<') o += "&lt;";
    else if (c == '>') o += "&gt;";
    else if (c == '&') o += "&amp;";
    else o += c;
  }
  return o;
}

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
    String city = htmlEscape(g_cfg.city);
    String sub = htmlEscape(g_cfg.subtitle);
    char latBuf[16], lonBuf[16];
    snprintf(latBuf, sizeof(latBuf), "%.4f", g_cfg.lat);
    snprintf(lonBuf, sizeof(lonBuf), "%.4f", g_cfg.lon);

    String html = F("<!doctype html><html><head><meta charset=utf-8>"
                    "<meta name=viewport content='width=device-width,initial-scale=1'>"
                    "<title>墨水屏天气站</title></head>"
                    "<body style='font-family:system-ui,sans-serif;padding:20px;max-width:520px;margin:auto'>"
                    "<h2 style='margin-bottom:4px'>墨水屏天气站</h2>"
                    "<p style='color:#666;margin-top:0'>热点已连上，填完保存会自动重启</p>"
                    "<form method=post action=/save>");

    html += F("<h3>WiFi</h3>"
              "<label>名称</label><br><input name=s value='");
    html += htmlEscape(ssid);
    html += F("' style='width:100%;padding:10px;font-size:16px;margin:4px 0 12px'>"
              "<label>密码（公开网络可留空）</label><br>"
              "<input name=p type=password value='");
    html += htmlEscape(pass);
    html += F("' style='width:100%;padding:10px;font-size:16px;margin:4px 0 16px'>");

    html += F("<h3>显示</h3>"
              "<label>城市名（字库内已有的汉字，如 镇江 / 丹阳）</label><br>"
              "<input name=city value='");
    html += city;
    html += F("' style='width:100%;padding:10px;font-size:16px;margin:4px 0 12px'>"
              "<label>副标题（可留空）</label><br><input name=sub value='");
    html += sub;
    html += F("' style='width:100%;padding:10px;font-size:16px;margin:4px 0 16px'>");

    html += F("<h3>位置（Open-Meteo 用这个坐标）</h3>"
              "<div style='display:flex;gap:12px'>"
              "<div style='flex:1'><label>纬度</label><br><input name=lat type=number step=0.0001 value='");
    html += latBuf;
    html += F("' style='width:100%;padding:10px;font-size:16px'></div>"
              "<div style='flex:1'><label>经度</label><br><input name=lon type=number step=0.0001 value='");
    html += lonBuf;
    html += F("' style='width:100%;padding:10px;font-size:16px'></div></div>"
              "<p style='color:#666;font-size:14px'>不确定就填到小数点后 2 位，例如镇江 32.19 / 119.43</p>");

    html += F("<h3>刷新周期</h3>"
              "<label>多少分钟刷一次（5–1440）</label><br>"
              "<input name=sleep type=number min=5 max=1440 value='");
    html += String(g_cfg.sleepMin);
    html += F("' style='width:100%;padding:10px;font-size:16px;margin:4px 0 20px'>");

    html += F("<button style='width:100%;padding:14px;font-size:17px;background:#111;color:#fff;border:0;border-radius:6px'>"
              "保存并重启</button></form>"
              "<p style='margin-top:24px'><a href='/reset' style='color:#b00'>清空配网与设置</a></p>"
              "</body></html>");
    server.send(200, "text/html; charset=utf-8", html);
  });

  server.on("/save", HTTP_POST, [&]() {
    String s = server.arg("s");
    String p = server.arg("p");
    String city = server.arg("city");
    String sub = server.arg("sub");
    city.trim();
    sub.trim();
    float lat = server.arg("lat").toFloat();
    float lon = server.arg("lon").toFloat();
    int sleepMin = server.arg("sleep").toInt();
    if (sleepMin <= 0) sleepMin = DEFAULT_SLEEP_MINUTES;

    if (!cfgSave(city, sub, lat, lon, sleepMin)) {
      server.send(200, "text/html; charset=utf-8",
                  "<meta charset=utf-8><body style='font-family:sans-serif;padding:24px'>"
                  "<h3>保存失败</h3><p>城市名不能为空，纬度要在 -90~90，经度要在 -180~180。</p>"
                  "<p><a href='/'>返回修改</a></p></body>");
      return;
    }

    Preferences w;
    w.begin("wifi", false);
    w.putString("ssid", s);
    w.putString("pass", p);
    w.end();

    // 字库覆盖检查：城市名/副标题里有没有没做字模的字
    uint32_t miss = cfgMissingGlyph(city);
    if (!miss) miss = cfgMissingGlyph(sub);
    String tail;
    if (miss) {
      tail = F("<div style='background:#fff3cd;padding:12px;border-radius:6px'>"
               "<b>注意：字库里缺字</b><br>"
               "这个字在 28px 字库里没有字模，屏上会显示成空白。"
               "请把该字加进 <code>tools/gen_fonts.py</code> 的 CJK_CHARSET，"
               "跑一次 <code>python tools/gen_fonts.py</code> 后重新烧录。</div>");
      Serial.printf("[CFG] 字库缺字 U+%04X\n", (unsigned)miss);
    }

    String html = F("<meta charset=utf-8><body style='font-family:sans-serif;padding:24px'>"
                    "<h2>已保存</h2><p>正在重启…</p>");
    html += tail;
    server.send(200, "text/html; charset=utf-8", html);
    delay(2000);
    ESP.restart();
  });

  server.on("/reset", HTTP_GET, [&]() {
    Preferences w;
    w.begin("wifi", false);
    w.clear();
    w.end();
    cfgClear();
    server.send(200, "text/html; charset=utf-8",
                "<meta charset=utf-8><body style='font-family:sans-serif;padding:24px'>"
                "<h2>已清空</h2><p>正在重启，之后会重新开热点。</p></body>");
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
  Serial.printf("[SYS] 进入深睡 %d 分钟\n", g_cfg.sleepMin);
  Serial.flush();
  esp_sleep_enable_timer_wakeup((uint64_t)g_cfg.sleepMin * 60ULL * 1000000ULL);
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

  cfgLoad();  // 先读 NVS 里的城市/坐标/周期（没有则用 config.h 默认值）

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
