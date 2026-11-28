#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""检查源码"字符串字面量"里的汉字是否都在位图字库里。"""
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, "..", "src")

sys.path.insert(0, HERE)
from gen_fonts import CJK_CHARSET  # noqa: E402

used = set()
for name in os.listdir(SRC):
    if not (name.endswith(".cpp") or name.endswith(".h")):
        continue
    if name in ("fonts_data.cpp", "fonts.h"):
        continue
    with open(os.path.join(SRC, name), encoding="utf-8") as f:
        text = f.read()
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)          # 块注释
    text = re.sub(r"//[^\n]*", "", text)                        # 行注释
    for lit in re.findall(r'"((?:[^"\\]|\\.)*)"', text):
        for ch in lit:
            if ord(ch) > 0x7F:
                used.add(ch)

missing = sorted(c for c in used if c not in set(CJK_CHARSET))
if missing:
    print("缺少字形(%d):" % len(missing), "".join(missing))
    sys.exit(1)
print("字库覆盖检查通过：字符串中共用到 %d 个非 ASCII 字符" % len(used))
