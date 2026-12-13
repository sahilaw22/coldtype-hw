#include "theme.h"
#include "pin_config.h"
#include "gfx_engine.h"
#include "storage/ffat_store.h"
#include <mbedtls/platform_util.h>
#include <string.h>

namespace {
constexpr int16_t kPadW  = 86;
constexpr int16_t kPadH  = 48;
constexpr int16_t kPadG  = 8;
constexpr int16_t kPadX0 = (LCD_WIDTH - (3 * kPadW + 2 * kPadG)) / 2;
constexpr int16_t kPadY0 = 174;

const char *const kKeys[12] = {
  "1", "2", "3", "4", "5", "6", "7", "8", "9", "<", "0", "OK"
};

// 0: current, 1: new, 2: confirm
uint8_t s_step     = 0;
char    s_buf[5]   = {0};
char    s_new[5]   = {0};
uint8_t s_len      = 0;
char    s_err[36]  = {0};

void clearEntry() {
  s_len = 0;
  mbedtls_platform_zeroize(s_buf, sizeof(s_buf));
}

const char *stepPrompt() {
  if (s_step == 0) return "Enter current PIN";
  if (s_step == 1) return "Enter new 4-digit PIN";
  return "Confirm new PIN";
}

void drawDots() {
  int16_t cx = LCD_WIDTH / 2;
  for (uint8_t i = 0; i < 4; i++) {
    int16_t x = cx - 42 + i * 28;
    int16_t y = 148;
    if (i < s_len) gfxCanvas()->fillCircle(x, y, 7, C_EMERALD);
    else           gfxCanvas()->drawCircle(x, y, 7, C_BORDER_CTRL);
  }
}

void submitPin() {
  if (s_len < 4) return;
  if (s_step == 0) {
    if (strcmp(s_buf, settings.pin) != 0) {
      strncpy(s_err, "Wrong current PIN", sizeof(s_err) - 1);
      s_err[sizeof(s_err) - 1] = '\0';
      ledSet(0xEF4444, 250);
      clearEntry();
      drawChangePin();
      return;
    }
    s_step = 1;
    clearEntry();
    s_err[0] = '\0';
    drawChangePin();
    return;
  }

  if (s_step == 1) {
    memcpy(s_new, s_buf, 5);
    s_step = 2;
    clearEntry();
    s_err[0] = '\0';
    drawChangePin();
    return;
  }

  if (strcmp(s_buf, s_new) != 0) {
    strncpy(s_err, "PINs did not match", sizeof(s_err) - 1);
    s_err[sizeof(s_err) - 1] = '\0';
    ledSet(0xEF4444, 250);
    s_step = 1;
    clearEntry();
    mbedtls_platform_zeroize(s_new, sizeof(s_new));
    drawChangePin();
    return;
  }

  gfxClear(C_BLACK);
  gfxDrawStatusBar(true, settings.bleEnabled, btConnected, usbReady);
  gfxTextCenter(LCD_HEIGHT / 2 - 12, "Re-encrypting vault...", 2, C_WHITE);
  gfxFlush();

  if (dbRekey(s_new)) {
    memcpy(settings.pin, s_new, 5);
    saveSettings();
    dbLoadIndex();
    ledSet(0x10B981, 250);
    changePinClear();
    popNav();
    return;
  }

  strncpy(s_err, "Re-encrypt failed", sizeof(s_err) - 1);
  s_err[sizeof(s_err) - 1] = '\0';
  ledSet(0xEF4444, 350);
  s_step = 0;
  clearEntry();
  mbedtls_platform_zeroize(s_new, sizeof(s_new));
  drawChangePin();
}
}

void changePinClear() {
  clearEntry();
  mbedtls_platform_zeroize(s_new, sizeof(s_new));
  s_step = 0;
  s_err[0] = '\0';
}

void changePinInit() {
  changePinClear();
}

void drawChangePin() {
  gfxClear(C_BLACK);
  gfxDrawStatusBar(true, settings.bleEnabled, btConnected, usbReady);
  gfxDrawNavBar("Change PIN", true);

  gfxTextCenter(102, stepPrompt(), 2, C_WHITE);
  if (s_err[0]) gfxTextCenter(124, s_err, 1, C_ERROR);
  drawDots();

  for (int i = 0; i < 12; i++) {
    int16_t x = kPadX0 + (i % 3) * (kPadW + kPadG);
    int16_t y = kPadY0 + (i / 3) * (kPadH + kPadG);
    bool isOk = (i == 11);
    uint16_t bg = isOk ? C_BTN_GREEN : C_SURFACE;
    uint16_t bd = isOk ? C_BTN_GREEN : C_BORDER;
    gfxDrawCard(x, y, kPadW, kPadH, isOk ? (kPadH / 2) : 16, bg, bd);
    gfxTextCenter(y + (kPadH - 14) / 2, kKeys[i], 2, C_WHITE, x + kPadW / 2);
  }
  gfxFlush();
}

void onTapChangePin(int16_t tx, int16_t ty) {
  if (gfxHitBackButton(tx, ty)) {
    changePinClear();
    popNav();
    return;
  }

  for (int i = 0; i < 12; i++) {
    int16_t x = kPadX0 + (i % 3) * (kPadW + kPadG);
    int16_t y = kPadY0 + (i / 3) * (kPadH + kPadG);
    if (tx < x || tx >= x + kPadW || ty < y || ty >= y + kPadH) continue;

    if (i == 9) {
      if (s_len > 0) s_buf[--s_len] = '\0';
      drawChangePin();
      return;
    }
    if (i == 11) {
      submitPin();
      return;
    }
    if (s_len < 4) {
      s_buf[s_len++] = kKeys[i][0];
      s_buf[s_len] = '\0';
      s_err[0] = '\0';
      if (s_len == 4) submitPin();
      else drawChangePin();
    }
    return;
  }
}
