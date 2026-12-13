#include "theme.h"
#include "pin_config.h"
#include "gfx_engine.h"
#include "keyboard.h"
#include "hid/hid_bridge.h"
#include "../../portal/wifi_portal.h"
#include "crypto/aes_vault.h"
#include "storage/ffat_store.h"
#include <FFat.h>
#include <Preferences.h>
#include <mbedtls/platform_util.h>
#include <string.h>

namespace {
constexpr int16_t kRowH    = 50;
constexpr int16_t kRowStep = 58;
constexpr int16_t kTopY    = LIST_TOP + 8;
constexpr int16_t kBotY    = LCD_HEIGHT - 22;
constexpr int16_t kViewH   = kBotY - kTopY;
constexpr int16_t kRowW    = LCD_WIDTH - 2 * SAFE_PAD;
constexpr uint8_t kNumRows = 12;

enum SetView : uint8_t {
  VIEW_LIST = 0,
  VIEW_ABOUT,
  VIEW_HID_TEST,
  VIEW_RESET_PIN,
  VIEW_RESET_CONFIRM
};

SetView s_view      = VIEW_LIST;
int32_t s_scrollY   = 0;
char    s_pinBuf[5] = {0};
uint8_t s_pinLen    = 0;
bool    s_pinBad    = false;

constexpr int16_t kPadW  = 86;
constexpr int16_t kPadH  = 48;
constexpr int16_t kPadG  = 8;
constexpr int16_t kPadX0 = (LCD_WIDTH - (3 * kPadW + 2 * kPadG)) / 2;
constexpr int16_t kPadY0 = 174;

const char *const kResetKeys[12] = {
  "1", "2", "3", "4", "5", "6", "7", "8", "9", "<", "0", ""
};

int32_t maxScroll() {
  int32_t total = (int32_t)kNumRows * kRowStep - 8;
  return (total > kViewH) ? (total - kViewH) : 0;
}

void drawRowToggle(int16_t y, const char *label, bool on) {
  gfxDrawCard(SAFE_PAD, y, kRowW, kRowH, R_CARD, C_SURFACE, C_BORDER);
  gfxTextAt(SAFE_PAD + 16, y + 17, label, 2, C_WHITE);
  gfxDrawCard(LCD_WIDTH - SAFE_PAD - 64, y + 11, 52, 28, 14,
              on ? C_BTN_GREEN : C_BLACK, on ? C_BTN_GREEN : C_BORDER);
  gfxTextCenter(y + 18, on ? "ON" : "OFF", 1, on ? C_WHITE : C_TEXT_DIM,
                LCD_WIDTH - SAFE_PAD - 38);
}

void drawRowVal(int16_t y, const char *label, const char *val, bool danger = false) {
  gfxDrawCard(SAFE_PAD, y, kRowW, kRowH, R_CARD, C_SURFACE, danger ? C_BTN_RED : C_BORDER);
  gfxTextAt(SAFE_PAD + 16, y + 17, label, 2, danger ? C_ERROR : C_WHITE);
  if (val && val[0]) {
    int16_t vw = (int16_t)strlen(val) * 6;
    gfxTextAt(LCD_WIDTH - SAFE_PAD - 16 - vw, y + 21, val, 1, C_TEXT_DIM);
  }
}

void drawAboutView() {
  gfxDrawNavBar("Device Info", true);
  gfxDrawCard(SAFE_PAD, LIST_TOP + 20, kRowW, 214, R_MODAL, C_SURFACE, C_BORDER);
  gfxTextAt(SAFE_PAD + 18, LIST_TOP + 42, "ESP32-S3-R8 Vault", 2, C_WHITE);

  char line[48];
  snprintf(line, sizeof(line), "Vault: %u / %u entries", (unsigned)dbCount(), (unsigned)MAX_PASSWORDS);
  gfxTextAt(SAFE_PAD + 18, LIST_TOP + 82, line, 1, C_TEXT_DIM);
  snprintf(line, sizeof(line), "PSRAM free: %lu KB", (unsigned long)(ESP.getFreePsram() / 1024UL));
  gfxTextAt(SAFE_PAD + 18, LIST_TOP + 108, line, 1, C_TEXT_DIM);
  snprintf(line, sizeof(line), "FFat free: %lu KB", (unsigned long)(FFat.freeBytes() / 1024UL));
  gfxTextAt(SAFE_PAD + 18, LIST_TOP + 134, line, 1, C_TEXT_DIM);
  gfxTextAt(SAFE_PAD + 18, LIST_TOP + 168, "PBKDF2-SHA256 + AES-256-GCM", 1, C_EMERALD);
  gfxTextCenter(LCD_HEIGHT - 56, "Tap anywhere to return", 1, C_TEXT_DIM);
}

void drawHidTestView() {
  gfxDrawNavBar("HID Test", true);
  bool usbOk = settings.usbHidEnabled && hidUsbCompiled() && hidUsbMounted();
  bool bleOk = settings.bleEnabled && hidBleCompiled() && hidBleConnected() && bleAuthorized;

  gfxDrawCard(SAFE_PAD, LIST_TOP + 20, kRowW, 176, R_MODAL, C_SURFACE, C_BORDER);
  char l1[40], l2[40];
  snprintf(l1, sizeof(l1), "USB-C HID: %s", usbOk ? "READY" : "NOT MOUNTED");
  snprintf(l2, sizeof(l2), "BLE HID:   %s", bleOk ? "READY" : "NOT LINKED");
  gfxTextAt(SAFE_PAD + 18, LIST_TOP + 48, l1, 2, usbOk ? C_EMERALD : C_TEXT_DIM);
  gfxTextAt(SAFE_PAD + 18, LIST_TOP + 88, l2, 2, bleOk ? C_EMERALD : C_TEXT_DIM);
  gfxTextAt(SAFE_PAD + 18, LIST_TOP + 138, "Focus a text box on host first.", 1, C_TEXT_DIM);

  gfxDrawCard(SAFE_PAD, LIST_TOP + 218, kRowW, 52, 26, C_BTN_GREEN, C_BTN_GREEN);
  gfxTextCenter(LIST_TOP + 236, "Send Test String", 2, C_WHITE);
}

void drawResetPinView() {
  gfxDrawNavBar("Verify PIN", true);
  gfxTextCenter(104, "Enter PIN to erase device", 2, C_WHITE);
  if (s_pinBad) gfxTextCenter(126, "Wrong PIN", 1, C_ERROR);

  for (uint8_t i = 0; i < 4; i++) {
    int16_t x = LCD_WIDTH / 2 - 42 + i * 28;
    if (i < s_pinLen) gfxCanvas()->fillCircle(x, 152, 7, C_EMERALD);
    else              gfxCanvas()->drawCircle(x, 152, 7, C_BORDER_CTRL);
  }

  for (int i = 0; i < 12; i++) {
    if (i == 11) continue;
    int16_t x = kPadX0 + (i % 3) * (kPadW + kPadG);
    int16_t y = kPadY0 + (i / 3) * (kPadH + kPadG);
    gfxDrawCard(x, y, kPadW, kPadH, 16, C_SURFACE, C_BORDER);
    gfxTextCenter(y + 18, kResetKeys[i], 2, C_WHITE, x + kPadW / 2);
  }
}

void drawResetConfirmView() {
  gfxDrawNavBar("Factory Reset", true);
  gfxDrawCard(SAFE_PAD, LIST_TOP + 26, kRowW, 176, R_MODAL, C_SURFACE, C_BTN_RED);
  gfxTextCenter(LIST_TOP + 58, "Erase all passwords?", 2, C_WHITE);
  gfxTextCenter(LIST_TOP + 100, "Formats FFat & wipes NVS.", 1, C_TEXT_DIM);
  gfxTextCenter(LIST_TOP + 124, "This cannot be undone.", 1, C_TEXT_DIM);

  int16_t halfW = (kRowW - 12) / 2;
  int16_t by = LIST_TOP + 226;
  gfxDrawCard(SAFE_PAD, by, halfW, 50, 25, C_SURFACE, C_BORDER);
  gfxTextCenter(by + 17, "Cancel", 2, C_WHITE, SAFE_PAD + halfW / 2);

  int16_t rx = SAFE_PAD + halfW + 12;
  gfxDrawCard(rx, by, halfW, 50, 25, C_BTN_RED, C_BTN_RED);
  gfxTextCenter(by + 17, "Erase", 2, C_WHITE, rx + halfW / 2);
}

void wipeDevice() {
  detailClear();
  addClear();
  generatorClear();
  changePinClear();
  kbClear();
  mbedtls_platform_zeroize(settings.pin, sizeof(settings.pin));
  dbClearIndex();
  aesVaultLock();
  FFat.end();
  FFat.format();
  Preferences p;
  p.begin("coldtype", false);
  p.clear();
  p.end();

  gfxClear(C_BLACK);
  gfxTextCenter(LCD_HEIGHT / 2 - 12, "Reset complete...", 2, C_WHITE);
  gfxFlush();
  delay(800);
  ESP.restart();
}
}

void settingsInit() {
  s_view = VIEW_LIST;
  s_scrollY = 0;
  mbedtls_platform_zeroize(s_pinBuf, sizeof(s_pinBuf));
  s_pinLen = 0;
  s_pinBad = false;
}

void settingsScroll(int16_t dy) {
  if (s_view != VIEW_LIST) return;
  int32_t mx = maxScroll();
  int32_t next = s_scrollY + dy;
  if (next < 0) next = 0;
  if (next > mx) next = mx;
  if (next != s_scrollY) {
    s_scrollY = next;
    drawSettings();
  }
}

void drawSettings() {
  gfxClear(C_BLACK);
  gfxDrawStatusBar(true, settings.bleEnabled, btConnected, usbReady);

  if (s_view == VIEW_ABOUT)         { drawAboutView();        gfxFlush(); return; }
  if (s_view == VIEW_HID_TEST)      { drawHidTestView();      gfxFlush(); return; }
  if (s_view == VIEW_RESET_PIN)     { drawResetPinView();     gfxFlush(); return; }
  if (s_view == VIEW_RESET_CONFIRM) { drawResetConfirmView(); gfxFlush(); return; }

  gfxDrawNavBar("Settings", true);

  char devTxt[20], lockTxt[16];
  snprintf(devTxt, sizeof(devTxt), "%u saved >", (unsigned)savedDevCount);
  if (settings.autoLockSec == 0)       snprintf(lockTxt, sizeof(lockTxt), "Off");
  else if (settings.autoLockSec < 60)  snprintf(lockTxt, sizeof(lockTxt), "%us", settings.autoLockSec);
  else                                 snprintf(lockTxt, sizeof(lockTxt), "%um", settings.autoLockSec / 60);

  for (uint8_t i = 0; i < kNumRows; i++) {
    int16_t y = (int16_t)(kTopY + i * kRowStep - s_scrollY);
    if (y >= kBotY) break;
    if (y + kRowH <= kTopY) continue;

    switch (i) {
      case 0: drawRowToggle(y, "Bluetooth HID", settings.bleEnabled); break;
      case 1: drawRowVal(y, "Paired Devices", devTxt); break;
      case 2: drawRowToggle(y, "USB-C HID", settings.usbHidEnabled); break;
      case 3: drawRowToggle(y, "Android @ Fix", settings.androidFix); break;
      case 4: drawRowVal(y, "Auto-Lock", lockTxt); break;
      case 5: {
        gfxDrawCard(SAFE_PAD, y, kRowW, kRowH, R_CARD, C_SURFACE, C_BORDER);
        gfxTextAt(SAFE_PAD + 14, y + 17, "Brightness", 2, C_WHITE);
        int16_t bx = SAFE_PAD + 166;
        int16_t bw = kRowW - 182;
        int16_t fillW = (int16_t)(((int32_t)(settings.brightness - 20) * bw) / 230);
        if (fillW < 8) fillW = 8;
        if (fillW > bw) fillW = bw;
        gfxCanvas()->fillRoundRect(bx, y + 21, bw, 8, 4, C_BLACK);
        gfxCanvas()->fillRoundRect(bx, y + 21, fillW, 8, 4, C_EMERALD);
        break;
      }
      case 6:  drawRowVal(y, "Change PIN", ">"); break;
      case 7:  drawRowVal(y, "Test HID Typing", ">"); break;
      case 8:  drawRowVal(y, "Wi-Fi Import", ">"); break;
      case 9:  drawRowVal(y, "Device Info", ">"); break;
      case 10: drawRowVal(y, "Lock Vault", ">"); break;
      case 11: drawRowVal(y, "Factory Reset", nullptr, true); break;
      default: break;
    }
  }
  gfxFlush();
}

void onTapSettings(int16_t tx, int16_t ty) {
  if (s_view == VIEW_ABOUT) {
    s_view = VIEW_LIST;
    drawSettings();
    return;
  }

  if (gfxHitBackButton(tx, ty)) {
    if (s_view != VIEW_LIST) {
      settingsInit();
      drawSettings();
    } else {
      popNav();
    }
    return;
  }

  if (s_view == VIEW_HID_TEST) {
    if (ty >= LIST_TOP + 218 && ty < LIST_TOP + 270 &&
        tx >= SAFE_PAD && tx < SAFE_PAD + kRowW) {
      typeViaHID("ColdType HID ready\n");
    }
    return;
  }

  if (s_view == VIEW_RESET_PIN) {
    for (int i = 0; i < 11; i++) {
      int16_t x = kPadX0 + (i % 3) * (kPadW + kPadG);
      int16_t y = kPadY0 + (i / 3) * (kPadH + kPadG);
      if (tx < x || tx >= x + kPadW || ty < y || ty >= y + kPadH) continue;
      if (i == 9) {
        if (s_pinLen > 0) s_pinBuf[--s_pinLen] = '\0';
        drawSettings();
      } else if (s_pinLen < 4) {
        s_pinBuf[s_pinLen++] = kResetKeys[i][0];
        s_pinBuf[s_pinLen] = '\0';
        s_pinBad = false;
        if (s_pinLen == 4) {
          if (strcmp(s_pinBuf, settings.pin) == 0) {
            mbedtls_platform_zeroize(s_pinBuf, sizeof(s_pinBuf));
            s_pinLen = 0;
            s_view = VIEW_RESET_CONFIRM;
          } else {
            s_pinBad = true;
            s_pinLen = 0;
            mbedtls_platform_zeroize(s_pinBuf, sizeof(s_pinBuf));
            ledSet(0xEF4444, 250);
          }
        }
        drawSettings();
      }
      return;
    }
    return;
  }

  if (s_view == VIEW_RESET_CONFIRM) {
    int16_t halfW = (kRowW - 12) / 2;
    int16_t by = LIST_TOP + 226;
    if (ty >= by && ty < by + 50) {
      if (tx >= SAFE_PAD && tx < SAFE_PAD + halfW) {
        s_view = VIEW_LIST;
        drawSettings();
      } else if (tx >= SAFE_PAD + halfW + 12 && tx < SAFE_PAD + kRowW) {
        wipeDevice();
      }
    }
    return;
  }

  if (ty < kTopY || ty >= kBotY || tx < SAFE_PAD || tx >= SAFE_PAD + kRowW) return;
  int32_t row = ((int32_t)(ty - kTopY) + s_scrollY) / kRowStep;
  int32_t off = ((int32_t)(ty - kTopY) + s_scrollY) % kRowStep;
  if (row < 0 || row >= kNumRows || off >= kRowH) return;

  switch (row) {
    case 0:
      settings.bleEnabled = !settings.bleEnabled;
      bleBlockUntil = 0;
      bleUserPaused = false;
      saveSettings();
      if (settings.bleEnabled) {
        hidBleBegin();
      } else {
        bleAuthorized = false;
        btConnected = false;
        hidBleEnd();
      }
      drawSettings();
      break;
    case 1:
      pushNav(SCR_DEVICES);
      break;
    case 2:
      settings.usbHidEnabled = !settings.usbHidEnabled;
      saveSettings();
      drawSettings();
      break;
    case 3:
      settings.androidFix = !settings.androidFix;
      hidBleSetAndroidFix(settings.androidFix ? 1 : 0);
      hidUsbSetAndroidFix(settings.androidFix ? 1 : 0);
      saveSettings();
      drawSettings();
      break;
    case 4: {
      uint8_t c = settings.autoLockSec;
      settings.autoLockSec = (c == 0) ? 15 : (c == 15) ? 30 : (c == 30) ? 60 : (c == 60) ? 120 : 0;
      saveSettings();
      lastActivityMs = millis();
      drawSettings();
      break;
    }
    case 5: {
      int16_t bx = SAFE_PAD + 166;
      int16_t bw = kRowW - 182;
      if (tx >= bx && tx <= bx + bw) {
        uint8_t v = (uint8_t)(20 + ((int32_t)(tx - bx) * 230) / bw);
        settings.brightness = v;
        gfxSetBrightness(v);
        saveSettings();
        drawSettings();
      }
      break;
    }
    case 6:
      changePinInit();
      pushNav(SCR_CHANGE_PIN);
      break;
    case 7:
      s_view = VIEW_HID_TEST;
      drawSettings();
      break;
    case 8:
      wifiPortalStart();
      pushNav(SCR_WIFI);
      break;
    case 9:
      s_view = VIEW_ABOUT;
      drawSettings();
      break;
    case 10:
      popToLock();
      break;
    case 11:
      s_pinLen = 0;
      mbedtls_platform_zeroize(s_pinBuf, sizeof(s_pinBuf));
      s_pinBad = false;
      s_view = VIEW_RESET_PIN;
      drawSettings();
      break;
    default: break;
  }
}
