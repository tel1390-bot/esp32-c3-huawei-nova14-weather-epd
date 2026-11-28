#pragma once

// ─────────────────────────────────────────────────────────────
// 硬件配置：ESP32-C3 SuperMini + 华为 Nova14 墨水屏手机壳
// （3.98" 768x552 四色 BWRY，驱动 IC：JD79665）
//
// 接线（默认值，可在下面改；与 InkSight 的 C3 定义保持一致）：
//   EPD BUSY -> GPIO10
//   EPD RST  -> GPIO2
//   EPD DC   -> GPIO1
//   EPD CS   -> GPIO7
//   EPD SCK  -> GPIO4
//   EPD MOSI -> GPIO6
//   EPD 3V3  -> 3V3      EPD GND -> GND
//
// 注意：手机壳拆下来的屏是裸 FPC，必须自己焊/转接 8pin 排线。
// 上电顺序建议：先接 GND，再接 3V3，最后接信号线。
// ─────────────────────────────────────────────────────────────

#define EPD_W 768
#define EPD_H 552

#define PIN_EPD_SCK   4
#define PIN_EPD_MOSI  6
#define PIN_EPD_CS    7
#define PIN_EPD_DC    1
#define PIN_EPD_RST   2
#define PIN_EPD_BUSY  10

#define PIN_LED       8     // SuperMini 板载蓝色 LED（低电平点亮）
#define PIN_BTN       9     // 板载 BOOT 键，按下为低
#define PIN_BAT_ADC   0     // 电池分压采样（需外部 100k/100k 分压）

// 电池分压比：Vbat = ADC * (R1+R2)/R2，100k/100k 时为 2.0
#define BAT_DIVIDER   2.0f

// 是否使用软件模拟 SPI（默认硬件 SPI，速度快 10 倍以上）
#ifndef EPD_SOFT_SPI
#define EPD_SOFT_SPI 0
#endif
// 硬件 SPI 时钟
#define EPD_SPI_HZ    8000000

// BUSY 电平：JD79665 为 LOW=忙
#define EPD_BUSY_ACTIVE_LOW 1
