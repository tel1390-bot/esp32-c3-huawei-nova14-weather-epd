#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
selftest_bmp.py — 校验固件里 buildBmpHeader() 的字节布局是否正确。

用同一套偏移/调色板规则在 PC 上生成一张 768x552 的 2bpp BMP，
再用 PIL 读回来，逐像素比对颜色。全部一致才算头写对了。
"""

import os
from PIL import Image, ImageDraw

W, H = 768, 552
HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "preview_bmp_test.bmp")

# 与 canvas.h 中的 Color 枚举一致：0 黑 / 1 红 / 2 黄 / 3 白
PALETTE_RGB = [(0, 0, 0), (255, 0, 0), (255, 255, 0), (255, 255, 255)]


def make_index_image():
    """造一张四色测试图：四象限 + 斜线 + 每 4 像素一换的条纹（检验 2bpp 打包）"""
    im = Image.new("P", (W, H), 3)  # 3 = 白
    px = im.load()
    for y in range(H):
        for x in range(W):
            if y < H // 2:
                c = 0 if x < W // 2 else 1      # 左上黑，右上红
            else:
                c = 2 if x < W // 2 else 3      # 左下黄，右下白
            if (x // 4 + y // 4) % 7 == 0:
                c = 1                            # 红格子
            if (x // 4) % 4 == 0 and y > H // 2:
                c = 0                            # 竖条纹，检验每字节 4 像素
            px[x, y] = c
    return im


def pack_rows(im):
    """先 2bpp 打包（每字节 4 像素，高位在前），再展开成 BMP 认可的 4bpp"""
    px = im.load()
    src_row_bytes = W // 4
    rows = []
    for y in range(H):
        b = bytearray(src_row_bytes)
        for x in range(W):
            b[x >> 2] |= px[x, y] << (6 - ((x & 3) << 1))
        # 2bpp -> 4bpp：[px0 px1 px2 px3] -> [px0 px1]
        out = bytearray(W // 2)
        for i, v in enumerate(b):
            out[i * 2] = ((v & 0xC0) >> 2) | ((v & 0x30) >> 4)
            out[i * 2 + 1] = ((v & 0x0C) << 2) | (v & 0x03)
        rows.append(bytes(out))
    return rows


def build_header(img_bytes):
    """与固件 buildBmpHeader() 完全相同的字段与偏移"""
    pal_size = 16
    total = 14 + 40 + pal_size + img_bytes
    h = bytearray(70)
    h[0:2] = b"BM"
    h[2:6] = total.to_bytes(4, "little")
    h[10:14] = (70).to_bytes(4, "little")
    h[14:18] = (40).to_bytes(4, "little")
    h[18:22] = W.to_bytes(4, "little")
    h[22:26] = H.to_bytes(4, "little")      # 正数 = 自下而上
    h[26:28] = (1).to_bytes(2, "little")    # planes
    h[28:30] = (4).to_bytes(2, "little")    # 4bpp
    h[30:34] = (0).to_bytes(4, "little")    # BI_RGB
    h[34:38] = img_bytes.to_bytes(4, "little")
    h[38:42] = (2835).to_bytes(4, "little")
    h[42:46] = (2835).to_bytes(4, "little")
    h[46:50] = (4).to_bytes(4, "little")    # clrUsed
    h[50:54] = (4).to_bytes(4, "little")    # clrImportant
    for i, (r, g, b) in enumerate(PALETTE_RGB):
        h[54 + i * 4 + 0] = b
        h[54 + i * 4 + 1] = g
        h[54 + i * 4 + 2] = r
        h[54 + i * 4 + 3] = 0
    return bytes(h)


def main():
    im = make_index_image()
    rows = pack_rows(im)
    img_bytes = len(rows) * len(rows[0])
    blob = build_header(img_bytes)
    # BMP 自下而上：先写最后一行
    for row in reversed(rows):
        blob += row
    with open(OUT, "wb") as f:
        f.write(blob)
    print(f"wrote {OUT}  total={len(blob)} bytes (expect {70 + img_bytes})")
    assert len(blob) == 70 + img_bytes, "文件长度与头部声明不符"

    # 读回来校验
    back = Image.open(OUT).convert("RGB")
    print("decoded size:", back.size, "mode->RGB")
    assert back.size == (W, H), "尺寸不对"
    bp, op = back.load(), im.load()
    diff = 0
    for y in range(H):
        for x in range(W):
            if bp[x, y] != PALETTE_RGB[op[x, y]]:
                diff += 1
                if diff <= 3:
                    print("mismatch at", x, y, bp[x, y], PALETTE_RGB[op[x, y]])
    print("pixel mismatches:", diff)
    assert diff == 0, "颜色对不上，调色板/位序写错了"
    print("OK: BMP 头与 2bpp 打包均正确")


if __name__ == "__main__":
    main()
