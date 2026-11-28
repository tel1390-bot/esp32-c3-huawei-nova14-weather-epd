#pragma once

// ┌───────────────────────────────────────────────────────────┐
// │  你需要改的只有这个文件里的几行                              │
// └───────────────────────────────────────────────────────────┘

// ── WiFi ────────────────────────────────────────────────────
#define WIFI_SSID       "你的WiFi名称"
#define WIFI_PASSWORD   "你的WiFi密码"
// 连不上时是否开热点配网（1=开，2.4G 热点 "WeatherEPD-xxxx"）
#define WIFI_FALLBACK_AP 1

// ── 位置（这里只是「出厂默认值」，配网页面可改并存进 NVS）────────
// 镇江：32.1877, 119.4250    丹阳：31.9986, 119.6060
#define DEFAULT_LATITUDE  32.1877
#define DEFAULT_LONGITUDE 119.4250
#define DEFAULT_CITY      "镇江"
#define DEFAULT_SUBTITLE  "江苏"
// 字体只包含 gen_fonts.py 里列的汉字，换城市名请改脚本重新生成

// ── 刷新策略（同样是默认值，配网页面可改）──────────────────────
#define DEFAULT_SLEEP_MINUTES   30      // 深睡时长（分钟）
#define DEFAULT_FULL_REFRESH_EVERY 6    // 每 N 次刷新做一次全屏刷新清残影
#define HTTP_TIMEOUT_MS 15000
#define WIFI_TIMEOUT_MS 15000

// ── 时间 ────────────────────────────────────────────────────
#define TZ_STRING       "CST-8"  // 中国标准时间
#define NTP_SERVER_1    "ntp.aliyun.com"
#define NTP_SERVER_2    "ntp.tencent.com"

// ── 显示 ────────────────────────────────────────────────────
#define SHOW_AQI        1
#define SHOW_HOURLY     1
#define TEMP_UNIT       "°C"
