// Double-buffered QSPI SH8601 graphics engine (PSRAM canvas)

#pragma once
#include <Arduino.h>
#include <Arduino_GFX_Library.h>
#include "theme.h"

bool gfxInit();
void gfxSetBrightness(uint8_t level);
void gfxClear(uint16_t color = C_BLACK);
void gfxFlush();
Arduino_Canvas *gfxCanvas();

// Typography
void gfxTextAt(int16_t x, int16_t y, const char *s, uint8_t size, uint16_t color);
void gfxTextCenter(int16_t y, const char *s, uint8_t size, uint16_t color, int16_t cx = 184);
void gfxTextClipped(int16_t x, int16_t y, const char *s, uint8_t size, uint16_t color, uint16_t maxW);

// Shared minimal chrome and brand mark (zero glow)
void gfxDrawStatusBar(bool showBrandDot, bool bleOn, bool bleConnected, bool usbMounted);
void gfxDrawNavBar(const char *title, bool showBack, const char *rightLabel = nullptr);
bool gfxHitBackButton(int16_t tx, int16_t ty);
void gfxDrawCard(int16_t x, int16_t y, int16_t w, int16_t h, int16_t r,
                 uint16_t fill = C_SURFACE, uint16_t border = C_BORDER);
void gfxDrawColdTypeLogo(int16_t cx, int16_t cy);
