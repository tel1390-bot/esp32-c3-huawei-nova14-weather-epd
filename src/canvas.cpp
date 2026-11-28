#include <Arduino.h>
#include "canvas.h"
#include <string.h>
#include <math.h>

Canvas canvas;

void Canvas::begin() { memset(fb_, 0xFF, sizeof(fb_)); }  // 0xFF = 全白

void Canvas::fill(Color c) { memset(fb_, (uint8_t)(c * 0x55), sizeof(fb_)); }

void Canvas::hline(int x, int y, int w, Color c) {
  if (w <= 0) return;
  int x1 = x + w - 1;
  if (x1 < 0 || x >= W || y < 0 || y >= H) return;
  if (x < 0) x = 0;
  if (x1 >= W) x1 = W - 1;
  for (int i = x; i <= x1; i++) px(i, y, c);
}

void Canvas::vline(int x, int y, int h, Color c) {
  if (h <= 0) return;
  int y1 = y + h - 1;
  if (y1 < 0 || y >= H || x < 0 || x >= W) return;
  if (y < 0) y = 0;
  if (y1 >= H) y1 = H - 1;
  int idx = (y * W + x) >> 2;
  int shift = 6 - ((x & 3) << 1);
  uint8_t mask = (uint8_t)(3 << shift);
  uint8_t val = (uint8_t)((uint8_t)c << shift);
  // 行步进 = W/4 字节
  for (int yy = y; yy <= y1; yy++) {
    int i = idx + (yy - y) * (W / 4);
    fb_[i] = (fb_[i] & ~mask) | val;
  }
}

void Canvas::rect(int x, int y, int w, int h, Color c) {
  hline(x, y, w, c);
  hline(x, y + h - 1, w, c);
  vline(x, y, h, c);
  vline(x + w - 1, y, h, c);
}

void Canvas::fillRect(int x, int y, int w, int h, Color c) {
  if (w <= 0 || h <= 0) return;
  for (int yy = y; yy < y + h; yy++) hline(x, yy, w, c);
}

void Canvas::line(int x0, int y0, int x1, int y1, Color c, int thick) {
  int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
  int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
  int err = dx + dy;
  while (true) {
    if (thick <= 1) {
      px(x0, y0, c);
    } else if (thick == 2) {
      px(x0, y0, c);
      px(x0 + 1, y0, c);
      px(x0, y0 + 1, c);
      px(x0 + 1, y0 + 1, c);
    } else {
      fillCircle(x0, y0, (thick + 1) / 2, c);
    }
    if (x0 == x1 && y0 == y1) break;
    int e2 = 2 * err;
    if (e2 >= dy) { err += dy; x0 += sx; }
    if (e2 <= dx) { err += dx; y0 += sy; }
  }
}

void Canvas::circle(int cx, int cy, int r, Color c) {
  int x = r, y = 0, err = 1 - r;
  while (x >= y) {
    px(cx + x, cy + y, c); px(cx + y, cy + x, c);
    px(cx - y, cy + x, c); px(cx - x, cy + y, c);
    px(cx - x, cy - y, c); px(cx - y, cy - x, c);
    px(cx + y, cy - x, c); px(cx + x, cy - y, c);
    y++;
    if (err < 0) {
      err += 2 * y + 1;
    } else {
      x--;
      err += 2 * (y - x) + 1;
    }
  }
}

void Canvas::fillCircle(int cx, int cy, int r, Color c) {
  for (int y = -r; y <= r; y++) {
    int dx = (int)(sqrt((double)(r * r - y * y)) + 0.35);
    hline(cx - dx, cy + y, dx * 2 + 1, c);
  }
}

void Canvas::roundRect(int x, int y, int w, int h, int r, Color c) {
  hline(x + r, y, w - 2 * r, c);
  hline(x + r, y + h - 1, w - 2 * r, c);
  vline(x, y + r, h - 2 * r, c);
  vline(x + w - 1, y + r, h - 2 * r, c);
  int cx0 = x + r, cy0 = y + r, cx1 = x + w - 1 - r, cy1 = y + h - 1 - r;
  auto arc = [&](int cx, int cy, int sx, int sy) {
    int px_ = r, py_ = 0, err = 1 - r;
    while (px_ >= py_) {
      px(cx + sx * py_, cy + sy * px_, c);
      px(cx + sx * px_, cy + sy * py_, c);
      py_++;
      if (err < 0) err += 2 * py_ + 1;
      else { px_--; err += 2 * (py_ - px_) + 1; }
    }
  };
  arc(cx0, cy0, -1, -1);
  arc(cx1, cy0, 1, -1);
  arc(cx0, cy1, -1, 1);
  arc(cx1, cy1, 1, 1);
}

const Glyph* Canvas::findGlyph(const Font& f, uint32_t cp) const {
  int lo = 0, hi = (int)f.count - 1;
  while (lo <= hi) {
    int mid = (lo + hi) >> 1;
    uint16_t v = f.glyphs[mid].cp;
    if (cp == v) return &f.glyphs[mid];
    if (cp < v) hi = mid - 1; else lo = mid + 1;
  }
  return nullptr;
}

void Canvas::glyph(const Font& f, int x, int baseline, uint32_t cp, Color c, int* advance) {
  const Glyph* g = findGlyph(f, cp);
  if (!g) {
    if (advance) *advance = f.size / 2;
    return;
  }
  if (advance) *advance = g->adv;
  if (g->w == 0 || g->h == 0) return;
  int stride = (g->w + 7) / 8;
  const uint8_t* p = f.bitmap + g->off;
  int ox = x + g->bx;
  int oy = baseline + g->by;
  for (int row = 0; row < g->h; row++) {
    const uint8_t* src = p + row * stride;
    for (int col = 0; col < g->w; col++) {
      if (src[col >> 3] & (0x80 >> (col & 7))) px(ox + col, oy + row, c);
    }
  }
}

// 简易 UTF-8 解码
static uint32_t nextCp(const char*& s) {
  uint8_t b = (uint8_t)*s;
  if (b == 0) return 0;
  if (b < 0x80) { s += 1; return b; }
  if ((b & 0xE0) == 0xC0) { uint32_t v = ((b & 0x1F) << 6) | (s[1] & 0x3F); s += 2; return v; }
  if ((b & 0xF0) == 0xE0) {
    uint32_t v = ((b & 0x0F) << 12) | ((s[1] & 0x3F) << 6) | (s[2] & 0x3F);
    s += 3; return v;
  }
  if ((b & 0xF8) == 0xF0) {
    uint32_t v = ((b & 0x07) << 18) | ((s[1] & 0x3F) << 12) | ((s[2] & 0x3F) << 6) | (s[3] & 0x3F);
    s += 4; return v;
  }
  s += 1;
  return '?';
}

void Canvas::text(const Font& f, int x, int baseline, const char* utf8, Color c) {
  const char* s = utf8;
  int pen = x;
  while (true) {
    uint32_t cp = nextCp(s);
    if (!cp) break;
    int adv = 0;
    glyph(f, pen, baseline, cp, c, &adv);
    pen += adv;
  }
}

void Canvas::textSpaced(const Font& f, int x, int baseline, const char* utf8, Color c, int extra) {
  const char* s = utf8;
  int pen = x;
  while (true) {
    uint32_t cp = nextCp(s);
    if (!cp) break;
    int adv = 0;
    glyph(f, pen, baseline, cp, c, &adv);
    pen += adv + extra;
  }
}

int Canvas::textWidth(const Font& f, const char* utf8) const {
  const char* s = utf8;
  int w = 0;
  while (true) {
    uint32_t cp = nextCp(s);
    if (!cp) break;
    const Glyph* g = findGlyph(f, cp);
    w += g ? g->adv : f.size / 2;
  }
  return w;
}

void Canvas::textRight(const Font& f, int xRight, int baseline, const char* utf8, Color c) {
  text(f, xRight - textWidth(f, utf8), baseline, utf8, c);
}

void Canvas::textCenter(const Font& f, int cx, int baseline, const char* utf8, Color c) {
  text(f, cx - textWidth(f, utf8) / 2, baseline, utf8, c);
}

void Canvas::bitmap1bpp(int x, int y, int w, int h, const uint8_t* data, Color color, bool opaque) {
  int stride = (w + 7) / 8;
  for (int row = 0; row < h; row++) {
    for (int col = 0; col < w; col++) {
      bool set = data[row * stride + (col >> 3)] & (0x80 >> (col & 7));
      if (set) px(x + col, y + row, color);
      else if (opaque) px(x + col, y + row, WHITE);
    }
  }
}
