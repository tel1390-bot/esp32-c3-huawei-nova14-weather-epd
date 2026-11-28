#pragma once
#include <time.h>
#include "weather.h"

struct UiContext {
  const struct tm* now;
  uint8_t batteryPct;   // 0..100，255 表示未知
  uint16_t refreshCount;
};

void uiDrawWeather(const WeatherData& w, const UiContext& ctx);
void uiDrawError(const char* title, const char* sub, const char* hint, const UiContext& ctx);
void uiDrawPanelTest();
void uiDrawWifiPortal(const char* apName);
