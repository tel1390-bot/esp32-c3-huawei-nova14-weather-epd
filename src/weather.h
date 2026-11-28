#pragma once
#include <Arduino.h>

#define HOURLY_N 24
#define DAILY_N 6

struct HourlyPoint {
  int8_t temp;
  uint8_t precip;  // 降水概率 %
};

struct DailyPoint {
  int8_t tmax;
  int8_t tmin;
  uint8_t code;
};

struct WeatherData {
  bool valid;
  int16_t err;         // HTTP 状态码 / 负数表示本地错误
  int8_t temp;
  int8_t feels;
  int8_t tmax;
  int8_t tmin;
  uint8_t humidity;
  uint16_t pressure;   // hPa
  uint8_t windKmh;
  uint16_t windDeg;
  uint8_t aqi;         // 0 表示无数据
  bool isDay;
  uint8_t code;
  char sunrise[6];     // "06:42"
  char sunset[6];      // "16:58"
  uint8_t hourlyCount;
  uint8_t dailyCount;
  HourlyPoint hourly[HOURLY_N];
  DailyPoint daily[DAILY_N];
};

// 拉取天气（Open-Meteo，免 API Key）
bool weatherFetch(WeatherData& out);

// WMO 天气代码 -> 中文描述
const char* wmoText(int code);

// 风力等级（蒲福）
uint8_t windLevel(uint8_t kmh);

// 风向（度）-> 中文方位
const char* windDirText(uint16_t deg);

// AQI 等级文字
const char* aqiText(uint8_t aqi);
