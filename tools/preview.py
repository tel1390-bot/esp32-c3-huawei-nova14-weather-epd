#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
preview.py — 按 src/ui.cpp 的版面参数渲染一张效果示意图（768x552 四色）。
仅用于沟通视觉稿，实际显示由 C 固件绘制。
"""
import os
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "preview.png")

W, H = 768, 552
PALETTE = {
    "black": (22, 22, 20),
    "red": (150, 32, 34),
    "yellow": (216, 152, 32),
    "white": (238, 238, 232),
}
BLACK, RED, YELLOW, WHITE = (PALETTE[k] for k in ("black", "red", "yellow", "white"))

CJK = r"C:\Windows\Fonts\msyhbd.ttc"
LAT = r"C:\Windows\Fonts\seguisb.ttf"
f_cjk16 = ImageFont.truetype(CJK, 16)
f_cjk22 = ImageFont.truetype(CJK, 22)
f_cjk28 = ImageFont.truetype(CJK, 28)
f_lat12 = ImageFont.truetype(LAT, 12)
f_lat16 = ImageFont.truetype(LAT, 16)
f_lat22 = ImageFont.truetype(LAT, 22)
f_lat64 = ImageFont.truetype(LAT, 64)

img = Image.new("RGB", (W, H), WHITE)
d = ImageDraw.Draw(img)


def text(x, y, s, font, color=BLACK, anchor="ls"):
    d.text((x, y), s, font=font, fill=color, anchor=anchor)


def text_w(s, font):
    return d.textlength(s, font=font)


def rrect(x, y, w, h, r, color):
    d.rounded_rectangle([x, y, x + w, y + h], radius=r, outline=color, width=2)


def sun(cx, cy, r, beam=2):
    d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=YELLOW)
    import math
    for i in range(8):
        a = i * math.pi / 4
        x0, y0 = cx + math.cos(a) * (r + 14), cy + math.sin(a) * (r + 14)
        x1, y1 = cx + math.cos(a) * (r + 30), cy + math.sin(a) * (r + 30)
        d.line([x0, y0, x1, y1], fill=YELLOW, width=beam)


def cloud(cx, cy, size, color=BLACK):
    r1, r2, r3 = int(size * .2), int(size * .24), int(size * .19)
    xl = cx - size // 4 - r1
    xr = cx + size // 4 + r3
    base = cy
    d.ellipse([cx - size // 4 - r1, base - r1, cx - size // 4 + r1, base + r1], fill=color)
    d.ellipse([cx - r2, base - r1 // 2 - r2, cx + r2, base - r1 // 2 + r2], fill=color)
    d.ellipse([cx + size // 4 - r3, base - r3, cx + size // 4 + r3, base + r3], fill=color)
    d.rectangle([xl, base, xr, base + r1 + 4], fill=color)


def icon(kind, x, y, size):
    """与 icons.cpp 近似的手绘图标"""
    cx, cy = x + size // 2, y + size // 2
    if kind == "sun":
        sun(cx, cy, int(size * .22))
    elif kind == "sun_cloud":
        sun(x + int(size * .33), y + int(size * .33), int(size * .15))
        cloud(x + int(size * .62), y + int(size * .64), int(size * .62))
    elif kind == "overcast":
        cloud(x + int(size * .44), y + int(size * .42), int(size * .56))
        cloud(x + int(size * .6), y + int(size * .62), int(size * .62))
    elif kind == "rain":
        cloud(cx, y + int(size * .38), int(size * .64))
        for i in range(3):
            xx = x + int(size * (.22 + i * .27))
            d.line([xx, y + int(size * .66), xx - 6, y + int(size * .86)], fill=BLACK, width=2)
    else:
        cloud(cx, cy, int(size * .66))


# ── 页眉 ────────────────────────────────────────────────────
text(22, 46, "11月28日 周六", f_cjk22)
text(268, 46, "镇江", f_cjk28)
text(268 + text_w("镇江", f_cjk28) + 8, 46, "江苏", f_cjk16)

bx, by, bw, bh = 690, 26, 46, 16
rrect(bx, by, bw, bh, 4, BLACK)
d.rectangle([bx + bw, by + 5, bx + bw + 3, by + 11], fill=BLACK)
d.rectangle([bx + 3, by + 3, bx + 3 + int((bw - 6) * .82), by + bh - 3], fill=RED)
text(bx - 8, 42, "82%", f_lat16, anchor="rs")

d.line([18, 58, 751, 58], fill=BLACK, width=2)

# ── 左栏 ────────────────────────────────────────────────────
text(22, 152, "12", f_lat64, RED)
text(22 + text_w("12", f_lat64) + 6, 116, "°C", f_lat22, RED)
icon("sun_cloud", 186, 62, 106)
text(22, 202, "多云", f_cjk28)

text(22, 238, "最高", f_cjk16)
text(62, 238, "17°", f_lat22, RED)
text(130, 238, "最低", f_cjk16)
text(170, 238, "9°", f_lat22)

text(22, 274, "体感 11°", f_cjk16)
text(22, 302, "湿度 62%", f_cjk16)
text(22, 330, "气压 1013hPa", f_cjk16)
text(22, 358, "东北风 3级", f_cjk16)

d.line([312, 66, 312, 438], fill=BLACK, width=2)

# ── 五日预报 ────────────────────────────────────────────────
text(330, 84, "未来5天", f_cjk16)
days = ["今天", "周日", "周一", "周二", "周三"]
codes = ["sun_cloud", "sun", "rain", "sun_cloud", "overcast"]
hi, lo = [17, 16, 12, 14, 15], [9, 8, 5, 6, 7]
for i in range(5):
    cx = 372 + i * 84
    text(cx, 120, days[i], f_cjk22, anchor="ms")
    icon(codes[i], cx - 27, 126, 54)
    text(cx, 210, f"{hi[i]}°", f_lat22, RED, anchor="ms")
    text(cx, 238, f"{lo[i]}°", f_lat22, BLACK, anchor="ms")
d.line([330, 254, 751, 254], fill=BLACK, width=2)

# ── 24 小时 ─────────────────────────────────────────────────
text(330, 278, "24小时", f_cjk16)
text(750, 278, "降水概率", f_cjk16, anchor="rs")

x0, x1, yT, yB = 382, 750, 296, 404
temps = [12, 11, 10, 9, 9, 8, 8, 9, 11, 13, 15, 17, 18, 17, 16, 15, 14, 13, 12, 11, 10, 9, 9, 8]
precs = [0, 0, 5, 10, 15, 30, 45, 40, 20, 10, 5, 0, 0, 0, 5, 10, 20, 25, 15, 5, 0, 0, 0, 0]
lo_v, hi_v = 5, 20
for v in range(5, 21, 5):
    y = yB - (v - lo_v) * (yB - yT) // (hi_v - lo_v)
    d.line([x0, y, x1, y], fill=BLACK, width=1)
    text(x0 - 6, y + 4, str(v), f_lat12, anchor="rs")

step = (x1 - x0) // (len(temps) - 1)
for i, p in enumerate(precs):
    if p <= 0:
        continue
    h = p * 30 // 100
    if h:
        d.rectangle([x0 + i * step - 4, yB - h, x0 + i * step + 4, yB], fill=YELLOW)
pts = []
for i, t in enumerate(temps):
    px = x0 + i * step
    py = yB - (t - lo_v) * (yB - yT) // (hi_v - lo_v)
    pts.append((px, py))
    d.ellipse([px - 2, py - 2, px + 2, py + 2], fill=RED)
for i in range(1, len(pts)):
    d.line([pts[i - 1], pts[i]], fill=RED, width=3)

for i in range(0, 24, 3):
    text(x0 + i * step, yB + 20, str((15 + i) % 24), f_lat12, anchor="ms")
d.line([18, 444, 751, 444], fill=BLACK, width=1)

# ── 页脚 ────────────────────────────────────────────────────
text(18, 480, "日出", f_cjk16)
text(54, 480, "06:42", f_cjk16)
text(128, 480, "日落", f_cjk16)
text(164, 480, "16:58", f_cjk16)
text(420, 480, "空气 良 42", f_cjk16)
text(750, 480, "更新 15:05", f_cjk16, anchor="rs")
text(18, 516, "第 12 次 · 每 30 分钟", f_cjk16)
text(750, 516, "ESP32-C3", f_lat16, anchor="rs")

# 圆角外壳暗示（手机壳视窗）
mask = Image.new("L", (W, H), 0)
ImageDraw.Draw(mask).rounded_rectangle([6, 6, W - 7, H - 7], radius=26, fill=255)
out = Image.new("RGB", (W, H), (245, 245, 243))
out.paste(img, (0, 0), mask)
out.save(OUT)
print("written", OUT)
