/*
 * ColdType firmware entry point
 * Display/touch bring-up, encrypted vault lifecycle, navigation stack, and main loop.
 */

#include <Arduino.h>
#include <Adafruit_NeoPixel.h>
#include <Preferences.h>
#include <stdio.h>
#include "pin_config.h"
#include "theme.h"
#include "gfx_engine.h"
#include "touch_sm.h"
#include "vault_types.h"
#include "crypto/aes_vault.h"
#include "storage/ffat_store.h"

UserSettings settings = { 140, false, true, "1234", 30, false };
bool         btConnected  = false;
bool         usbReady     = false;
uint8_t      pinFails     = 0;
uint32_t     pinLockUntil = 0;
uint32_t     shakeUntil   = 0;

static Adafruit_NeoPixel statusLed(RGB_LED_COUNT, RGB_LED_PIN, NEO_GRB + NEO_KHZ800);
static Preferences       prefs;
static VaultHeader       s_vaultHdr;
static bool              s_vaultReady   = false;
static Screen            navStack[10]   = { SCR_LOCK };
static int8_t            navTop         = 0;
static Screen            current        = SCR_LOCK;
static bool              screenOff      = false;
static uint32_t          lastActivityMs = 0;
static uint32_t          ledClearAt     = 0;

static void ledClear() {
  statusLed.clear();
  statusLed.show();
  ledClearAt = 0;
}

void ledSet(uint32_t rgb, uint32_t ms) {
  statusLed.setBrightness(32);
  statusLed.setPixelColor(0, (rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF);
  statusLed.show();
  ledClearAt = millis() + ms;
}

static uint32_t pinLockDelayMs(uint8_t fails) {
  if (fails < 3) return 0;
  static const uint32_t kDelaysMs[4] = { 30000UL, 60000UL, 120000UL, 300000UL };
  uint8_t idx = (fails - 3 < 3) ? (fails - 3) : 3;
  return kDelaysMs[idx];
}

static void savePinFails(uint8_t fails) {
  prefs.begin("coldtype", false);
  prefs.putUChar("pinf", fails);
  prefs.end();
}

void pinRegisterFail() {
  if (pinFails < 200) pinFails++;
  savePinFails(pinFails);
  uint32_t d = pinLockDelayMs(pinFails);
  pinLockUntil = d ? (millis() + d) : 0;
}

void pinRegisterSuccess() {
  pinFails = 0;
  pinLockUntil = 0;
  savePinFails(0);
}

uint32_t pinLockRemaining() {
  if (pinLockUntil == 0) return 0;
  int32_t rem = (int32_t)(pinLockUntil - millis());
  return (rem > 0) ? (uint32_t)((rem + 999) / 1000) : 0;
}

static void loadSettings() {
  prefs.begin("coldtype", true);
  settings.brightness    = prefs.getUChar("br", 140);
  settings.bleEnabled    = prefs.getBool("ble", false);
  settings.usbHidEnabled = prefs.getBool("usb", true);
  settings.autoLockSec   = prefs.getUChar("alock", 30);
  settings.androidFix    = prefs.getBool("afix", false);
  pinFails               = prefs.getUChar("pinf", 0);
  if (prefs.getString("pin", settings.pin, sizeof(settings.pin)) == 0) {
    memcpy(settings.pin, "1234", 5);
  }
  prefs.end();

  if (settings.brightness < 20) settings.brightness = 140;
  if (pinFails >= 3) {
    // Re-arm lockout across power cycles so rebooting does not clear penalties
    pinLockUntil = millis() + pinLockDelayMs(pinFails);
  }
}

static void drawUnlockedPlaceholder() {
  gfxClear(C_BLACK);
  gfxDrawStatusBar(true, settings.bleEnabled, btConnected, usbReady);
  gfxDrawNavBar("Vault", false, "Lock");
  gfxDrawCard(SAFE_PAD, LIST_TOP + 24, LCD_WIDTH - 2 * SAFE_PAD, 120, 14);
  if (!s_vaultReady || !aesVaultIsUnlocked()) {
    gfxTextAt(SAFE_PAD + 16, LIST_TOP + 46, "Vault error", 2, C_ERROR);
    gfxTextAt(SAFE_PAD + 16, LIST_TOP + 80, "Check FFat or OPI PSRAM.", 1, C_TEXT_DIM);
  } else {
    char msg[40];
    snprintf(msg, sizeof(msg), "%u AES-256 entries ready", (unsigned)dbCount());
    gfxTextAt(SAFE_PAD + 16, LIST_TOP + 46, "Vault unlocked", 2, C_WHITE);
    gfxTextAt(SAFE_PAD + 16, LIST_TOP + 80, msg, 1, C_TEXT_DIM);
  }
  gfxTextAt(SAFE_PAD + 16, LIST_TOP + 100, "Tap Lock or press SW2 to wipe key.", 1, C_TEXT_MUTED);
  gfxFlush();
}

static void onTapUnlockedPlaceholder(int16_t tx, int16_t ty) {
  if (tx >= LCD_WIDTH - SAFE_PAD - 44 && ty >= STATUS_H && ty < STATUS_H + NAV_H) {
    popToLock();
  }
}

void drawAll() {
  switch (current) {
    case SCR_LOCK: drawLock(); break;
    case SCR_PIN:  drawPin();  break;
    case SCR_HOME: drawUnlockedPlaceholder(); break;
    default:       drawLock(); break;
  }
}

static void resetNav(Screen root) {
  navTop = 0;
  navStack[0] = root;
  current = root;
  drawAll();
}

void pushNav(Screen s) {
  if (s == SCR_HOME) {
    // Reload header so salt stays current after PIN re-keying
    if (s_vaultReady && dbLoadOrCreateHeader(s_vaultHdr) &&
        aesVaultUnlock(settings.pin, s_vaultHdr.salt, s_vaultHdr.kdfIters)) {
      dbLoadIndex();
    }
    resetNav(SCR_HOME);
    return;
  }
  if (current == s) return;
  if (navTop < 9) navStack[++navTop] = s;
  current = s;
  if (s == SCR_PIN) {
    pinSlideIn();
    return;
  }
  drawAll();
}

void popNav() {
  if (navTop > 0) {
    current = navStack[--navTop];
    drawAll();
  }
}

void popToLock() {
  dbClearIndex();
  aesVaultLock();
  resetNav(SCR_LOCK);
}

static void dispatchTap(int16_t tx, int16_t ty) {
  if (screenOff) return;
  switch (current) {
    case SCR_LOCK: onTapLock(tx, ty); break;
    case SCR_PIN:  onTapPin(tx, ty);  break;
    case SCR_HOME: onTapUnlockedPlaceholder(tx, ty); break;
    default: break;
  }
}

static void onTouchActivity() { lastActivityMs = millis(); }

static void toggleScreenPower() {
  if (screenOff) {
    gfxSetBrightness(settings.brightness);
    screenOff = false;
    lastActivityMs = millis();
    return;
  }
  popToLock();
  ledClear();
  gfxSetBrightness(0);
  screenOff = true;
}

void setup() {
  Serial.begin(115200);
  // Bounded wait for native USB-CDC so battery-only boots never stall
  for (uint32_t t = millis(); !Serial && (millis() - t) < 1500; ) delay(10);

  Serial.println("\n[ColdType] booting...");
  Serial.printf("Flash: %lu MB | PSRAM: %lu bytes\n",
                (unsigned long)(ESP.getFlashChipSize() / (1024UL * 1024UL)),
                (unsigned long)ESP.getPsramSize());

  statusLed.begin();
  ledClear();

  pinMode(USER_BTN_PIN, INPUT_PULLUP);
  loadSettings();

  if (!gfxInit()) {
    Serial.println("[GFX] canvas init failed (check OPI PSRAM)");
    while (1) delay(1000);
  }
  gfxSetBrightness(settings.brightness);

  touchInit();

  s_vaultReady = dbInit() && dbLoadOrCreateHeader(s_vaultHdr);
  Serial.printf("[VAULT] %s (index %u KB PSRAM)\n",
                s_vaultReady ? "ready" : "init failed",
                (unsigned)((MAX_PASSWORDS * sizeof(ListItem)) / 1024UL));

  lastActivityMs = millis();
  drawAll();
}

void loop() {
  uint32_t now = millis();
  if (current == SCR_PIN) pinTick();

  static bool btnLast = HIGH;
  static uint32_t btnEdgeMs = 0;
  bool btnNow = digitalRead(USER_BTN_PIN);
  if (btnLast == HIGH && btnNow == LOW && (now - btnEdgeMs) > 50) {
    btnEdgeMs = now;
    toggleScreenPower();
  }
  btnLast = btnNow;

  if (ledClearAt && (int32_t)(now - ledClearAt) >= 0) ledClear();

  static uint32_t lastTouchMs = 0;
  if (now - lastTouchMs >= 16) {
    lastTouchMs = now;
    static const TouchCallbacks kTouchCb = { dispatchTap, nullptr, nullptr, nullptr, onTouchActivity };
    touchPoll(current, screenOff, kTouchCb);
  }

  if (settings.autoLockSec > 0 && !screenOff &&
      current != SCR_LOCK && current != SCR_PIN &&
      (now - lastActivityMs) > (uint32_t)settings.autoLockSec * 1000UL) {
    popToLock();
  }

  delay(1);
}
