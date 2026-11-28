#include "epd_jd79665.h"
#include "board.h"
#include <SPI.h>

// ── 底层 SPI ────────────────────────────────────────────────
#if EPD_SOFT_SPI
static void spiSend(const uint8_t* buf, size_t len) {
  for (size_t i = 0; i < len; i++) {
    uint8_t d = buf[i];
    for (int b = 0; b < 8; b++) {
      digitalWrite(PIN_EPD_MOSI, (d & 0x80) ? HIGH : LOW);
      d <<= 1;
      digitalWrite(PIN_EPD_SCK, HIGH);
      digitalWrite(PIN_EPD_SCK, LOW);
    }
  }
}
#else
static void spiSend(const uint8_t* buf, size_t len) {
  static bool begun = false;
  if (!begun) {
    SPI.begin(PIN_EPD_SCK, -1, PIN_EPD_MOSI, -1);
    SPI.beginTransaction(SPISettings(EPD_SPI_HZ, MSBFIRST, SPI_MODE0));
    begun = true;
  }
  SPI.writeBytes(buf, len);
}
#endif

static void epdCmd(uint8_t cmd) {
  digitalWrite(PIN_EPD_DC, LOW);
  digitalWrite(PIN_EPD_CS, LOW);
  spiSend(&cmd, 1);
  digitalWrite(PIN_EPD_CS, HIGH);
}

static void epdData(const uint8_t* data, size_t len) {
  digitalWrite(PIN_EPD_DC, HIGH);
  digitalWrite(PIN_EPD_CS, LOW);
  spiSend(data, len);
  digitalWrite(PIN_EPD_CS, HIGH);
}

static void epdData1(uint8_t d) { epdData(&d, 1); }

static bool busyActive() {
#if EPD_BUSY_ACTIVE_LOW
  return digitalRead(PIN_EPD_BUSY) == LOW;
#else
  return digitalRead(PIN_EPD_BUSY) == HIGH;
#endif
}

static bool epdWaitBusy(uint32_t timeoutMs = 180000) {
  uint32_t t0 = millis();
  while (busyActive()) {
    delay(5);
    if (millis() - t0 > timeoutMs) {
      Serial.println("[EPD] BUSY 超时，检查 BUSY 接线/供电");
      return false;
    }
  }
  return true;
}

static void epdHardwareReset() {
  digitalWrite(PIN_EPD_RST, HIGH);
  delay(20);
  digitalWrite(PIN_EPD_RST, LOW);
  delay(2);
  digitalWrite(PIN_EPD_RST, HIGH);
  delay(20);
}

static void epdSetWindow() {
  uint8_t d[9] = {
      0x00, 0x00,                       // x0 = 0
      0x02, 0xFF,                       // x1 = 767
      0x00, 0x00,                       // y0 = 0
      0x02, 0x27,                       // y1 = 551
      0x01};
  epdCmd(0x83);
  epdData(d, sizeof(d));
}

bool epdPing() {
  pinMode(PIN_EPD_BUSY, INPUT);
  epdHardwareReset();
  // 正常面板复位后 BUSY 会拉低一段时间；空脚悬空则是高电平
  for (int i = 0; i < 40; i++) {
    if (busyActive()) {
      Serial.println("[EPD] 握手成功：检测到 BUSY 拉低");
      return true;
    }
    delay(5);
  }
  Serial.printf("[EPD] 握手失败：BUSY=%d，检查排线/供电\n", digitalRead(PIN_EPD_BUSY));
  return false;
}

static void epdInitPanel() {
  epdHardwareReset();
  epdWaitBusy(3000);
  delay(30);

  epdCmd(0xAA);                      // CMDH
  uint8_t aa[6] = {0x49, 0x55, 0x20, 0x08, 0x09, 0x18};
  epdData(aa, 6);

  epdCmd(0x01); epdData1(0x3F);      // 电源设定
  epdCmd(0x00);
  uint8_t p0[2] = {0x4B, 0x69};      // 升压/驱动电压
  epdData(p0, 2);

  epdCmd(0x05);
  uint8_t p5[4] = {0x40, 0x1F, 0x1F, 0x2C};
  epdData(p5, 4);

  epdCmd(0x08);
  uint8_t p8[4] = {0x6F, 0x1F, 0x1F, 0x22};
  epdData(p8, 4);

  epdCmd(0x06);
  uint8_t p6[4] = {0x6F, 0x1F, 0x14, 0x14};
  epdData(p6, 4);

  epdCmd(0x03);
  uint8_t p3[4] = {0x00, 0x54, 0x00, 0x44};
  epdData(p3, 4);

  epdCmd(0x60);
  uint8_t p60[2] = {0x02, 0x00};      // 温度补偿
  epdData(p60, 2);

  epdCmd(0x30); epdData1(0x08);       // PLL
  epdCmd(0x50); epdData1(0x3F);       // VCOM

  epdCmd(0x61);                       // 分辨率 768 x 552
  uint8_t res[4] = {(uint8_t)(EPD_W >> 8), (uint8_t)(EPD_W & 0xFF),
                    (uint8_t)(EPD_H >> 8), (uint8_t)(EPD_H & 0xFF)};
  epdData(res, 4);

  epdCmd(0x65);                       // GSST
  uint8_t p65[4] = {0x10, 0x00, 0x20, 0x00};
  epdData(p65, 4);

  epdCmd(0xE3); epdData1(0x2F);
  epdCmd(0x84); epdData1(0x01);

  epdSetWindow();
  epdCmd(0x04);                       // 上电
  epdWaitBusy(60000);
}

void epdInit() {
  pinMode(PIN_EPD_RST, OUTPUT);
  pinMode(PIN_EPD_DC, OUTPUT);
  pinMode(PIN_EPD_CS, OUTPUT);
  pinMode(PIN_EPD_BUSY, INPUT);
  digitalWrite(PIN_EPD_CS, HIGH);
  digitalWrite(PIN_EPD_RST, HIGH);
  epdInitPanel();
}

void epdDisplay(const uint8_t* fb2bpp) {
  epdInitPanel();

  epdCmd(0x10);                       // 写数据（2bpp，4 像素/字节）
  epdData(fb2bpp, (EPD_W * EPD_H) / 4);

  epdSetWindow();
  epdCmd(0x12);                       // 刷新
  epdData1(0x00);
  epdWaitBusy(180000);

  epdCmd(0x02);                       // 关电
  epdData1(0x00);
  epdWaitBusy(5000);
}

void epdSleep() {
  epdCmd(0x07);
  epdData1(0xA5);
  delay(200);
}
