#include <Arduino.h>
#include <Preferences.h>
#include "settings.h"
#include "config.h"
#include "canvas.h"
#include "fonts.h"

RuntimeConfig g_cfg = {DEFAULT_CITY, DEFAULT_SUBTITLE, DEFAULT_LATITUDE,
                       DEFAULT_LONGITUDE, DEFAULT_SLEEP_MINUTES};

static uint16_t clampSleep(int m) {
  if (m < 5) return 5;
  if (m > 1440) return 1440;
  return (uint16_t)m;
}

static bool validCoord(float lat, float lon) {
  return lat >= -90.0f && lat <= 90.0f && lon >= -180.0f && lon <= 180.0f;
}

void cfgLoad() {
  Preferences p;
  p.begin("cfg", true);
  g_cfg.city = p.getString("city", DEFAULT_CITY);
  g_cfg.subtitle = p.getString("sub", DEFAULT_SUBTITLE);
  g_cfg.lat = p.getFloat("lat", DEFAULT_LATITUDE);
  g_cfg.lon = p.getFloat("lon", DEFAULT_LONGITUDE);
  g_cfg.sleepMin = clampSleep(p.getUShort("sleep", DEFAULT_SLEEP_MINUTES));
  p.end();

  if (!validCoord(g_cfg.lat, g_cfg.lon)) {
    g_cfg.lat = DEFAULT_LATITUDE;
    g_cfg.lon = DEFAULT_LONGITUDE;
  }
  if (g_cfg.city.length() == 0) g_cfg.city = DEFAULT_CITY;
  if (g_cfg.city.length() > 24) g_cfg.city = g_cfg.city.substring(0, 24);
  if (g_cfg.subtitle.length() > 12) g_cfg.subtitle = g_cfg.subtitle.substring(0, 12);

  Serial.printf("[CFG] %s %s %.4f,%.4f 每%d分钟\n", g_cfg.city.c_str(),
                g_cfg.subtitle.c_str(), g_cfg.lat, g_cfg.lon, g_cfg.sleepMin);
}

bool cfgSave(const String& city, const String& subtitle, float lat, float lon, int sleepMin) {
  if (city.length() == 0 || !validCoord(lat, lon)) return false;
  Preferences p;
  p.begin("cfg", false);
  p.putString("city", city);
  p.putString("sub", subtitle);
  p.putFloat("lat", lat);
  p.putFloat("lon", lon);
  p.putUShort("sleep", clampSleep(sleepMin));
  p.end();
  g_cfg.city = city;
  g_cfg.subtitle = subtitle;
  g_cfg.lat = lat;
  g_cfg.lon = lon;
  g_cfg.sleepMin = clampSleep(sleepMin);
  return true;
}

void cfgClear() {
  Preferences p;
  p.begin("cfg", false);
  p.clear();
  p.end();
  g_cfg = {DEFAULT_CITY, DEFAULT_SUBTITLE, DEFAULT_LATITUDE, DEFAULT_LONGITUDE,
           DEFAULT_SLEEP_MINUTES};
}

// ── UTF-8 解码（只用于查字模）────────────────────────────────
static uint32_t nextCp(const char*& s) {
  uint8_t b = (uint8_t)*s;
  if (b == 0) return 0;
  if (b < 0x80) { s += 1; return b; }
  if ((b & 0xE0) == 0xC0) { uint32_t v = ((b & 0x1F) << 6) | (s[1] & 0x3F); s += 2; return v; }
  if ((b & 0xF0) == 0xE0) {
    uint32_t v = ((b & 0x0F) << 12) | ((s[1] & 0x3F) << 6) | (s[2] & 0x3F);
    s += 3; return v;
  }
  if ((b & 0xF8) == 0xF0) {
    uint32_t v = ((b & 0x07) << 18) | ((s[1] & 0x3F) << 12) | ((s[2] & 0x3F) << 6) | (s[3] & 0x3F);
    s += 4; return v;
  }
  s += 1;
  return 0;
}

uint32_t cfgMissingGlyph(const String& utf8) {
  const char* s = utf8.c_str();
  while (true) {
    uint32_t cp = nextCp(s);
    if (!cp) return 0;
    if (cp < 0x80) continue;  // ASCII 走拉丁字库，永远有
    // 城市名用 28px 大字，这里按最严格的那套字库校验
    if (!canvas.hasChar(font_cjk28, cp)) return cp;
  }
}
