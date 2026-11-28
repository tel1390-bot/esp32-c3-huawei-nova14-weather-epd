#pragma once
#include <Arduino.h>
#include "gfxfont.h"

// ─────────────────────────────────────────────────────────────
// 768x552 四色墨水屏 (BWRY) 的 2bpp 画布
// 颜色编号与 JD79665 面板 RAM 一致:
//   0 = 黑, 1 = 红, 2 = 黄, 3 = 白
// 每像素 2 bit，每字节 4 像素（高位在前）
// ─────────────────────────────────────────────────────────────

enum Color : uint8_t {
  BLACK = 0,
  RED = 1,
  YELLOW = 2,
  WHITE = 3,
};

class Canvas {
 public:
  static constexpr int W = 768;
  static constexpr int H = 552;
  static constexpr int FB_BYTES = (W * H) / 4;

  void begin();                    // 清成白色
  void fill(Color c);
  inline void px(int x, int y, Color c) {
    if ((unsigned)x >= (unsigned)W || (unsigned)y >= (unsigned)H) return;
    int idx = (y * W + x) >> 2;
    int shift = 6 - ((x & 3) << 1);
    fb_[idx] = (fb_[idx] & ~(uint8_t)(3 << shift)) | ((uint8_t)c << shift);
  }
  inline Color at(int x, int y) const {
    if ((unsigned)x >= (unsigned)W || (unsigned)y >= (unsigned)H) return WHITE;
    int idx = (y * W + x) >> 2;
    int shift = 6 - ((x & 3) << 1);
    return (Color)((fb_[idx] >> shift) & 3);
  }

  void hline(int x, int y, int w, Color c);
  void vline(int x, int y, int h, Color c);
  void rect(int x, int y, int w, int h, Color c);
  void fillRect(int x, int y, int w, int h, Color c);
  void line(int x0, int y0, int x1, int y1, Color c, int thick = 1);
  void circle(int cx, int cy, int r, Color c);
  void fillCircle(int cx, int cy, int r, Color c);
  void roundRect(int x, int y, int w, int h, int r, Color c);

  // 文本（基线对齐）。缺字时跳过并留出空格。
  void text(const Font& f, int x, int baseline, const char* utf8, Color c);
  bool hasChar(const Font& f, uint32_t cp) const { return findGlyph(f, cp) != nullptr; }
  void textRight(const Font& f, int xRight, int baseline, const char* utf8, Color c);
  void textCenter(const Font& f, int cx, int baseline, const char* utf8, Color c);
  int textWidth(const Font& f, const char* utf8) const;
  // 逐字间隔加宽版本
  void textSpaced(const Font& f, int x, int baseline, const char* utf8, Color c, int extra);

  // 1bpp 位图（MSB 在前），set 位画成 color
  void bitmap1bpp(int x, int y, int w, int h, const uint8_t* data, Color color, bool opaque = false);

  const uint8_t* buffer() const { return fb_; }
  uint8_t* buffer() { return fb_; }

 private:
  void glyph(const Font& f, int x, int baseline, uint32_t cp, Color c, int* advance);
  const Glyph* findGlyph(const Font& f, uint32_t cp) const;
  uint8_t fb_[FB_BYTES];
};

extern Canvas canvas;
