#include <Arduino.h>
#include "icons.h"
#include "canvas.h"

// ── 按 0..1000 归一化坐标绘制，自动缩放 ─────────────────────
struct Pen {
  int x, y, s;
  int X(int v) const { return x + (v * s) / 1000; }
  int Y(int v) const { return y + (v * s) / 1000; }
  int R(int v) const { return (v * s) / 1000; }
};

static void sun(Canvas& c, Pen& p, int cx, int cy, int r, bool rays) {
  c.fillCircle(p.X(cx), p.Y(cy), p.R(r), YELLOW);
  if (!rays) return;
  for (int i = 0; i < 8; i++) {
    static const int dx[] = {0, 707, 1000, 707, 0, -707, -1000, -707};
    static const int dy[] = {-1000, -707, 0, 707, 1000, 707, 0, -707};
    int x0 = p.X(cx + dx[i] * (r + 120) / 1000);
    int y0 = p.Y(cy + dy[i] * (r + 120) / 1000);
    int x1 = p.X(cx + dx[i] * (r + 330) / 1000);
    int y1 = p.Y(cy + dy[i] * (r + 330) / 1000);
    c.line(x0, y0, x1, y1, YELLOW, 2);
  }
}

static void cloudShape(Canvas& c, Pen& p, int cx, int cy, int w, Color col) {
  int r1 = p.R(w * 200 / 1000);
  int r2 = p.R(w * 240 / 1000);
  int r3 = p.R(w * 190 / 1000);
  int xL = p.X(cx - w / 4) - r1;
  int xR = p.X(cx + w / 4) + r3;
  int baseY = p.Y(cy);
  int baseH = r1 + 2;
  c.fillCircle(p.X(cx - w / 4), baseY, r1, col);
  c.fillCircle(p.X(cx), p.Y(cy - r1 / 2), r2, col);
  c.fillCircle(p.X(cx + w / 4), baseY, r3, col);
  c.fillRect(xL, baseY, xR - xL, baseH, col);
  // 底部压平（留出一条直边，更像"云"）
  c.fillRect(xL, baseY + baseH, xR - xL, 2, col);
}

static void rainDrops(Canvas& c, Pen& p, int cx, int cy, int n, Color col) {
  for (int i = 0; i < n; i++) {
    int x = p.X(cx - 260 + i * (520 / (n - 1 ? n - 1 : 1)));
    c.line(x, p.Y(cy), x - p.R(60), p.Y(cy + 260), col, 2);
  }
}

static void snowFlakes(Canvas& c, Pen& p, int cx, int cy) {
  for (int i = 0; i < 3; i++) {
    int x = p.X(cx - 240 + i * 240);
    int y = p.Y(cy + 100);
    int r = p.R(70);
    c.line(x - r, y, x + r, y, BLACK, 2);
    c.line(x, y - r, x, y + r, BLACK, 2);
    c.line(x - r / 2, y - r / 2, x + r / 2, y + r / 2, BLACK, 2);
    c.line(x - r / 2, y + r / 2, x + r / 2, y - r / 2, BLACK, 2);
  }
}

void drawWeatherIcon(WeatherIcon ic, int x, int y, int size) {
  Pen p{x, y, size};
  switch (ic) {
    case IC_SUN:
      sun(canvas, p, 500, 500, 210, true);
      break;
    case IC_SUN_CLOUD:
      sun(canvas, p, 330, 330, 150, true);
      cloudShape(canvas, p, 560, 620, 620, BLACK);
      break;
    case IC_CLOUD:
      cloudShape(canvas, p, 500, 500, 660, BLACK);
      break;
    case IC_OVERCAST:
      cloudShape(canvas, p, 430, 420, 560, BLACK);
      cloudShape(canvas, p, 580, 600, 620, BLACK);
      break;
    case IC_RAIN:
      cloudShape(canvas, p, 500, 380, 640, BLACK);
      rainDrops(canvas, p, 500, 700, 3, BLACK);
      break;
    case IC_HEAVY_RAIN:
      cloudShape(canvas, p, 500, 360, 660, BLACK);
      rainDrops(canvas, p, 500, 660, 4, BLACK);
      rainDrops(canvas, p, 500, 830, 4, BLACK);
      break;
    case IC_SNOW:
      cloudShape(canvas, p, 500, 360, 640, BLACK);
      snowFlakes(canvas, p, 500, 700);
      break;
    case IC_FOG:
      cloudShape(canvas, p, 500, 330, 620, BLACK);
      for (int i = 0; i < 3; i++) {
        canvas.fillRect(p.X(200), p.Y(650 + i * 130), p.X(800) - p.X(200), p.R(70), BLACK);
      }
      break;
    case IC_THUNDER:
      cloudShape(canvas, p, 500, 350, 640, BLACK);
      canvas.line(p.X(560), p.Y(600), p.X(430), p.Y(780), YELLOW, 4);
      canvas.line(p.X(430), p.Y(780), p.X(540), p.Y(770), YELLOW, 4);
      canvas.line(p.X(540), p.Y(770), p.X(430), p.Y(950), YELLOW, 4);
      break;
    case IC_SLEET:
      cloudShape(canvas, p, 500, 360, 640, BLACK);
      rainDrops(canvas, p, 400, 660, 2, BLACK);
      snowFlakes(canvas, p, 700, 620);
      break;
    case IC_MOON: {
      canvas.fillCircle(p.X(500), p.Y(500), p.R(300), BLACK);
      canvas.fillCircle(p.X(650), p.Y(430), p.R(250), WHITE);
      break;
    }
    case IC_MOON_CLOUD:
      canvas.fillCircle(p.X(330), p.Y(380), p.R(220), BLACK);
      canvas.fillCircle(p.X(430), p.Y(330), p.R(180), WHITE);
      cloudShape(canvas, p, 560, 620, 600, BLACK);
      break;
  }
}

WeatherIcon iconForWmo(int code, bool night) {
  switch (code) {
    case 0: return night ? IC_MOON : IC_SUN;
    case 1: return night ? IC_MOON_CLOUD : IC_SUN_CLOUD;
    case 2: return night ? IC_MOON_CLOUD : IC_SUN_CLOUD;
    case 3: return IC_OVERCAST;
    case 45:
    case 48: return IC_FOG;
    case 51:
    case 53:
    case 55: return IC_RAIN;
    case 56:
    case 57:
    case 66:
    case 67: return IC_SLEET;
    case 61:
    case 80: return IC_RAIN;
    case 63:
    case 81: return IC_RAIN;
    case 65:
    case 82: return IC_HEAVY_RAIN;
    case 71:
    case 73:
    case 75:
    case 77:
    case 85:
    case 86: return IC_SNOW;
    case 95:
    case 96:
    case 99: return IC_THUNDER;
    default: return IC_CLOUD;
  }
}
