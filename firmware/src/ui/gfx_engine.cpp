#include "gfx_engine.h"
#include "pin_config.h"
#include <string.h>

static Arduino_DataBus *bus = new Arduino_ESP32QSPI(
    LCD_CS, LCD_SCK, LCD_SDIO0, LCD_SDIO1, LCD_SDIO2, LCD_SDIO3);
static Arduino_SH8601 *panel = new Arduino_SH8601(
    bus, LCD_RST, 0, false, LCD_WIDTH, LCD_HEIGHT);
static Arduino_Canvas *canvas = new Arduino_Canvas(LCD_WIDTH, LCD_HEIGHT, panel);

bool gfxInit() {
  pinMode(LCD_EN, OUTPUT);
  digitalWrite(LCD_EN, HIGH);
  delay(50);

  if (canvas->begin()) return true;

  // Fall back to direct panel writes so a missing OPI PSRAM setting is visible
  panel->begin();
  panel->fillScreen(C_ERROR);
  panel->Display_Brightness(200);
  panel->setTextColor(C_WHITE);
  panel->setTextSize(3);
  panel->setCursor(64, 156);
  panel->print("PSRAM FAIL");
  panel->setTextSize(2);
  panel->setCursor(44, 212);
  panel->print("Enable OPI PSRAM");
  return false;
}

void gfxSetBrightness(uint8_t level) { panel->Display_Brightness(level); }
void gfxClear(uint16_t color)        { canvas->fillScreen(color); }
void gfxFlush()                      { canvas->flush(); }
Arduino_Canvas *gfxCanvas()          { return canvas; }

void gfxTextAt(int16_t x, int16_t y, const char *s, uint8_t size, uint16_t color) {
  canvas->setTextSize(size);
  canvas->setTextColor(color);
  canvas->setCursor(x, y);
  canvas->print(s);
}

void gfxTextCenter(int16_t y, const char *s, uint8_t size, uint16_t color, int16_t cx) {
  int16_t x1 = 0, y1 = 0;
  uint16_t w = 0, h = 0;
  canvas->setTextSize(size);
  canvas->getTextBounds(s, 0, 0, &x1, &y1, &w, &h);
  gfxTextAt(cx - (int16_t)(w / 2), y, s, size, color);
}

void gfxTextClipped(int16_t x, int16_t y, const char *s, uint8_t size, uint16_t color, uint16_t maxW) {
  uint16_t charW = (uint16_t)(6 * size);
  int maxChars = (charW > 0) ? (int)(maxW / charW) : 0;
  if (maxChars <= 1 || (int)strlen(s) <= maxChars) {
    gfxTextAt(x, y, s, size, color);
    return;
  }

  char buf[64];
  int n = min(maxChars - 1, (int)sizeof(buf) - 2);
  memcpy(buf, s, n);
  buf[n] = '~';
  buf[n + 1] = '\0';
  gfxTextAt(x, y, buf, size, color);
}

void gfxDrawCard(int16_t x, int16_t y, int16_t w, int16_t h, int16_t r,
                 uint16_t fill, uint16_t border) {
  canvas->fillRoundRect(x, y, w, h, r, fill);
  canvas->drawRoundRect(x, y, w, h, r, border);
}

void gfxDrawStatusBar(bool showBrandDot, bool bleOn, bool bleConnected, bool usbMounted) {
  int16_t right = LCD_WIDTH - SAFE_PAD;
  int16_t textY = (STATUS_H - 8) / 2;

  gfxTextAt(right - 74, textY, usbMounted ? "USB" : "USB--", 1,
            usbMounted ? C_TEXT_SOFT : C_TEXT_MUTED);
  if (usbMounted) {
    canvas->fillCircle(right - 82, STATUS_H / 2, 3, C_EMERALD);
  }

  uint16_t bleCol = bleOn ? (bleConnected ? C_EMERALD : C_TEXT_DIM) : C_TEXT_MUTED;
  gfxTextAt(right - 22, textY, "BLE", 1, bleCol);

  if (showBrandDot) {
    canvas->fillCircle(SAFE_PAD + 4, STATUS_H / 2, 3, C_EMERALD);
    gfxTextAt(SAFE_PAD + 14, textY, "ColdType", 1, C_TEXT_DIM);
  }

  canvas->drawFastHLine(SAFE_PAD, STATUS_H - 1, LCD_WIDTH - 2 * SAFE_PAD, C_DIVIDER);
}

void gfxDrawNavBar(const char *title, bool showBack, const char *rightLabel) {
  int16_t y = STATUS_H;

  if (showBack) {
    int16_t bcx = SAFE_PAD + 14;
    int16_t bcy = y + NAV_H / 2;
    for (int t = 0; t < 2; t++) {
      canvas->drawLine(bcx + 4 - t, bcy - 7, bcx - 4 - t, bcy, C_TEXT_DIM);
      canvas->drawLine(bcx - 4 - t, bcy, bcx + 4 - t, bcy + 7, C_TEXT_DIM);
    }
  }

  int16_t titleX = showBack ? (SAFE_PAD + 34) : SAFE_PAD;
  int16_t titleMaxW = LCD_WIDTH - titleX - SAFE_PAD - (rightLabel ? 46 : 0);
  gfxTextClipped(titleX, y + 14, title, 2, C_WHITE, (uint16_t)titleMaxW);

  if (rightLabel) {
    gfxDrawCard(LCD_WIDTH - SAFE_PAD - 40, y + 6, 40, 32, 8, C_SURFACE, C_BORDER_CTRL);
    gfxTextCenter(y + 14, rightLabel, 2, C_WHITE, LCD_WIDTH - SAFE_PAD - 20);
  }

  canvas->drawFastHLine(SAFE_PAD, y + NAV_H - 1, LCD_WIDTH - 2 * SAFE_PAD, C_DIVIDER);
}

bool gfxHitBackButton(int16_t tx, int16_t ty) {
  return (tx >= 0 && tx < SAFE_PAD + 48 && ty >= STATUS_H && ty < STATUS_H + NAV_H);
}

void gfxDrawColdTypeLogo(int16_t cx, int16_t cy) {
  int16_t ox = cx - 44;
  // Concentric fills avoid Moire gaps from repeated drawCircle calls
  canvas->fillCircle(ox, cy, 36, C_WHITE);
  canvas->fillCircle(ox, cy, 27, C_BLACK);
  canvas->fillRect(ox + 10, cy - 16, 30, 32, C_BLACK);

  canvas->fillRoundRect(ox - 18, cy - 8, 22, 16, 8, C_EMERALD);
  canvas->fillRect(ox + 12, cy - 8, 44, 16, C_EMERALD);
  for (int k = 0; k < 4; k++) {
    int16_t lx = ox + 16 + k * 9;
    canvas->drawLine(lx, cy - 8, lx + 8, cy + 8, C_BLACK);
    canvas->drawLine(lx + 1, cy - 8, lx + 9, cy + 8, C_BLACK);
  }

  gfxTextAt(ox + 64, cy - 11, "TYPE", 3, C_WHITE);
}
