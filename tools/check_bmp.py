#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
check_bmp.py — 验证固件里 /preview 端点输出的 BMP 格式（不烧板子）

固件用 4bpp 索引 BMP + 负高度（自上而下）+ 16 色板（前 4 项 = 黑/红/黄/白），
逐行 chunked 发送。这个脚本用同样的头部/调色板/打包规则把 preview.png 转成 BMP，
再用 PIL 重新打开，确认浏览器看到的就是屏上那一版。

用法:
    python tools/check_bmp.py            # 生成 preview_check.bmp 并自检
"""

import os
import struct

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..")
SRC = os.path.join(ROOT, "preview.png")
OUT = os.path.join(ROOT, "preview_check.bmp")

# 与固件 preview.cpp 一致：索引 0..3 = 黑/红/黄/白，BMP 里是 BGR 顺序
PALETTE = [
    (0, 0, 0),        # 0 黑
    (44, 52, 196),    # 1 红（砖红）
    (24, 180, 236),   # 2 黄（土黄）
    (255, 255, 255),  # 3 白
]


def nearest_index(rgb):
    r, g, b = rgb[:3]
    best, bestd = 0, 1 << 30
    for i, (pr, pg, pb) in enumerate(PALETTE):
        d = (r - pr) ** 2 + (g - pg) ** 2 + (b - pb) ** 2
        if d < bestd:
            best, bestd = i, d
    return best


def build_bmp(img):
    """按 preview.cpp 的规则打包：4bpp、负高度、行宽 4 字节对齐"""
    w, h = img.size
    assert w % 2 == 0, "宽度必须是偶数（4bpp 每字节 2 像素）"
    row_bytes = w // 2
    assert row_bytes % 4 == 0, "行宽需 4 字节对齐"
    img = img.convert("RGB")
    px = img.load()

    data = bytearray()
    for y in range(h):
        for x in range(0, w, 2):
            hi = nearest_index(px[x, y])
            lo = nearest_index(px[x + 1, y])
            data.append((hi << 4) | lo)

    fsize = 54 + 64 + len(data)
    # BITMAPFILEHEADER + BITMAPINFOHEADER
    hdr = struct.pack(
        "<2sIHHI IiiHHIIiiII",
        b"BM", fsize, 0, 0, 54 + 64,
        40, w, -h, 1, 4, 0, len(data), 2835, 2835, 16, 16,
    )
    pal = bytearray()
    for i in range(16):
        r, g, b = PALETTE[i] if i < 4 else PALETTE[3]
        pal += bytes((b, g, r, 0))
    return bytes(hdr) + bytes(pal) + bytes(data)


def main():
    img = Image.open(SRC)
    bmp = build_bmp(img)
    with open(OUT, "wb") as f:
        f.write(bmp)
    print(f"written {OUT}  {len(bmp)} bytes  ({img.size[0]}x{img.size[1]})")

    # 自检：用 PIL 重新解码，检查尺寸/模式/几种关键颜色
    back = Image.open(OUT)
    back.load()
    print("PIL 解码:", back.size, back.mode)
    assert back.size == (768, 552), "尺寸不对"
    pal = back.getpalette()[:12]
    print("调色板前 4 色 RGB:", [tuple(pal[i * 3:i * 3 + 3]) for i in range(4)])

    counts = back.convert("RGB").getcolors(maxcolors=1 << 20)
    print("颜色种类:", len(counts))
    for cnt, rgb in sorted(counts, reverse=True)[:4]:
        print(f"  {rgb} x {cnt}")
    print("OK")


if __name__ == "__main__":
    main()
