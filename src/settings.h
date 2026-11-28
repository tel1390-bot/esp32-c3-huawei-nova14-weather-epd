#pragma once
#include <Arduino.h>

// ─────────────────────────────────────────────────────────────
// 运行期配置：默认值来自 config.h，第一次配网保存后存在 NVS，
// 之后改城市/坐标/刷新周期都不用重新编译。
// ─────────────────────────────────────────────────────────────
struct RuntimeConfig {
  String city;              // 屏上显示的城市名
  String subtitle;          // 城市名旁边的小字（省/区）
  float lat;
  float lon;
  uint16_t sleepMin;        // 深睡分钟数
};

extern RuntimeConfig g_cfg;

void cfgLoad();             // 读 NVS；无记录则用 config.h 里的默认值

// 保存（输入已校验）；返回 false 表示地址/周期不合法
bool cfgSave(const String& city, const String& subtitle, float lat, float lon, int sleepMin);

void cfgClear();

// 字库覆盖检查：返回第一个没有字模的码点，0 表示全部覆盖
uint32_t cfgMissingGlyph(const String& utf8);
