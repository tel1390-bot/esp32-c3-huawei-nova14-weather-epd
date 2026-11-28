#pragma once
#include <Arduino.h>

// ─────────────────────────────────────────────────────────────
// JD79665 / 3.98" 768x552 四色 BWRY 电子纸驱动
// 初始化序列与刷新流程移植自 InkSight 华为手机壳适配固件
// (github.com/krstc/InkSight_adapt_HUAWEI_eink, MIT License)
// 改动：改用硬件 SPI、直接使用画布 2bpp 缓冲、增加握手自检。
// ─────────────────────────────────────────────────────────────

// 初始化面板（会复位并等待 BUSY）
void epdInit();

// 把整屏 2bpp 数据写进面板并刷新（0=黑 1=红 2=黄 3=白）
void epdDisplay(const uint8_t* fb2bpp);

// 让面板进入 deep sleep（刷完务必调用，否则屏会被直流偏置损伤）
void epdSleep();

// 仅做握手：读 BUSY 是否有响应，用于排查接线
bool epdPing();
