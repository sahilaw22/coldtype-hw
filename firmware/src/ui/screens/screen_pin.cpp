#include "theme.h"
#include "gfx_engine.h"
#include "pin_config.h"
#include <string.h>
#include <stdio.h>

static const char *const KEY_LABELS[12] = {
  "1", "2", "3",
  "4", "5", "6",
  "7", "8", "9",
  "BS", "0", "OK"
};
static const uint8_t KEY_BS = 9;
static const uint8_t KEY_OK = 11;

static const int16_t PK_W  = 96;
static const int16_t PK_H  = 54;
static const int16_t PK_G  = 8;
static const int16_t PK_X0 = (LCD_WIDTH - (3 * PK_W + 2 * PK_G)) / 2;
static const int16_t PK_Y0 = 170;

static char    pinEntry[5]  = {0};
static uint8_t pinLen       = 0;
static int16_t pinYOffset   = 0;
static bool    pinWrongMsg  = false;
static bool    pinWasLocked = false;

static void resetPinInput() {
  pinLen = 0;
  pinWrongMsg = false;
  memset(pinEntry, 0, sizeof(pinEntry));
}

static void drawPinDots() {
  int16_t cx = LCD_WIDTH / 2;
  int16_t cy = LIST_TOP + 34 + pinYOffset;
  bool shaking = ((int32_t)(millis() - shakeUntil) < 0);
  int16_t shake = shaking ? (((millis() / 40) % 2) ? -8 : 8) : 0;

  Arduino_Canvas *c = gfxCanvas();
  for (int i = 0; i < 4; i++) {
    int16_t x = cx - 60 + i * 40 + shake;
    if (i < pinLen) {
      c->fillCircle(x, cy, 9, shaking ? C_ERROR : C_EMERALD);
    } else {
      c->drawCircle(x, cy, 9, C_BORDER_CTRL);
    }
  }
}

static void drawPinKey(uint8_t idx) {
  int16_t x = PK_X0 + (idx % 3) * (PK_W + PK_G);
  int16_t y = PK_Y0 + pinYOffset + (idx / 3) * (PK_H + PK_G);
  bool isOK = (idx == KEY_OK);

  uint16_t bg     = isOK ? C_EMERALD : C_SURFACE;
  uint16_t border = isOK ? C_EMERALD : C_BORDER;
  gfxDrawCard(x, y, PK_W, PK_H, isOK ? (PK_H / 2) : 16, bg, border);

  int16_t cx = x + PK_W / 2;
  int16_t cy = y + PK_H / 2;
  Arduino_Canvas *c = gfxCanvas();

  if (idx == KEY_BS) {
    c->fillTriangle(cx - 14, cy, cx - 4, cy - 9, cx - 4, cy + 9, C_TEXT_SOFT);
    c->fillRect(cx - 4, cy - 6, 15, 12, C_TEXT_SOFT);
    c->drawLine(cx, cy - 4, cx + 7, cy + 3, bg);
    c->drawLine(cx, cy + 3, cx + 7, cy - 4, bg);
    return;
  }

  if (isOK) {
    for (int t = 0; t < 3; t++) {
      c->drawLine(cx - 12, cy + t - 1, cx - 3, cy + 7 + t, C_BLACK);
      c->drawLine(cx - 3, cy + 7 + t, cx + 13, cy - 8 + t, C_BLACK);
    }
    return;
  }

  gfxTextCenter(cy - 11, KEY_LABELS[idx], 3, C_WHITE, cx);
}

static void verifyPin() {
  pinEntry[pinLen] = '\0';
  if (strcmp(pinEntry, settings.pin) == 0) {
    resetPinInput();
    pinRegisterSuccess();
    ledSet(0x10B981, 200);
    pushNav(SCR_HOME);
    return;
  }

  pinRegisterFail();
  pinLen = 0;
  pinWrongMsg = true;
  shakeUntil = millis() + 500;
  ledSet(0xEF4444, 350);
  drawPin();
}

void drawPin() {
  gfxClear(C_BLACK);
  gfxDrawStatusBar(true, settings.bleEnabled, btConnected, usbReady);
  gfxDrawNavBar("Enter PIN", true);

  uint32_t lockSec = pinLockRemaining();
  if (lockSec > 0) {
    pinLen = 0;
    drawPinDots();
    gfxTextCenter(LIST_TOP + 122, "Too many attempts", 2, C_WHITE);
    char waitBuf[32];
    snprintf(waitBuf, sizeof(waitBuf), "Wait %lus to retry", (unsigned long)lockSec);
    gfxTextCenter(LIST_TOP + 156, waitBuf, 2, C_ERROR);
    gfxFlush();
    return;
  }

  drawPinDots();

  if (pinFails > 0 || pinWrongMsg) {
    uint8_t left = (pinFails < 3) ? (uint8_t)(3 - pinFails) : 1;
    char msg[32];
    snprintf(msg, sizeof(msg), "Wrong PIN - %u %s left", left, (left == 1) ? "try" : "tries");
    gfxTextCenter(LIST_TOP + 62 + pinYOffset, msg, 1, (left <= 1) ? C_ERROR : C_TEXT_DIM);
  }

  for (uint8_t i = 0; i < 12; i++) {
    drawPinKey(i);
  }
  gfxFlush();
}

void pinSlideIn() {
  resetPinInput();
  if (pinLockRemaining() > 0) {
    pinYOffset = 0;
    drawPin();
    return;
  }

  static const int16_t kSlideSteps[5] = { 160, 88, 38, 12, 0 };
  for (int16_t off : kSlideSteps) {
    pinYOffset = off;
    drawPin();
  }
}

void pinTick() {
  static uint32_t lastShakeMs = 0;
  uint32_t now = millis();
  if ((int32_t)(now - shakeUntil) < 0 && now - lastShakeMs > 50) {
    lastShakeMs = now;
    drawPin();
  }

  static uint32_t lastLockMs = 0;
  bool locked = (pinLockRemaining() > 0);
  if ((locked || pinWasLocked) && now - lastLockMs > 500) {
    lastLockMs = now;
    pinWasLocked = locked;
    drawPin();
  }
}

void onTapPin(int16_t tx, int16_t ty) {
  if (gfxHitBackButton(tx, ty)) {
    resetPinInput();
    popNav();
    return;
  }

  if (pinLockRemaining() > 0) {
    drawPin();
    return;
  }

  for (uint8_t i = 0; i < 12; i++) {
    int16_t x = PK_X0 + (i % 3) * (PK_W + PK_G);
    int16_t y = PK_Y0 + (i / 3) * (PK_H + PK_G);
    if (tx < x || tx >= x + PK_W || ty < y || ty >= y + PK_H) continue;

    if (i == KEY_BS) {
      if (pinLen > 0) pinLen--;
      drawPin();
      return;
    }

    if (i == KEY_OK) {
      verifyPin();
      return;
    }

    if (pinLen < 4) {
      pinWrongMsg = false;
      pinEntry[pinLen++] = KEY_LABELS[i][0];
      if (pinLen == 4) {
        verifyPin();
        return;
      }
      drawPin();
    }
    return;
  }
}
