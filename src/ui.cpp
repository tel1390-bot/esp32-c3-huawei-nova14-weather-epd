#include <Arduino.h>
#include "ui.h"
#include "canvas.h"
#include "fonts.h"
#include "icons.h"
#include "board.h"
#include "config.h"
#include "settings.h"
#include <math.h>

// ─────────────────────────────────────────────────────────────
// 768x552 版面（所有坐标都按这块屏标定）
// ─────────────────────────────────────────────────────────────
static const int MARGIN = 18;
static const int HEADER_Y = 46;
static const int HEADER_LINE_Y = 58;
static const int LEFT_X = 22;
static const int DIV_X = 312;
static const int RIGHT_X = 330;
static const int RIGHT_EDGE = 750;

static const char* WEEK_CN[7] = {"周日", "周一", "周二", "周三", "周四", "周五", "周六"};

static void header(const UiContext& ctx) {
  char buf[48];
  if (ctx.isPreview) {
    // 配网页预览：没有真实日期，明确标出来，避免误以为是真数据
    canvas.text(font_cjk22, LEFT_X, HEADER_Y, "版面预览", BLACK);
  } else {
    snprintf(buf, sizeof(buf), "%d月%d日 %s", ctx.now->tm_mon + 1, ctx.now->tm_mday,
             WEEK_CN[ctx.now->tm_wday]);
    canvas.text(font_cjk22, LEFT_X, HEADER_Y, buf, BLACK);
  }

  // 城市名：配网页可能填了长名字，超过 210px 就降一档字号，避免挤到电量图标
  const Font* fc = &font_cjk28;
  int cityW = canvas.textWidth(*fc, g_cfg.city.c_str());
  if (cityW > 210) {
    fc = &font_cjk22;
    cityW = canvas.textWidth(*fc, g_cfg.city.c_str());
  }
  canvas.text(*fc, 268, HEADER_Y, g_cfg.city.c_str(), BLACK);
  if (g_cfg.subtitle.length()) {
    canvas.text(font_cjk16, 276 + cityW, HEADER_Y - 2, g_cfg.subtitle.c_str(), BLACK);
  }

  // 右上角电量
  int bx = 690, by = 26, bw = 46, bh = 16;
  canvas.roundRect(bx, by, bw, bh, 4, BLACK);
  canvas.fillRect(bx + bw, by + 5, 3, 6, BLACK);  // 电池尾部
  int fillW = (bw - 6) * (ctx.batteryPct == 255 ? 100 : ctx.batteryPct) / 100;
  if (fillW > 0) canvas.fillRect(bx + 3, by + 3, fillW, bh - 6, RED);
  if (ctx.batteryPct != 255) {
    snprintf(buf, sizeof(buf), "%d%%", ctx.batteryPct);
    canvas.textRight(font_latin16, bx - 8, HEADER_Y - 4, buf, BLACK);
  }

  canvas.hline(MARGIN, HEADER_LINE_Y, RIGHT_EDGE - MARGIN + 1, BLACK);
  canvas.hline(MARGIN, HEADER_LINE_Y + 1, RIGHT_EDGE - MARGIN + 1, BLACK);
}

static void leftBlock(const WeatherData& w) {
  char buf[48];

  // 当前温度（红色大字）
  snprintf(buf, sizeof(buf), "%d", w.temp);
  canvas.text(font_latin64, LEFT_X, 152, buf, RED);
  int tw = canvas.textWidth(font_latin64, buf);
  canvas.text(font_latin22, LEFT_X + tw + 6, 116, TEMP_UNIT, RED);

  // 天气图标
  drawWeatherIcon(iconForWmo(w.code, !w.isDay), 186, 62, 106);

  // 天气描述
  canvas.text(font_cjk28, LEFT_X, 202, wmoText(w.code), BLACK);

  // 最高 / 最低
  canvas.text(font_cjk16, LEFT_X, 238, "最高", BLACK);
  snprintf(buf, sizeof(buf), "%d°", w.tmax);
  canvas.text(font_latin22, LEFT_X + 40, 238, buf, RED);
  canvas.text(font_cjk16, LEFT_X + 108, 238, "最低", BLACK);
  snprintf(buf, sizeof(buf), "%d°", w.tmin);
  canvas.text(font_latin22, LEFT_X + 148, 238, buf, BLACK);

  // 数据行
  snprintf(buf, sizeof(buf), "体感 %d°", w.feels);
  canvas.text(font_cjk16, LEFT_X, 274, buf, BLACK);
  snprintf(buf, sizeof(buf), "湿度 %d%%", w.humidity);
  canvas.text(font_cjk16, LEFT_X, 302, buf, BLACK);
  snprintf(buf, sizeof(buf), "气压 %dhPa", w.pressure);
  canvas.text(font_cjk16, LEFT_X, 330, buf, BLACK);
  snprintf(buf, sizeof(buf), "%s风 %d级", windDirText(w.windDeg), windLevel(w.windKmh));
  canvas.text(font_cjk16, LEFT_X, 358, buf, BLACK);

  canvas.vline(DIV_X, 66, 372, BLACK);
}

static void forecastBlock(const WeatherData& w, const UiContext& ctx) {
  canvas.text(font_cjk16, RIGHT_X, 84, "未来5天", BLACK);

  int count = w.dailyCount > 5 ? 5 : w.dailyCount;
  for (int i = 0; i < count; i++) {
    int cx = 372 + i * 84;
    char buf[24];
    if (i == 0) canvas.textCenter(font_cjk22, cx, 120, "今天", BLACK);
    else canvas.textCenter(font_cjk22, cx, 120, WEEK_CN[(ctx.now->tm_wday + i) % 7], BLACK);

    drawWeatherIcon(iconForWmo(w.daily[i].code, false), cx - 27, 126, 54);

    snprintf(buf, sizeof(buf), "%d°", w.daily[i].tmax);
    canvas.textCenter(font_latin22, cx, 210, buf, RED);
    snprintf(buf, sizeof(buf), "%d°", w.daily[i].tmin);
    canvas.textCenter(font_latin22, cx, 238, buf, BLACK);
  }

  canvas.hline(RIGHT_X, 254, RIGHT_EDGE - RIGHT_X + 1, BLACK);
}

#if SHOW_HOURLY
static void hourlyBlock(const WeatherData& w, const UiContext& ctx) {
  canvas.text(font_cjk16, RIGHT_X, 278, "24小时", BLACK);
  canvas.textRight(font_cjk16, RIGHT_EDGE, 278, "降水概率", BLACK);

  int n = w.hourlyCount > 23 ? 24 : w.hourlyCount;
  if (n < 2) return;

  int x0 = 382, x1 = RIGHT_EDGE, yT = 296, yB = 404;

  int lo = 100, hi = -100;
  for (int i = 0; i < n; i++) {
    if (w.hourly[i].temp < lo) lo = w.hourly[i].temp;
    if (w.hourly[i].temp > hi) hi = w.hourly[i].temp;
  }
  lo = (int)(floor(lo / 5.0) * 5);
  hi = (int)(ceil(hi / 5.0) * 5);
  if (hi - lo < 5) hi = lo + 5;

  // 横向网格 + 左侧刻度
  for (int v = lo; v <= hi; v += 5) {
    int y = yB - (int)((v - lo) * (yB - yT) / (hi - lo));
    canvas.hline(x0, y, x1 - x0, BLACK);
    char buf[8];
    snprintf(buf, sizeof(buf), "%d", v);
    canvas.textRight(font_latin12, x0 - 6, y + 4, buf, BLACK);
  }

  int step = (x1 - x0) / (n - 1);

  // 降水概率黄色柱
  for (int i = 0; i < n; i++) {
    int h = (int)(w.hourly[i].precip * 30 / 100);
    if (h <= 0) continue;
    int bw = step > 8 ? 8 : step;
    canvas.fillRect(x0 + i * step - bw / 2, yB - h, bw, h, YELLOW);
  }

  // 温度曲线（红）
  int prevX = 0, prevY = 0;
  for (int i = 0; i < n; i++) {
    int x = x0 + i * step;
    int y = yB - (int)((w.hourly[i].temp - lo) * (yB - yT) / (hi - lo));
    if (i > 0) canvas.line(prevX, prevY, x, y, RED, 3);
    canvas.fillCircle(x, y, 2, RED);
    prevX = x;
    prevY = y;
  }

  // 横轴时刻（每 3 小时）
  canvas.vline(x0, yB, 4, BLACK);
  for (int i = 0; i < n; i += 3) {
    int hour = (ctx.now->tm_hour + i) % 24;
    char buf[8];
    snprintf(buf, sizeof(buf), "%d", hour);
    canvas.textCenter(font_latin12, x0 + i * step, yB + 20, buf, BLACK);
  }
  canvas.hline(MARGIN, 444, RIGHT_EDGE - MARGIN + 1, BLACK);
}
#endif

static void footer(const WeatherData& w, const UiContext& ctx) {
  char buf[64];
  canvas.text(font_cjk16, MARGIN, 480, "日出", BLACK);
  canvas.text(font_cjk16, MARGIN + 36, 480, w.sunrise, BLACK);
  canvas.text(font_cjk16, MARGIN + 110, 480, "日落", BLACK);
  canvas.text(font_cjk16, MARGIN + 146, 480, w.sunset, BLACK);

#if SHOW_AQI
  snprintf(buf, sizeof(buf), "空气 %s %d", aqiText(w.aqi), w.aqi);
  canvas.text(font_cjk16, 420, 480, buf, BLACK);
#endif

  snprintf(buf, sizeof(buf), "更新 %02d:%02d", ctx.now->tm_hour, ctx.now->tm_min);
  canvas.textRight(font_cjk16, RIGHT_EDGE, 480, buf, BLACK);

  snprintf(buf, sizeof(buf), "第 %d 次 · 每 %d 分钟", ctx.refreshCount, g_cfg.sleepMin);
  canvas.text(font_cjk16, MARGIN, 516, buf, BLACK);

  canvas.textRight(font_latin16, RIGHT_EDGE, 516, "ESP32-C3", BLACK);
}

// ─────────────────────────────────────────────────────────────
void uiDrawWeather(const WeatherData& w, const UiContext& ctx) {
  canvas.begin();
  header(ctx);
  leftBlock(w);
  forecastBlock(w, ctx);
#if SHOW_HOURLY
  hourlyBlock(w, ctx);
#endif
  footer(w, ctx);
}

void uiDrawError(const char* title, const char* sub, const char* hint, const UiContext& ctx) {
  canvas.begin();
  header(ctx);

  // 警告三角
  int cx = Canvas::W / 2, cy = 210;
  canvas.line(cx, cy - 58, cx - 66, cy + 52, BLACK, 4);
  canvas.line(cx, cy - 58, cx + 66, cy + 52, BLACK, 4);
  canvas.line(cx - 66, cy + 52, cx + 66, cy + 52, BLACK, 4);
  canvas.fillRect(cx - 3, cy - 28, 6, 40, RED);
  canvas.fillRect(cx - 3, cy + 20, 6, 8, RED);

  canvas.textCenter(font_cjk28, cx, 330, title, BLACK);
  canvas.textCenter(font_cjk16, cx, 366, sub, BLACK);
  if (hint && hint[0]) canvas.textCenter(font_cjk16, cx, 402, hint, RED);

  char buf[48];
  snprintf(buf, sizeof(buf), "将在 %d 分钟后重试", g_cfg.sleepMin);
  canvas.textCenter(font_cjk16, cx, 470, buf, BLACK);
}

void uiDrawPanelTest() {
  canvas.begin();
  // 四色色块
  const int bw = Canvas::W / 4, bh = 150;
  canvas.fillRect(0, 0, bw, bh, BLACK);
  canvas.fillRect(bw, 0, bw, bh, RED);
  canvas.fillRect(bw * 2, 0, bw, bh, YELLOW);
  canvas.fillRect(bw * 3, 0, bw, bh, WHITE);
  canvas.rect(0, 0, Canvas::W, bh, BLACK);

  // 坐标网格（每 40px 一条黑线）
  for (int x = 0; x < Canvas::W; x += 40) canvas.vline(x, bh + 8, 200, BLACK);
  for (int y = bh + 8; y < bh + 208; y += 40) canvas.hline(0, y, Canvas::W, BLACK);

  canvas.text(font_cjk28, 16, 210, "黑", WHITE);
  canvas.text(font_cjk28, bw + 16, 210, "红", WHITE);
  canvas.text(font_cjk28, bw * 2 + 16, 210, "黄", BLACK);
  canvas.text(font_cjk28, bw * 3 + 16, 210, "白", BLACK);

  canvas.text(font_cjk28, 24, 330, "四色屏测试", BLACK);
  canvas.text(font_latin22, 24, 372, "768 x 552", BLACK);
  canvas.text(font_cjk16, 24, 412, "若四个色块都正确显示，说明驱动与接线正常", BLACK);
  canvas.text(font_cjk16, 24, 442, "左上角 黑，右下角 白", BLACK);
  canvas.text(font_latin16, 24, 486, __DATE__, RED);
  canvas.text(font_latin16, 24, 508, __TIME__, RED);
}

void uiDrawWifiPortal(const char* apName) {
  canvas.begin();
  canvas.textCenter(font_cjk28, Canvas::W / 2, 200, "等待配网", BLACK);
  canvas.textCenter(font_cjk16, Canvas::W / 2, 250, "请连接热点，用浏览器打开 192.168.4.1", BLACK);
  canvas.textCenter(font_latin22, Canvas::W / 2, 320, apName, RED);
  canvas.textCenter(font_cjk16, Canvas::W / 2, 380, "配网成功后自动重启", BLACK);
}
