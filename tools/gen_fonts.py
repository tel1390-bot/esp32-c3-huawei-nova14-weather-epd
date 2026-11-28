#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
gen_fonts.py — 为 768x552 四色墨水屏生成 1bpp 位图字库 (C 源码)

用法:
    python tools/gen_fonts.py

输出:
    src/fonts.h        字体声明 + Glyph/Font 结构体
    src/fonts_data.cpp 字模数据 (放在 flash / .rodata)

想增加自己城市名等汉字: 修改 CJK_CHARSET 后重新运行本脚本即可。
依赖: pillow (pip install pillow)
Windows 字体: msyhbd.ttc (微软雅黑 Bold) / seguisb.ttf (Segoe UI Semibold)
"""

import os

from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, "..", "src")

CJK_FONT = r"C:\Windows\Fonts\msyhbd.ttc"   # 微软雅黑 Bold，笔画粗，适合墨水屏
LAT_FONT = r"C:\Windows\Fonts\seguisb.ttf"  # Segoe UI Semibold

# ---- 需要哪些汉字：按需增删 ---------------------------------------------
CJK_CHARSET = (
    # 数字 / 星期 / 时间
    "零一二三四五六七八九十百千万两"
    "年月日时分秒周星期"
    "上下午晚早凌晨夜今明昨后前天"
    # 天气现象
    "晴多云阴雨雪雷阵风雾霾沙尘暴冰雹冻夹小中大特强转间零星"
    # 数据项
    "气温体感湿度压力风向速日出落空气质优良中差污染指数紫外线"
    "最高最低当前未来小时预报表降水概"
    # 提示语
    "请连接网络失败检查重试电量低充正在获取数据等待更新于无"
    "注意保暖防携带伞出行晒舒适干燥潮湿闷热寒冷凉温暖"
    # 地名（默认: 江苏镇江）
    "江苏镇江丹阳界牌市镇区省中国"
    # 半角数字与符号（让中英混排可以用同一套字体）
    "0123456789%°.-+:/()hPaAQI"
    # 界面用语补充
    "次刷新错误池率每分钟第版本暂预计社区端号强度良好一般较弱降温升"
    "色测构建若个块都说明驱动接线常格像角为边的到看配网点并用浏览器件打开会自启成功地址将与"
    "东南西北你供入严右名墨存完密对屏左已手拉排握显板毛深清白睡码确示称站米红级置西超轻进除面黄黑…"
    # 全角标点
    "，。、：！？（）·"
)

# ---- 拉丁字体包含的字符 --------------------------------------------------
LAT_CHARSET = "".join(chr(c) for c in range(32, 127)) + "°℃′″"

# 字体规格: (名字, 字体文件, 像素高度, 字符集, 是否 ttc index)
SPECS = [
    ("latin12", LAT_FONT, 12, LAT_CHARSET),
    ("latin16", LAT_FONT, 16, LAT_CHARSET),
    ("latin22", LAT_FONT, 22, LAT_CHARSET),
    ("latin28", LAT_FONT, 28, "0123456789-+°℃.%:/ "),
    ("latin64", LAT_FONT, 64, "0123456789-+°℃.%:/ "),
    ("cjk16", CJK_FONT, 16, CJK_CHARSET),
    ("cjk22", CJK_FONT, 22, CJK_CHARSET),
    ("cjk28", CJK_FONT, 28, CJK_CHARSET),
]

MAX_W = 128
PAD = 16


def render_glyph(font, ch):
    """渲染单个字符，返回 (w, h, bearing_x, bearing_y, advance, rows_bytes)"""
    ascent, descent = font.getmetrics()
    canvas_h = ascent + descent + 2 * PAD
    canvas = Image.new("L", (MAX_W, canvas_h), 0)
    draw = ImageDraw.Draw(canvas)
    baseline = ascent + PAD
    draw.text((PAD, baseline), ch, font=font, fill=255, anchor="ls")
    bbox = canvas.getbbox()
    advance = int(round(font.getlength(ch)))
    if bbox is None:  # 空白字符
        return 0, 0, 0, 0, advance, b""
    x0, y0, x1, y1 = bbox
    w, h = x1 - x0, y1 - y0
    bx = x0 - PAD               # 相对笔位
    by = y0 - baseline          # 相对基线(负值=在基线之上)
    stride = (w + 7) // 8
    rows = bytearray()
    px = canvas.load()
    for y in range(y0, y1):
        byte = 0
        bit = 0
        for x in range(x0, x1):
            if px[x, y] > 96:
                byte |= 0x80 >> bit
            bit += 1
            if bit == 8:
                rows.append(byte)
                byte = 0
                bit = 0
        if bit:
            rows.append(byte)
    return w, h, bx, by, advance, bytes(rows)


def emit(spec_name, path, size, charset):
    font = ImageFont.truetype(path, size, index=0)
    glyphs = []
    blob = bytearray()
    for ch in sorted(set(charset)):
        w, h, bx, by, adv, rows = render_glyph(font, ch)
        off = len(blob)
        blob += rows
        glyphs.append((ord(ch), w, h, bx, by, adv, off))
    return glyphs, bytes(blob)


def main():
    decl = []
    data = []
    for name, path, size, charset in SPECS:
        glyphs, blob = emit(name, path, size, charset)
        decl.append(
            f"extern const Font font_{name};\n"
        )
        lines = []
        lines.append(f"// ---- {name}: {size}px, {len(glyphs)} glyphs, {len(blob)} bytes ----")
        if blob:
            lines.append(f"static const uint8_t {name}_bmp[] PROGMEM = {{")
            for i in range(0, len(blob), 24):
                chunk = blob[i:i + 24]
                lines.append("  " + ",".join(f"0x{b:02X}" for b in chunk) + ",")
            lines.append("};")
        else:
            lines.append(f"static const uint8_t {name}_bmp[1] PROGMEM = {{0}};")
        lines.append(f"static const Glyph {name}_glyphs[] PROGMEM = {{")
        for cp, w, h, bx, by, adv, off in glyphs:
            lines.append("  {0x%04X,%d,%d,%d,%d,%d,%d}," % (cp, w, h, bx, by, adv, off))
        lines.append("};")
        lines.append(
            f"const Font font_{name} = {{ {name}_glyphs, {len(glyphs)}, {size}, {name}_bmp }};"
        )
        data.append("\n".join(lines))
        print(f"{name}: {len(glyphs)} glyphs, {len(blob)} bytes")

    header = """#pragma once
#include <stdint.h>
#include "gfxfont.h"

// 由 tools/gen_fonts.py 自动生成，请勿手工修改。
""" + "".join(decl)
    with open(os.path.join(SRC, "fonts.h"), "w", encoding="utf-8") as f:
        f.write(header)

    body = """#include "fonts.h"

""" + "\n\n".join(data) + "\n"
    with open(os.path.join(SRC, "fonts_data.cpp"), "w", encoding="utf-8") as f:
        f.write(body)
    print("written:", os.path.join(SRC, "fonts.h"), "and fonts_data.cpp")


if __name__ == "__main__":
    main()
