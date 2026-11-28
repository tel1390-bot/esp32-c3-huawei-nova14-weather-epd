#pragma once
#include <stdint.h>

// 1bpp 位图字体结构（由 tools/gen_fonts.py 生成，格式参考 Adafruit GFXfont 思路）
struct Glyph {
  uint16_t cp;     // Unicode 码位
  uint8_t w;       // 位图宽
  uint8_t h;       // 位图高
  int8_t bx;       // 位图左边相对笔位
  int8_t by;       // 位图顶部相对基线（负值=基线上方）
  uint8_t adv;     // 前进量
  uint32_t off;    // 位图数据在 blob 中的字节偏移
};

struct Font {
  const Glyph *glyphs;
  uint16_t count;
  uint8_t size;    // 像素高度，仅作参考
  const uint8_t *bitmap;
};
