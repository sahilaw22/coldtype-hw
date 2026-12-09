#include "touch_sm.h"
#include "pin_config.h"
#include <Wire.h>
#include <stdlib.h>

static const int16_t  DRAG_THRESHOLD_PX = 14;
static const uint32_t LONG_PRESS_MS     = 500;
static const uint32_t MAX_TAP_MS        = 600;

static bool     touching  = false;
static bool     isDrag    = false;
static bool     longFired = false;
static uint16_t startX = 0, startY = 0;
static uint16_t curX   = 0, curY   = 0;
static uint32_t startMs = 0;

static void ftResetPulse() {
  digitalWrite(TP_RST, LOW);
  delay(8);
  digitalWrite(TP_RST, HIGH);
  delay(150);
}

void touchInit() {
  pinMode(TP_RST, OUTPUT);
  ftResetPulse();
  Wire.begin(IIC_SDA, IIC_SCL, 400000);

  bool ack = false;
  for (uint32_t t0 = millis(); !ack && (millis() - t0 < 600); ) {
    Wire.beginTransmission((uint8_t)FT3168_ADDR);
    ack = (Wire.endTransmission() == 0);
    if (!ack) delay(25);
  }
  if (!ack) ftResetPulse();
  Serial.printf("[TOUCH] FT3168 %s\n", ack ? "ready" : "reset-pulsed");
}

bool touchReadRaw(uint16_t &x, uint16_t &y) {
  // Single burst read from 0x02..0x06: touch count + XH/XL/YH/YL
  Wire.beginTransmission((uint8_t)FT3168_ADDR);
  Wire.write(0x02);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((uint8_t)FT3168_ADDR, (uint8_t)5) < 5) return false;

  uint8_t count = Wire.read();
  uint8_t xh = Wire.read(), xl = Wire.read();
  uint8_t yh = Wire.read(), yl = Wire.read();
  if (count == 0 || count > 5) return false;

  x = ((xh & 0x0F) << 8) | xl;
  y = ((yh & 0x0F) << 8) | yl;
  return (x < LCD_WIDTH && y < LCD_HEIGHT);
}

bool touchIsActive() { return touching; }

void touchPoll(Screen activeScreen, bool screenOff, const TouchCallbacks &cb) {
  static uint8_t  nackCount  = 0;
  static uint32_t quietUntil = 0;
  static uint8_t  seenDown   = 0;
  static uint8_t  seenUp     = 0;

  // Recover if FT3168 stops ACKing on I2C
  Wire.beginTransmission((uint8_t)FT3168_ADDR);
  if (Wire.endTransmission() != 0) {
    if (++nackCount >= 25) {
      Serial.println("[TOUCH] FT3168 NACK -> reset pulse");
      ftResetPulse();
      nackCount = 0;
      quietUntil = millis() + 400; // skip capacitive baseline recalibration
    }
    return;
  }
  nackCount = 0;
  if ((int32_t)(millis() - quietUntil) < 0) return;

  // Require 2 consecutive polls to start or end a touch to filter glitches
  uint16_t x = 0, y = 0;
  bool raw = touchReadRaw(x, y);
  seenDown = raw ? min<uint8_t>(seenDown + 1, 2) : 0;
  seenUp   = raw ? 0 : min<uint8_t>(seenUp + 1, 2);
  bool active = touching ? (seenUp < 2) : (seenDown >= 2);

  if (!active) {
    if (!touching) return;
    touching = false;
    seenDown = 0;
    seenUp = 0;
    if (screenOff) return;

    int16_t totalDx = (int16_t)curX - (int16_t)startX;
    int16_t totalDy = (int16_t)curY - (int16_t)startY;
    if (isDrag) {
      if (cb.onSwipeEnd) cb.onSwipeEnd(totalDx, totalDy);
    } else if ((millis() - startMs) < MAX_TAP_MS && cb.onTap) {
      cb.onTap((int16_t)startX, (int16_t)startY);
    }
    return;
  }

  if (!touching) {
    touching = true;
    isDrag = false;
    longFired = false;
    startX = curX = x;
    startY = curY = y;
    startMs = millis();
    if (cb.onActivity) cb.onActivity();
    return;
  }

  if (!raw) return;

  int16_t dx = (int16_t)x - (int16_t)curX;
  int16_t dy = (int16_t)y - (int16_t)curY;
  if (!isDrag && (abs((int16_t)x - (int16_t)startX) > DRAG_THRESHOLD_PX ||
                  abs((int16_t)y - (int16_t)startY) > DRAG_THRESHOLD_PX)) {
    isDrag = true;
  }

  if (!isDrag && !longFired && activeScreen == SCR_HOME &&
      (millis() - startMs) > LONG_PRESS_MS) {
    longFired = true;
    if (!screenOff && cb.onLongPress) cb.onLongPress((int16_t)startX, (int16_t)startY);
  } else if (isDrag && !screenOff && cb.onDrag) {
    cb.onDrag((int16_t)curX, (int16_t)curY, dx, dy);
  }

  curX = x;
  curY = y;
}
