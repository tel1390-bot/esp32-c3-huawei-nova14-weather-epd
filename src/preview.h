#pragma once
#include <Arduino.h>
#include <WebServer.h>

// 配网页的「版面预览」：用示例天气数据 + 当前城市名画一版，
// 直接以 4bpp 索引 BMP 分块发给浏览器（552 行逐行发，不占大块内存）。
// 浏览器里看到的就是屏上的排布（颜色按四色屏的观感调过）。
void previewSendBmp(WebServer& server);
