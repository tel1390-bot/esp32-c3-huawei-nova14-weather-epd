#include <Arduino.h>
#include <WebServer.h>
#include <math.h>
#include <string.h>
#include <time.h>

#include "preview.h"
#include "canvas.h"
#include "ui.h"
#include "weather.h"
#include "settings.h"

// ─────────────────────────────────────────────────────────────
// 示例数据：配网时还没取到真实天气，这里造一组"看起来合理"的数值，
// 只为看排版（城市名放不放得下、字号、5 日列宽度、曲线高度）
// ─────────────────────────────────────────────────────────────
static void demoWeather(WeatherData& w, struct tm& now) {
  memset(&w, 0, sizeof(w));
  w.valid = true;
  w.temp = 12;
  w.feels = 11;
  w.tmax = 17;
  w.tmin = 9;
  w.humidity = 62;
  w.pressure = 1013;
  w.windKmh = 14;   // ≈3 级
  w.windDeg = 45;   // 东北
  w.aqi = 42;
  w.isDay = true;
  w.code = 3;       // 多云
  strcpy(w.sunrise, "06:42");
  strcpy(w.sunset, "16:58");

  w.dailyCount = 5;
  w.daily[0] = {17, 9, 3};
  w.daily[1] = {16, 8, 1};
  w.daily[2] = {12, 5, 61};
  w.daily[3] = {14, 6, 2};
  w.daily[4] = {15, 7, 3};

  w.hourlyCount = 24;
  for (int i = 0; i < 24; i++) {
    int hour = (15 + i) % 24;
    // 15:00 最高、03:00 最低的正弦曲线
    float t = 12.5f + 4.5f * cosf(2.0f * (float)M_PI * (float)(hour - 15) / 24.0f);
    w.hourly[i].temp = (int8_t)lround(t);

    // 两处降水峰：19:00 与 04:00
    int d1 = (hour - 19 + 24) % 24;
    if (d1 > 12) d1 = 24 - d1;
    int d2 = (hour - 4 + 24) % 24;
    if (d2 > 12) d2 = 24 - d2;
    int p1 = 45 - d1 * 9;
    int p2 = 35 - d2 * 9;
    int p = p1 > p2 ? p1 : p2;
    w.hourly[i].precip = (uint8_t)(p > 0 ? p : 0);
  }

  memset(&now, 0, sizeof(now));
  now.tm_year = 126;  // 2026
  now.tm_mon = 2;     // 3 月
  now.tm_mday = 15;
  now.tm_wday = 0;
  now.tm_hour = 15;
  now.tm_min = 5;
}

// ─────────────────────────────────────────────────────────────
// 4bpp 索引 BMP：调色板前 4 项就是面板的四色
//   BMP 是 BGR 顺序，这里按墨水屏实际观感给色（红偏砖红、黄偏土黄）
// ─────────────────────────────────────────────────────────────
static void buildBmpHeader(uint8_t* hdr, uint32_t imgSize, int w, int h) {
  uint32_t fsize = 54 + 64 + imgSize;
  uint32_t off = 54 + 64;
  uint32_t biSize = 40, comp = 0, clrUsed = 16, clrImp = 16, xppm = 2835, yppm = 2835;
  int32_t bw = w, bh = -h;  // 负高度 = 自上而下存
  uint16_t planes = 1, bpp = 4;

  memset(hdr, 0, 54 + 64);
  hdr[0] = 'B';
  hdr[1] = 'M';
  memcpy(hdr + 2, &fsize, 4);
  memcpy(hdr + 10, &off, 4);
  memcpy(hdr + 14, &biSize, 4);
  memcpy(hdr + 18, &bw, 4);
  memcpy(hdr + 22, &bh, 4);
  memcpy(hdr + 26, &planes, 2);
  memcpy(hdr + 28, &bpp, 2);
  memcpy(hdr + 30, &comp, 4);
  memcpy(hdr + 34, &imgSize, 4);
  memcpy(hdr + 38, &xppm, 4);
  memcpy(hdr + 42, &yppm, 4);
  memcpy(hdr + 46, &clrUsed, 4);
  memcpy(hdr + 50, &clrImp, 4);

  static const uint8_t pal[4][4] = {
      {0, 0, 0, 0},        // 0 黑
      {44, 52, 196, 0},    // 1 红（砖红）
      {24, 180, 236, 0},   // 2 黄（土黄）
      {255, 255, 255, 0},  // 3 白
  };
  for (int i = 0; i < 16; i++) {
    const uint8_t* c = pal[i < 4 ? i : 3];
    memcpy(hdr + 54 + i * 4, c, 4);
  }
}

void previewSendBmp(WebServer& server) {
  struct tm now;
  WeatherData w;
  demoWeather(w, now);

  UiContext ctx;
  ctx.now = &now;
  ctx.batteryPct = 255;
  ctx.refreshCount = 12;
  ctx.isPreview = true;
  uiDrawWeather(w, ctx);

  const int W = Canvas::W;
  const int H = Canvas::H;
  const int ROW = W / 2;  // 4bpp 每行 384 字节，天然 4 字节对齐
  const uint32_t imgSize = (uint32_t)ROW * H;

  uint8_t hdr[54 + 64];
  buildBmpHeader(hdr, imgSize, W, H);

  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(200, "image/bmp", "");
  server.sendContent((const char*)hdr, sizeof(hdr));

  static uint8_t row[ROW];
  for (int y = 0; y < H; y++) {
    for (int x = 0; x < W; x += 2) {
      row[x >> 1] = (uint8_t)(((uint8_t)canvas.at(x, y) << 4) | (uint8_t)canvas.at(x + 1, y));
    }
    server.sendContent((const char*)row, ROW);
  }
  server.sendContent("");  // 结束 chunked
}
