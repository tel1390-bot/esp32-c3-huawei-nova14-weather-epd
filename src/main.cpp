#include <Arduino.h>
#include <WiFi.h>
#include <Preferences.h>
#include <WebServer.h>
#include <time.h>

#include "board.h"
#include "canvas.h"
#include "config.h"
#include "epd_jd79665.h"
#include "preview.h"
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

// ── 预览图：用示例天气渲染整版，再把帧缓存转成 BMP 直出 ────────
// 帧缓存是 2bpp（每字节 4 像素），BMP 标准只认 1/4/8/16/24/32 位，
// 所以每行把 2bpp 展开成 4bpp（每字节 2 像素）再发出去。
// 注意 BMP 是自下而上存行，发送时从最后一行往前发。
static void sampleWeather(WeatherData& w) {
  memset(&w, 0, sizeof(w));
  w.valid = true;
  w.temp = 12;
  w.feels = 11;
  w.tmax = 17;
  w.tmin = 9;
  w.humidity = 62;
  w.pressure = 1013;
  w.windKmh = 12;
  w.windDeg = 45;
  w.aqi = 42;
  w.isDay = true;
  w.code = 3;  // 多云
  strcpy(w.sunrise, "06:42");
  strcpy(w.sunset, "16:58");

  static const int8_t mx[6] = {17, 16, 12, 14, 15, 16};
  static const int8_t mn[6] = {9, 8, 5, 6, 7, 8};
  static const uint8_t cd[6] = {3, 2, 61, 3, 1, 3};
  w.dailyCount = 6;
  for (int i = 0; i < 6; i++) {
    w.daily[i].tmax = mx[i];
    w.daily[i].tmin = mn[i];
    w.daily[i].code = cd[i];
  }

  static const int8_t ht[24] = {12, 11, 10, 9, 8, 9, 11, 13, 15, 16, 17, 18,
                                18, 17, 16, 15, 14, 13, 12, 11, 10, 10, 9, 9};
  static const uint8_t hp[24] = {0, 0, 5, 10, 16, 12, 8, 5, 5, 8, 10, 12,
                                 10, 8, 5, 5, 5, 8, 11, 8, 5, 5, 5, 5};
  w.hourlyCount = 24;
  for (int i = 0; i < 24; i++) {
    w.hourly[i].temp = ht[i];
    w.hourly[i].precip = hp[i];
  }
}

// 写 BMP 头（14 文件头 + 40 信息头 + 16 调色板 = 70 字节）
static void buildBmpHeader(uint8_t* h, uint32_t imgBytes) {
  uint32_t total = 70 + imgBytes;
  memset(h, 0, 70);
  h[0] = 'B';
  h[1] = 'M';
  h[2] = total & 0xFF; h[3] = (total >> 8) & 0xFF; h[4] = (total >> 16) & 0xFF; h[5] = (total >> 24) & 0xFF;
  h[10] = 70;  // 像素数据偏移
  uint32_t hs = 40;
  h[14] = hs;  // 信息头大小
  h[18] = Canvas::W & 0xFF; h[19] = (Canvas::W >> 8) & 0xFF;
  h[20] = Canvas::W >> 16;  h[21] = (Canvas::W >> 24) & 0xFF;
  h[22] = Canvas::H & 0xFF; h[23] = (Canvas::H >> 8) & 0xFF;
  h[24] = Canvas::H >> 16;  h[25] = (Canvas::H >> 24) & 0xFF;
  h[26] = 1;   // planes
  h[28] = 4;   // 4bpp（BMP 标准不支持 2bpp，所以每行做一次展开）
  h[34] = imgBytes & 0xFF; h[35] = (imgBytes >> 8) & 0xFF;
  h[36] = (imgBytes >> 16) & 0xFF; h[37] = (imgBytes >> 24) & 0xFF;
  h[38] = 0xB1; h[39] = 0x0B;   // 2835 px/m ≈ 72dpi
  h[42] = 0xB1; h[43] = 0x0B;
  h[46] = 4;   // 调色板 4 色
  h[50] = 4;
  // 调色板：0 黑 / 1 红 / 2 黄 / 3 白（B, G, R, 0）
  h[54 + 0] = 0x00; h[54 + 1] = 0x00; h[54 + 2] = 0x00;
  h[54 + 4] = 0x00; h[54 + 5] = 0x00; h[54 + 6] = 0xFF;
  h[54 + 8] = 0x00; h[54 + 9] = 0xFF; h[54 + 10] = 0xFF;
  h[54 + 12] = 0xFF; h[54 + 13] = 0xFF; h[54 + 14] = 0xFF;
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

  // 预览图：/preview.bmp?city=常州&sub=江苏 —— 用示例天气渲染整版（所见即所得）
  server.on("/preview.bmp", HTTP_GET, [&]() {
    String city = server.arg("city");
    String sub = server.arg("sub");
    if (city.length() == 0) city = g_cfg.city;
    String oldCity = g_cfg.city, oldSub = g_cfg.subtitle;
    g_cfg.city = city;
    g_cfg.subtitle = sub;

    WeatherData w;
    sampleWeather(w);
    UiContext ctx;
    struct tm now;
    memset(&now, 0, sizeof(now));
    time_t t = time(nullptr);
    localtime_r(&t, &now);
    if (now.tm_year < 124) {  // 没对时就用一个示例日期
      now.tm_year = 126; now.tm_mon = 10; now.tm_mday = 28;
      now.tm_hour = 15; now.tm_min = 5; now.tm_wday = 6;
    }
    ctx.now = &now;
    ctx.batteryPct = 100;
    ctx.refreshCount = 12;
    uiDrawWeather(w, ctx);

    g_cfg.city = oldCity;
    g_cfg.subtitle = oldSub;

    const uint32_t srcRowBytes = Canvas::W / 4;   // 2bpp 源行
    const uint32_t dstRowBytes = Canvas::W / 2;   // 4bpp 目标行（768/2=384，天然 4 字节对齐）
    const uint32_t imgBytes = dstRowBytes * Canvas::H;
    uint8_t hdr[70];
    buildBmpHeader(hdr, imgBytes);
    server.sendHeader("Cache-Control", "no-store");
    server.setContentLength(70 + imgBytes);
    server.send(200, "image/bmp", "");
    server.sendContent((const char*)hdr, 70);

    const uint8_t* fb = canvas.buffer();
    uint8_t row[Canvas::W / 2];
    for (int y = Canvas::H - 1; y >= 0; y--) {
      const uint8_t* src = fb + (uint32_t)y * srcRowBytes;
      for (uint32_t i = 0; i < srcRowBytes; i++) {
        uint8_t b = src[i];
        // 2bpp: [px0 px1 px2 px3] 各 2 bit（高位在前） -> 4bpp: [px0 px1]
        row[i * 2] = (uint8_t)(((b & 0xC0) >> 2) | ((b & 0x30) >> 4));
        row[i * 2 + 1] = (uint8_t)(((b & 0x0C) << 2) | (b & 0x03));
      }
      server.sendContent((const char*)row, dstRowBytes);
    }
  });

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
                    "<form id=f method=post action=/save>");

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

    // 预览：直接请求设备渲染的 BMP，版式与屏上完全一致（数值是示例）
    html += F("<h3>预览</h3>"
              "<p style='color:#666;margin:0 0 8px;font-size:14px'>"
              "下面的图就是屏上会显示的样子（示例天气数据），改完城市名点一下「刷新预览」看看会不会太长。</p>"
              "<img id=pv src='/preview.bmp' alt='预览' style='width:100%;border:1px solid #ccc;border-radius:6px;background:#fff'>"
              "<button type=button onclick=\"var f=document.getElementById('f');pv.src='/preview.bmp?city='+encodeURIComponent(f.city.value)+'&sub='+encodeURIComponent(f.sub.value)+'&t='+Date.now()\" "
              "style='width:100%;padding:10px;margin:10px 0 20px;font-size:15px;background:#eee;border:1px solid #ccc;border-radius:6px'>刷新预览</button>");

    html += F("<button type=button onclick=\"window.open('/preview?city='+"
              "encodeURIComponent(document.forms[0].city.value)+'&sub='+"
              "encodeURIComponent(document.forms[0].sub.value),'_blank')\" "
              "style='width:100%;padding:12px;font-size:16px;margin-bottom:10px;"
              "background:#fff;color:#111;border:1px solid #111;border-radius:6px'>"
              "先看版面效果（用示例数据，不改设置）</button>");

    html += F("<button style='width:100%;padding:14px;font-size:17px;background:#111;color:#fff;border:0;border-radius:6px'>"
              "保存并重启</button></form>"
              "<p style='margin-top:24px'><a href='/reset' style='color:#b00'>清空配网与设置</a></p>"
              "</body></html>");
    server.send(200, "text/html; charset=utf-8", html);
  });

  // 版面预览：用示例数据画一版，直接回一张 768x552 的 BMP
  server.on("/preview", HTTP_GET, [&]() {
    String city = server.arg("city");
    String sub = server.arg("sub");
    city.trim();
    sub.trim();
    if (city.length() > 24) city = city.substring(0, 24);
    if (sub.length() > 12) sub = sub.substring(0, 12);
    if (city.length()) g_cfg.city = city;
    g_cfg.subtitle = sub;
    Serial.printf("[PREVIEW] %s %s\n", g_cfg.city.c_str(), g_cfg.subtitle.c_str());
    previewSendBmp(server);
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
