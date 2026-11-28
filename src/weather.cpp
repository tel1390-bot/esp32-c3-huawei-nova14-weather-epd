#include <Arduino.h>
#include "weather.h"
#include "config.h"
#include "settings.h"
#include "icons.h"
#include <math.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>

// Open-Meteo：免费、无需 Key、支持中国全境，精度来自多家数值模式。
// 如果更想沿用原项目的 OpenWeatherMap，可自行替换 weatherFetch 内部实现。

static bool httpGetJson(const String& url, JsonDocument& doc) {
  WiFiClientSecure client;
  client.setInsecure();  // 免证书校验，节省 RAM/Flash（天气数据无隐私风险）
  HTTPClient http;
  http.setTimeout(HTTP_TIMEOUT_MS);
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  if (!http.begin(client, url)) {
    Serial.println("[HTTP] begin 失败");
    return false;
  }
  int code = http.GET();
  if (code != 200) {
    Serial.printf("[HTTP] %d %s\n", code, url.c_str());
    http.end();
    return false;
  }
  DeserializationError err = deserializeJson(doc, http.getStream());
  http.end();
  if (err) {
    Serial.printf("[JSON] %s\n", err.c_str());
    return false;
  }
  return true;
}

static void copyHhMm(char* dst, const char* iso) {
  // "2026-11-28T06:42" -> "06:42"
  if (!iso || strlen(iso) < 16) {
    strcpy(dst, "--:--");
    return;
  }
  dst[0] = iso[11];
  dst[1] = iso[12];
  dst[2] = ':';
  dst[3] = iso[14];
  dst[4] = iso[15];
  dst[5] = 0;
}

bool weatherFetch(WeatherData& out) {
  memset(&out, 0, sizeof(out));
  out.err = -1;

  char url[512];
  snprintf(url, sizeof(url),
           "https://api.open-meteo.com/v1/forecast?latitude=%.4f&longitude=%.4f"
           "&current=temperature_2m,relative_humidity_2m,apparent_temperature,"
           "is_day,weather_code,wind_speed_10m,wind_direction_10m,pressure_msl"
           "&daily=weather_code,temperature_2m_max,temperature_2m_min,sunrise,sunset"
           "&hourly=temperature_2m,precipitation_probability"
           "&timezone=auto&forecast_days=%d&forecast_hours=%d",
           g_cfg.lat, g_cfg.lon, DAILY_N, HOURLY_N);

  JsonDocument doc;
  if (!httpGetJson(String(url), doc)) {
    out.err = -2;
    return false;
  }

  JsonObject cur = doc["current"];
  out.temp = (int8_t)lround((double)(cur["temperature_2m"] | 0.0));
  out.feels = (int8_t)lround((double)(cur["apparent_temperature"] | 0.0));
  out.humidity = (uint8_t)(cur["relative_humidity_2m"] | 0);
  out.pressure = (uint16_t)lround((double)(cur["pressure_msl"] | 1013.0));
  out.windKmh = (uint8_t)lround((double)(cur["wind_speed_10m"] | 0.0));
  out.windDeg = (uint16_t)(cur["wind_direction_10m"] | 0);
  out.code = (uint8_t)(cur["weather_code"] | 3);
  out.isDay = (cur["is_day"] | 1) != 0;

  JsonArray dcode = doc["daily"]["weather_code"];
  JsonArray dmax = doc["daily"]["temperature_2m_max"];
  JsonArray dmin = doc["daily"]["temperature_2m_min"];
  out.dailyCount = 0;
  for (JsonVariant v : dcode) {
    if (out.dailyCount >= DAILY_N) break;
    out.daily[out.dailyCount].code = (uint8_t)(v | 0);
    out.daily[out.dailyCount].tmax = (int8_t)lround((double)(dmax[out.dailyCount] | 0.0));
    out.daily[out.dailyCount].tmin = (int8_t)lround((double)(dmin[out.dailyCount] | 0.0));
    out.dailyCount++;
  }
  if (out.dailyCount > 0) {
    out.tmax = out.daily[0].tmax;
    out.tmin = out.daily[0].tmin;
  } else {
    out.tmax = out.temp;
    out.tmin = out.temp;
  }

  copyHhMm(out.sunrise, doc["daily"]["sunrise"][0] | "2026-01-01T06:00");
  copyHhMm(out.sunset, doc["daily"]["sunset"][0] | "2026-01-01T18:00");

  JsonArray htemp = doc["hourly"]["temperature_2m"];
  JsonArray hprec = doc["hourly"]["precipitation_probability"];
  out.hourlyCount = 0;
  for (JsonVariant v : htemp) {
    if (out.hourlyCount >= HOURLY_N) break;
    out.hourly[out.hourlyCount].temp = (int8_t)lround((double)(v | 0.0));
    out.hourly[out.hourlyCount].precip = (uint8_t)(hprec[out.hourlyCount] | 0);
    out.hourlyCount++;
  }

  out.valid = true;
  out.err = 200;

  // ── 空气质量（可选，失败不影响主界面）────────────────────
  char aqUrl[256];
  snprintf(aqUrl, sizeof(aqUrl),
           "https://air-quality-api.open-meteo.com/v1/air-quality?latitude=%.4f"
           "&longitude=%.4f&current=us_aqi&timezone=auto",
           g_cfg.lat, g_cfg.lon);
  JsonDocument aq;
  if (httpGetJson(String(aqUrl), aq)) {
    out.aqi = (uint8_t)(aq["current"]["us_aqi"] | 0);
  }
  return true;
}

const char* wmoText(int code) {
  switch (code) {
    case 0: return "晴";
    case 1: return "晴间多云";
    case 2: return "多云";
    case 3: return "阴";
    case 45:
    case 48: return "雾";
    case 51: return "毛毛雨";
    case 53: return "小雨";
    case 55: return "中雨";
    case 56:
    case 57: return "冻雨";
    case 61: return "小雨";
    case 63: return "中雨";
    case 65: return "大雨";
    case 66:
    case 67: return "冻雨";
    case 71: return "小雪";
    case 73: return "中雪";
    case 75: return "大雪";
    case 77: return "米雪";
    case 80: return "阵雨";
    case 81: return "强阵雨";
    case 82: return "暴雨";
    case 85:
    case 86: return "阵雪";
    case 95: return "雷阵雨";
    case 96:
    case 99: return "雷暴冰雹";
    default: return "多云";
  }
}

uint8_t windLevel(uint8_t kmh) {
  // 蒲福风级（km/h 上限）
  static const uint16_t lim[] = {1, 5, 11, 19, 28, 38, 49, 61, 74, 88, 102, 117, 134, 149, 166, 183, 200};
  for (uint8_t i = 0; i < 17; i++) {
    if (kmh <= lim[i]) return i;
  }
  return 17;
}

const char* windDirText(uint16_t deg) {
  static const char* dirs[] = {"北", "东北", "东", "东南", "南", "西南", "西", "西北"};
  int idx = ((int)((deg + 22.5) / 45.0)) % 8;
  return dirs[idx];
}

const char* aqiText(uint8_t aqi) {
  if (aqi == 0) return "--";
  if (aqi <= 50) return "优";
  if (aqi <= 100) return "良";
  if (aqi <= 150) return "轻度";
  if (aqi <= 200) return "中度";
  if (aqi <= 300) return "重度";
  return "严重";
}
