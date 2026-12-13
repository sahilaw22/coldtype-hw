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
#include "hid/hid_bridge.h"
#include "portal/wifi_portal.h"

UserSettings settings = { 140, false, true, "1234", 30, false };
bool         btConnected      = false;
bool         usbReady         = false;
bool         bleAuthorized    = false;
bool         bleUserPaused    = false;
SavedDevice  savedDevs[MAX_BLE_DEVICES];
uint8_t      savedDevCount    = 0;
char         connPeerId[18]   = {0};
char         connPeerOta[24]  = {0};
uint8_t      pinFails         = 0;
uint32_t     pinLockUntil     = 0;
uint32_t     shakeUntil       = 0;

static int         connPeerType     = 0;
static bool        connPeerBonded   = false;
static bool        connPeerCaptured = false;
uint32_t           bleBlockUntil    = 0;
static uint32_t    bleGateSnooze    = 0;
static char        bleBlockedAddr[24] = {0};

static Adafruit_NeoPixel statusLed(RGB_LED_COUNT, RGB_LED_PIN, NEO_GRB + NEO_KHZ800);
static Preferences       prefs;
static VaultHeader       s_vaultHdr;
static bool              s_vaultReady   = false;
static Screen            navStack[10]   = { SCR_LOCK };
static int8_t            navTop         = 0;
static Screen            current        = SCR_LOCK;
static bool              screenOff      = false;
uint32_t                 lastActivityMs = 0;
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
  size_t devBytes = prefs.getBytesLength("devs");
  savedDevCount = 0;
  if (devBytes > 0 && devBytes % sizeof(SavedDevice) == 0 && devBytes <= sizeof(savedDevs)) {
    prefs.getBytes("devs", savedDevs, devBytes);
    savedDevCount = (uint8_t)(devBytes / sizeof(SavedDevice));
  }
  prefs.end();

  if (settings.brightness < 20) settings.brightness = 140;
  if (pinFails >= 3) {
    // Re-arm lockout across power cycles so rebooting does not clear penalties
    pinLockUntil = millis() + pinLockDelayMs(pinFails);
  }
  hidUsbSetAndroidFix(settings.androidFix ? 1 : 0);
  hidBleSetAndroidFix(settings.androidFix ? 1 : 0);
}

void saveSettings() {
  prefs.begin("coldtype", false);
  prefs.putUChar("br", settings.brightness);
  prefs.putBool("ble", settings.bleEnabled);
  prefs.putBool("usb", settings.usbHidEnabled);
  prefs.putUChar("alock", settings.autoLockSec);
  prefs.putBool("afix", settings.androidFix);
  prefs.putString("pin", settings.pin);
  prefs.end();
}

void devsSave() {
  prefs.begin("coldtype", false);
  prefs.putBytes("devs", savedDevs, (size_t)savedDevCount * sizeof(SavedDevice));
  prefs.end();
}

int devsFind(const char *addr) {
  if (!addr || !addr[0]) return -1;
  for (uint8_t i = 0; i < savedDevCount; i++) {
    if (strcasecmp(savedDevs[i].addr, addr) == 0) return (int)i;
  }
  return -1;
}

void devsAdd(const char *addr, int type) {
  if (!addr || !addr[0] || strcmp(addr, "unknown") == 0) return;
  if (devsFind(addr) >= 0) return;
  if (savedDevCount >= MAX_BLE_DEVICES) {
    memmove(&savedDevs[0], &savedDevs[1], (MAX_BLE_DEVICES - 1) * sizeof(SavedDevice));
    savedDevCount = MAX_BLE_DEVICES - 1;
  }
  SavedDevice &d = savedDevs[savedDevCount++];
  memset(&d, 0, sizeof(d));
  strncpy(d.addr, addr, sizeof(d.addr) - 1);
  d.addrType = (uint8_t)type;
  const char *tail = strlen(addr) >= 5 ? addr + strlen(addr) - 5 : addr;
  snprintf(d.name, sizeof(d.name), "Device %s", tail);
  devsSave();
}

void devsRemove(uint8_t idx) {
  if (idx >= savedDevCount) return;
  hidBleForgetOne(savedDevs[idx].addr, savedDevs[idx].addrType);
  memmove(&savedDevs[idx], &savedDevs[idx + 1],
          (size_t)(savedDevCount - idx - 1) * sizeof(SavedDevice));
  savedDevCount--;
  devsSave();
}

static bool hidReadyBle() {
  return settings.bleEnabled && hidBleCompiled() && hidBleConnected() && bleAuthorized;
}

static bool hidReadyUsb() {
  return settings.usbHidEnabled && hidUsbCompiled() && hidUsbMounted();
}

static void showHidNotReadyModal() {
  const char *line1 = "Connect USB-C data cable or";
  const char *line2 = "pair Bluetooth host first.";
  if (settings.bleEnabled && hidBleConnected() && !bleAuthorized) {
    line1 = "Bluetooth connected, waiting";
    line2 = "for Accept approval prompt.";
  }

  gfxClear(C_BLACK);
  gfxDrawStatusBar(true, settings.bleEnabled, btConnected, usbReady);
  gfxDrawCard(SAFE_PAD, LIST_TOP + 36, LCD_WIDTH - 2 * SAFE_PAD, 156, R_MODAL, C_SURFACE, C_BORDER);
  gfxTextCenter(LIST_TOP + 62, "HID not ready", 2, C_WHITE);
  gfxTextCenter(LIST_TOP + 100, line1, 1, C_TEXT_DIM);
  gfxTextCenter(LIST_TOP + 118, line2, 1, C_TEXT_DIM);
  gfxTextCenter(LIST_TOP + 148, "Tap anywhere to dismiss", 1, C_TEXT_DIM);
  gfxFlush();

  uint16_t tx = 0, ty = 0;
  uint32_t t0 = millis();
  while ((millis() - t0) < 4000) {
    if (touchReadRaw(tx, ty)) {
      while (touchReadRaw(tx, ty)) delay(10);
      break;
    }
    delay(15);
  }
  drawAll();
}

void typeViaHID(const char *s) {
  if (!s) return;
  bool sent = false;
  if (hidReadyBle()) { hidBlePrint(s); sent = true; }
  if (hidReadyUsb()) { hidUsbPrint(s); sent = true; }
  if (sent) {
    ledSet(0x10B981, 180);
  } else {
    showHidNotReadyModal();
  }
}

void quickFillViaHID(const char *user, const char *pass) {
  bool sent = false;
  if (hidReadyBle()) { hidBleQuickFill(user, pass); sent = true; }
  if (hidReadyUsb()) { hidUsbQuickFill(user, pass); sent = true; }
  if (sent) {
    ledSet(0x10B981, 220);
  } else {
    showHidNotReadyModal();
  }
}

void returnViaHID() {
  if (hidReadyBle()) hidBleReturn();
  if (hidReadyUsb()) hidUsbReturn();
}

void bleConnectGate() {
  const int16_t bx = SAFE_PAD;
  const int16_t bw = LCD_WIDTH - 2 * SAFE_PAD;
  const int16_t bh = 54;
  const int16_t y1 = LIST_TOP + 112;
  const int16_t y2 = y1 + bh + 12;
  const int16_t y3 = y2 + bh + 12;

  gfxClear(C_BLACK);
  gfxDrawStatusBar(true, settings.bleEnabled, btConnected, usbReady);
  gfxTextCenter(STATUS_H + 16, "Bluetooth Request", 2, C_WHITE);
  gfxTextCenter(STATUS_H + 50, "Allow this device to receive typed", 1, C_TEXT_DIM);
  gfxTextCenter(STATUS_H + 66, "passwords over Bluetooth LE?", 1, C_TEXT_DIM);

  const char *addr = connPeerOta[0] ? connPeerOta : "unknown";
  char line[36];
  snprintf(line, sizeof(line), "Peer: %s", addr);
  gfxTextCenter(STATUS_H + 92, line, 1, C_EMERALD);

  gfxDrawCard(bx, y1, bw, bh, bh / 2, C_BTN_GREEN, C_BTN_GREEN);
  gfxTextCenter(y1 + bh / 2 - 8, "ACCEPT", 2, C_WHITE);

  gfxDrawCard(bx, y2, bw, bh, bh / 2, C_SURFACE, C_BORDER);
  gfxTextCenter(y2 + bh / 2 - 8, "REJECT", 2, C_WHITE);

  gfxDrawCard(bx, y3, bw, bh, bh / 2, C_BTN_RED, C_BTN_RED);
  gfxTextCenter(y3 + bh / 2 - 8, "BLOCK 5 MIN", 2, C_WHITE);
  gfxFlush();

  uint16_t tx = 0, ty = 0;
  while (touchReadRaw(tx, ty)) delay(8);

  uint32_t t0 = millis();
  int choice = 1;
  bool tapped = false;
  while ((millis() - t0) < 20000) {
    if (!hidBleConnected()) {
      uint32_t dropAt = millis();
      while (!hidBleConnected() && (millis() - dropAt) < 1800) delay(60);
      if (!hidBleConnected()) {
        choice = 1;
        break;
      }
    }
    if (touchReadRaw(tx, ty)) {
      uint16_t py = ty;
      while (touchReadRaw(tx, ty)) delay(8);
      if (py >= y1 && py < y1 + bh)      { choice = 0; tapped = true; break; }
      else if (py >= y2 && py < y2 + bh) { choice = 1; tapped = true; break; }
      else if (py >= y3 && py < y3 + bh) { choice = 2; tapped = true; break; }
    }
    delay(10);
  }

  if (tapped) lastActivityMs = millis();

  if (choice == 0) {
    bleAuthorized = true;
    ledSet(0x10B981, 220);
    char ota[24], idAddr[18];
    int idType = 0, bonded = 0;
    for (int i = 0; i < 20; i++) {
      hidBleCapturePeer(ota, sizeof(ota), idAddr, sizeof(idAddr), &idType, &bonded);
      if (bonded) break;
      delay(100);
    }
    if (bonded) {
      devsAdd(idAddr, idType);
      strncpy(connPeerId, idAddr, sizeof(connPeerId) - 1);
      connPeerId[sizeof(connPeerId) - 1] = '\0';
      connPeerBonded = true;
    }
  } else if (choice == 2) {
    bleAuthorized = false;
    bleBlockUntil = millis() + 300000UL;
    strncpy(bleBlockedAddr, connPeerOta[0] ? connPeerOta : "unknown", sizeof(bleBlockedAddr) - 1);
    bleBlockedAddr[sizeof(bleBlockedAddr) - 1] = '\0';
    hidBleDisconnectPeer();
    ledSet(0xEF4444, 220);
  } else {
    bleAuthorized = false;
    bleGateSnooze = millis() + 120000UL;
    ledSet(0xEF4444, 180);
  }

  btConnected = settings.bleEnabled && hidBleCompiled() && hidBleConnected();
  drawAll();
}

static void bleTick() {
  static uint32_t lastPollMs = 0;
  static uint32_t connRisingAt = 0;
  static bool connTuned = false;
  uint32_t now = millis();
  if ((now - lastPollMs) < 250) return;
  lastPollMs = now;

  bool newUsb = settings.usbHidEnabled && hidUsbCompiled() && hidUsbMounted();
  if (newUsb != usbReady) {
    usbReady = newUsb;
    if (!screenOff) drawAll();
  }

  if (hidBleCompiled()) {
    bool wantBle = settings.bleEnabled && !screenOff && !bleUserPaused;
    if (wantBle && !hidBleStarted()) hidBleBegin();
    if (!wantBle && hidBleStarted()) {
      hidBleEnd();
      bleAuthorized = false;
    }
  }

  bool nowConn = settings.bleEnabled && hidBleCompiled() && hidBleConnected();
  if (nowConn && !btConnected) {
    connRisingAt = now;
    connTuned = false;
  }
  if (nowConn != btConnected) {
    if (btConnected && !nowConn) {
      bleGateSnooze = now + 3000;
    }
    btConnected = nowConn;
    if (!screenOff) drawAll();
  }

  if (!nowConn) {
    bleAuthorized = false;
    hidBleSettleReset();
    connPeerId[0] = '\0';
    connPeerOta[0] = '\0';
    connPeerBonded = false;
    connPeerType = 0;
    connPeerCaptured = false;
    connTuned = false;
    return;
  }

  if (!connPeerBonded && (now - connRisingAt) < 8000) {
    char ota[24], idAddr[18];
    int idType = 0, bonded = 0;
    if (hidBleCapturePeer(ota, sizeof(ota), idAddr, sizeof(idAddr), &idType, &bonded)) {
      strncpy(connPeerOta, ota, sizeof(connPeerOta) - 1);
      connPeerOta[sizeof(connPeerOta) - 1] = '\0';
      strncpy(connPeerId, idAddr, sizeof(connPeerId) - 1);
      connPeerId[sizeof(connPeerId) - 1] = '\0';
      connPeerType = idType;
      connPeerBonded = (bonded != 0);
      connPeerCaptured = true;
      if (!connTuned) {
        hidBleTuneCached();
        connTuned = true;
      }
    }
  }

  bool stable = (now - connRisingAt) > 900;
  if (stable && !bleAuthorized && connPeerBonded && connPeerId[0] && devsFind(connPeerId) >= 0) {
    bleAuthorized = true;
    ledSet(0x10B981, 180);
    if (!screenOff) drawAll();
    return;
  }

  if (!connPeerBonded && (now - connRisingAt) > 20000UL) {
    hidBleDisconnectCached();
    return;
  }

  bool identified = connPeerCaptured && (connPeerBonded || (now - connRisingAt) > 8000);
  bool unlocked = (current != SCR_LOCK && current != SCR_PIN);
  if (stable && identified && !bleAuthorized && unlocked && !screenOff && now >= bleGateSnooze) {
    if (now < bleBlockUntil && bleBlockedAddr[0] &&
        connPeerOta[0] && strcmp(connPeerOta, bleBlockedAddr) == 0) {
      hidBleDisconnectCached();
    } else {
      bleConnectGate();
    }
  }
}

void kbSubmit() {
  if (current == SCR_LIST)     listCloseSearch();
  else if (current == SCR_ADD) addNextField();
}

void drawAll() {
  switch (current) {
    case SCR_LOCK:       drawLock();      break;
    case SCR_PIN:        drawPin();       break;
    case SCR_HOME:       drawHome();      break;
    case SCR_LIST:       drawList();      break;
    case SCR_DETAIL:     drawDetail();    break;
    case SCR_GENERATOR:  drawGenerator(); break;
    case SCR_ADD:        drawAdd();       break;
    case SCR_SETTINGS:   drawSettings();  break;
    case SCR_CHANGE_PIN: drawChangePin(); break;
    case SCR_DEVICES:    drawDevices();   break;
    case SCR_WIFI:       drawWifi();      break;
    default:             drawLock();      break;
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
  if (s == SCR_DEVICES) devicesInit();
  drawAll();
}

void popNav() {
  if (navTop > 0) {
    current = navStack[--navTop];
    drawAll();
  }
}

void popToLock() {
  wifiPortalStop();
  homeExitReorder();
  detailClear();
  addClear();
  generatorClear();
  changePinClear();
  settingsInit();
  listReset();
  dbClearIndex();
  aesVaultLock();
  resetNav(SCR_LOCK);
}

static void dispatchTap(int16_t tx, int16_t ty) {
  if (screenOff) return;
  switch (current) {
    case SCR_LOCK:       onTapLock(tx, ty);      break;
    case SCR_PIN:        onTapPin(tx, ty);       break;
    case SCR_HOME:       onTapHome(tx, ty);      break;
    case SCR_LIST:       onTapList(tx, ty);      break;
    case SCR_DETAIL:     onTapDetail(tx, ty);    break;
    case SCR_GENERATOR:  onTapGenerator(tx, ty); break;
    case SCR_ADD:        onTapAdd(tx, ty);       break;
    case SCR_SETTINGS:   onTapSettings(tx, ty);  break;
    case SCR_CHANGE_PIN: onTapChangePin(tx, ty); break;
    case SCR_DEVICES:    onTapDevices(tx, ty);   break;
    case SCR_WIFI:       onTapWifi(tx, ty);      break;
    default: break;
  }
}

static void dispatchDrag(int16_t cx, int16_t cy, int16_t dx, int16_t dy) {
  (void)dx;
  if (screenOff) return;
  if (current == SCR_HOME)                             homeDrag(cx, cy);
  else if (current == SCR_LIST && !listIsSearchOpen()) listScroll(-dy);
  else if (current == SCR_SETTINGS)                    settingsScroll(-dy);
}

static void dispatchSwipeEnd(int16_t totalDx, int16_t totalDy) {
  (void)totalDx;
  if (screenOff) return;
  if (current == SCR_LOCK && totalDy < -50) { pushNav(SCR_PIN); return; }
  if (current == SCR_PIN  && totalDy > 60)  { popNav(); return; }
  if (current == SCR_HOME)                  { homeRelease(); return; }
  if (current == SCR_LIST && !listIsSearchOpen()) {
    listVelocity = -(float)totalDy * 0.06f;
  }
}

static void dispatchLongPress(int16_t tx, int16_t ty) {
  if (screenOff) return;
  if (current == SCR_HOME) homeLongPress(tx, ty);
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
  if (hidBleCompiled() && hidBleStarted()) {
    hidBleEnd();
    bleAuthorized = false;
    btConnected = false;
  }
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
  homeLoadOrder();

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

  if (settings.usbHidEnabled && hidUsbCompiled()) {
    hidUsbBegin();
    usbReady = (hidUsbMounted() != 0);
  }
  if (settings.bleEnabled && hidBleCompiled()) {
    hidBleBegin();
  }

  lastActivityMs = millis();
  drawAll();
}

void loop() {
  uint32_t now = millis();
  if (current == SCR_PIN) pinTick();
  bleTick();
  if (wifiPortalLoop() && current == SCR_WIFI && !screenOff) drawWifi();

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
    static const TouchCallbacks kTouchCb = {
      dispatchTap, dispatchDrag, dispatchSwipeEnd, dispatchLongPress, onTouchActivity
    };
    touchPoll(current, screenOff, kTouchCb);
    if (current == SCR_LIST && !screenOff) listTickInertia();
  }

  if (settings.autoLockSec > 0 && !screenOff &&
      current != SCR_LOCK && current != SCR_PIN &&
      (now - lastActivityMs) > (uint32_t)settings.autoLockSec * 1000UL) {
    popToLock();
  }

  delay(1);
}
