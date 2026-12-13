#include "theme.h"
#include "pin_config.h"
#include "gfx_engine.h"
#include "../../portal/wifi_portal.h"

namespace {
constexpr int16_t kCardW = LCD_WIDTH - 2 * SAFE_PAD;
constexpr int16_t kCardY = LIST_TOP + 14;
constexpr int16_t kCardH = 246;
constexpr int16_t kBtnW  = 280;
constexpr int16_t kBtnX  = (LCD_WIDTH - kBtnW) / 2;
constexpr int16_t kBtnY  = kCardY + kCardH + 20;
constexpr int16_t kBtnH  = 50;
}

void drawWifi() {
  gfxClear(C_BLACK);
  gfxDrawStatusBar(true, settings.bleEnabled, btConnected, usbReady);
  gfxDrawNavBar("Wi-Fi Portal", true);

  if (!wifiPortalActive()) {
    gfxDrawCard(SAFE_PAD, LIST_TOP + 40, kCardW, 136, R_MODAL, C_SURFACE, C_BORDER);
    gfxTextCenter(LIST_TOP + 78, "Wi-Fi portal is off", 2, C_WHITE);
    gfxTextCenter(LIST_TOP + 114, "Go back or open from Settings", 1, C_TEXT_DIM);
    gfxFlush();
    return;
  }

  gfxDrawCard(SAFE_PAD, kCardY, kCardW, kCardH, R_CARD, C_SURFACE, C_BORDER);

  int16_t rx = SAFE_PAD + 18;
  int16_t rw = kCardW - 36;

  gfxTextAt(rx, kCardY + 18, "WI-FI", 1, C_TEXT_DIM);
  gfxTextAt(rx, kCardY + 38, wifiPortalSsid(), 2, C_WHITE);
  gfxCanvas()->drawFastHLine(rx, kCardY + 74, rw, C_DIVIDER);

  gfxTextAt(rx, kCardY + 88, "PASSWORD", 1, C_TEXT_DIM);
  gfxTextAt(rx, kCardY + 108, wifiPortalPass(), 2, C_WHITE);
  gfxCanvas()->drawFastHLine(rx, kCardY + 144, rw, C_DIVIDER);

  gfxTextAt(rx, kCardY + 158, "CODE", 1, C_TEXT_DIM);
  gfxTextAt(rx, kCardY + 178, wifiPortalCode(), 3, C_EMERALD);

  char ipBuf[24], meta[48];
  wifiPortalIp(ipBuf, sizeof(ipBuf));
  snprintf(meta, sizeof(meta), "http://%s - %d imported", ipBuf, wifiPortalImportedCount());
  gfxTextAt(rx, kCardY + 216, meta, 1, C_TEXT_DIM);

  gfxDrawCard(kBtnX, kBtnY, kBtnW, kBtnH, kBtnH / 2, C_BTN_RED, C_BTN_RED);
  gfxTextCenter(kBtnY + 17, "Turn Off Wi-Fi", 2, C_WHITE);
  gfxFlush();
}

void onTapWifi(int16_t tx, int16_t ty) {
  bool hitBack = gfxHitBackButton(tx, ty);
  bool hitStop = wifiPortalActive() &&
                 tx >= kBtnX && tx < kBtnX + kBtnW &&
                 ty >= kBtnY && ty < kBtnY + kBtnH;
  if (hitBack || hitStop) {
    wifiPortalStop();
    popNav();
  }
}
