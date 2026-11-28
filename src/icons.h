#pragma once
#include <stdint.h>

enum WeatherIcon : uint8_t {
  IC_SUN = 0,
  IC_SUN_CLOUD,
  IC_CLOUD,
  IC_OVERCAST,
  IC_RAIN,
  IC_HEAVY_RAIN,
  IC_SNOW,
  IC_FOG,
  IC_THUNDER,
  IC_SLEET,
  IC_MOON,
  IC_MOON_CLOUD,
};

WeatherIcon iconForWmo(int code, bool night);

// 在 (x,y) 左上角画一个 size x size 的四色天气图标
void drawWeatherIcon(WeatherIcon ic, int x, int y, int size);
