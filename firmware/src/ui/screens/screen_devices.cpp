#include "theme.h"
#include "gfx_engine.h"
#include "pin_config.h"
#include "../../hid/hid_bridge.h"
#include <string.h>

static int8_t devSel = -1;

static const int16_t kRowY0 = LIST_TOP + 10;
static const int16_t kRowH = 40;
static const int16_t kRowGap = 5;
static const int16_t kBtnW = LCD_WIDTH - 2 * SAFE_PAD;
static const int16_t kBtnH = 54;
static const int16_t kBtnY1 = LIST_TOP + 120;
static const int16_t kBtnY2 = kBtnY1 + kBtnH + 12;

void devicesInit() { devSel = -1; }

// Uses cached connPeerId instead of querying NimBLE on the draw path.
static bool devIsConnected(uint8_t idx) {
  if (idx >= savedDevCount || !connPeerId[0]) return false;
  return strcasecmp(savedDevs[idx].addr, connPeerId) == 0;
}

static void drawDevList() {
  gfxDrawNavBar("Devices", true);

  if (savedDevCount == 0) {
    gfxTextCenter(LIST_TOP + 92, "No saved devices", 2, C_TEXT_DIM);
    gfxTextCenter(LIST_TOP + 132, "Accept a Bluetooth pairing prompt", 1, C_TEXT_MUTED);
    gfxTextCenter(LIST_TOP + 150, "once to trust it on reconnect.", 1, C_TEXT_MUTED);
    return;
  }

  for (uint8_t i = 0; i < savedDevCount; i++) {
    int16_t y = kRowY0 + i * (kRowH + kRowGap);
    bool conn = devIsConnected(i);
    gfxDrawCard(SAFE_PAD, y, kBtnW, kRowH, R_CARD, C_SURFACE, conn ? C_EMERALD : C_BORDER);
    gfxTextClipped(SAFE_PAD + 14, y + (kRowH - 14) / 2,
                   savedDevs[i].name, 2, C_WHITE, kBtnW - 96);
    if (conn) {
      gfxTextAt(SAFE_PAD + kBtnW - 60, y + (kRowH - 8) / 2, "LINKED", 1, C_EMERALD);
    }
  }
  gfxTextCenter(LCD_HEIGHT - 28, "Tap a device to manage trust", 1, C_TEXT_MUTED);
}

static void drawDevCard() {
  gfxDrawNavBar("Device", true);
  const SavedDevice &d = savedDevs[devSel];
  bool conn = devIsConnected(devSel);

  int16_t y = LIST_TOP + 18;
  gfxTextCenter(y, d.name, 3, C_WHITE);
  y += 34;
  gfxTextCenter(y, d.addr, 1, C_TEXT_MUTED);
  y += 22;
  const char *stateTxt = conn ? "CONNECTED" : (bleUserPaused ? "PAUSED" : "Not connected");
  gfxTextCenter(y, stateTxt, 2, conn ? C_EMERALD : C_TEXT_DIM);

  uint16_t btnFill = conn ? C_SURFACE : C_BTN_GREEN;
  uint16_t btnEdge = conn ? C_BORDER : C_BTN_GREEN;
  gfxDrawCard(SAFE_PAD, kBtnY1, kBtnW, kBtnH, kBtnH / 2, btnFill, btnEdge);
  gfxTextCenter(kBtnY1 + kBtnH / 2 - 8, conn ? "DISCONNECT" : "CONNECT", 2, C_WHITE);

  gfxDrawCard(SAFE_PAD, kBtnY2, kBtnW, kBtnH, kBtnH / 2, C_BTN_RED, C_BTN_RED);
  gfxTextCenter(kBtnY2 + kBtnH / 2 - 8, "FORGET", 2, C_WHITE);
}

void drawDevices() {
  gfxClear(C_BLACK);
  gfxDrawStatusBar(true, settings.bleEnabled, btConnected, usbReady);
  if (devSel >= 0 && devSel < (int8_t)savedDevCount) {
    drawDevCard();
  } else {
    devSel = -1;
    drawDevList();
  }
  gfxFlush();
}

void onTapDevices(int16_t tx, int16_t ty) {
  bool back = gfxHitBackButton(tx, ty);

  if (devSel >= 0) {
    if (back || devSel >= (int8_t)savedDevCount) {
      devSel = -1;
      drawDevices();
      return;
    }
    if (tx < SAFE_PAD || tx >= SAFE_PAD + kBtnW) return;

    if (ty >= kBtnY1 && ty < kBtnY1 + kBtnH) {
      if (devIsConnected((uint8_t)devSel)) {
        bleUserPaused = true;
        bleAuthorized = false;
        hidBleEnd();
        connPeerId[0] = '\0';
        connPeerOta[0] = '\0';
        btConnected = false;
        ledSet(0xEF4444, 180);
      } else {
        bleUserPaused = false;
        if (settings.bleEnabled) hidBleBegin();
        ledSet(0x10B981, 180);
      }
      drawDevices();
      return;
    }

    if (ty >= kBtnY2 && ty < kBtnY2 + kBtnH) {
      if (devIsConnected((uint8_t)devSel)) {
        hidBleDisconnectCached();
        bleAuthorized = false;
        delay(220);
      }
      devsRemove((uint8_t)devSel);
      gfxClear(C_BLACK);
      gfxDrawStatusBar(true, settings.bleEnabled, btConnected, usbReady);
      gfxTextCenter(LCD_HEIGHT / 2 - 36, "Device forgotten", 2, C_WHITE);
      gfxTextCenter(LCD_HEIGHT / 2 + 4, "Also forget 'ColdType' in your", 1, C_TEXT_DIM);
      gfxTextCenter(LCD_HEIGHT / 2 + 22, "host Bluetooth settings to re-pair.", 1, C_TEXT_DIM);
      gfxFlush();
      delay(2000);
      devSel = -1;
      drawDevices();
    }
    return;
  }

  if (back) {
    popNav();
    return;
  }

  for (uint8_t i = 0; i < savedDevCount; i++) {
    int16_t y = kRowY0 + i * (kRowH + kRowGap);
    if (ty >= y && ty < y + kRowH) {
      devSel = (int8_t)i;
      drawDevices();
      return;
    }
  }
}
