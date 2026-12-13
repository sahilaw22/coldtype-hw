#include "theme.h"
#include "pin_config.h"
#include "gfx_engine.h"
#include "storage/ffat_store.h"
#include <Preferences.h>

namespace {
constexpr int16_t kGridX0 = 18;
constexpr int16_t kGridY0 = 96;
constexpr int16_t kTileW  = 160;
constexpr int16_t kTileH  = 146;
constexpr int16_t kGap    = 12;

constexpr int16_t kDoneX  = LCD_WIDTH - SAFE_PAD - 64;
constexpr int16_t kDoneY  = STATUS_H + 6;
constexpr int16_t kDoneW  = 64;
constexpr int16_t kDoneH  = 32;

struct HomeItem {
  const char *label;
  Screen      target;
};

const HomeItem kItems[4] = {
  { "Passwords", SCR_LIST },
  { "Generate",  SCR_GENERATOR },
  { "Add Entry", SCR_ADD },
  { "Settings",  SCR_SETTINGS }
};

uint8_t s_order[4]    = { 0, 1, 2, 3 };
bool    s_reorder     = false;
int8_t  s_dragSlot    = -1;
int16_t s_dragX       = 0;
int16_t s_dragY       = 0;

void slotRect(uint8_t slot, int16_t &x, int16_t &y) {
  x = kGridX0 + (slot % 2) * (kTileW + kGap);
  y = kGridY0 + (slot / 2) * (kTileH + kGap);
}

int8_t slotAt(int16_t tx, int16_t ty) {
  for (uint8_t i = 0; i < 4; i++) {
    int16_t x, y;
    slotRect(i, x, y);
    if (tx >= x && tx < x + kTileW && ty >= y && ty < y + kTileH) return (int8_t)i;
  }
  return -1;
}

uint8_t nearestSlot(int16_t tx, int16_t ty) {
  uint8_t best = 0;
  int32_t bestD = 0x7FFFFFFFL;
  for (uint8_t i = 0; i < 4; i++) {
    int16_t x, y;
    slotRect(i, x, y);
    int32_t dx = (int32_t)tx - (x + kTileW / 2);
    int32_t dy = (int32_t)ty - (y + kTileH / 2);
    int32_t d = dx * dx + dy * dy;
    if (d < bestD) { bestD = d; best = i; }
  }
  return best;
}

void saveOrder() {
  Preferences p;
  p.begin("coldtype", false);
  p.putBytes("horder", s_order, sizeof(s_order));
  p.end();
}

void drawTileIcon(int16_t cx, int16_t cy, uint8_t itemIdx) {
  Arduino_Canvas *c = gfxCanvas();
  switch (itemIdx) {
    case 0: // Passwords
      c->drawRoundRect(cx - 14, cy - 6, 28, 22, 5, C_WHITE);
      c->drawCircle(cx, cy - 11, 8, C_WHITE);
      c->fillRect(cx - 5, cy - 6, 11, 5, C_SURFACE);
      c->fillCircle(cx, cy + 3, 3, C_EMERALD);
      c->fillRect(cx - 1, cy + 5, 2, 6, C_EMERALD);
      break;
    case 1: // Generate
      c->drawRoundRect(cx - 14, cy - 14, 28, 28, 6, C_WHITE);
      c->fillCircle(cx - 6, cy - 6, 2, C_EMERALD);
      c->fillCircle(cx + 6, cy + 6, 2, C_EMERALD);
      c->fillCircle(cx, cy, 2, C_WHITE);
      c->fillCircle(cx + 6, cy - 6, 2, C_WHITE);
      c->fillCircle(cx - 6, cy + 6, 2, C_WHITE);
      break;
    case 2: // Add Entry
      c->fillRoundRect(cx - 12, cy - 2, 24, 4, 2, C_WHITE);
      c->fillRoundRect(cx - 2, cy - 12, 4, 24, 2, C_WHITE);
      break;
    case 3: // Settings
      for (int row = -1; row <= 1; row++) {
        int16_t ly = cy + row * 9;
        c->drawFastHLine(cx - 13, ly, 26, C_WHITE);
        int16_t kx = (row == 0) ? (cx + 5) : (cx - 5);
        c->fillCircle(kx, ly, 3, (row == 0) ? C_EMERALD : C_WHITE);
      }
      break;
    default: break;
  }
}

void drawTile(uint8_t slot, int16_t x, int16_t y, bool active) {
  uint8_t item = s_order[slot];
  uint16_t bd = active ? C_EMERALD : (s_reorder ? C_BORDER_CTRL : C_BORDER);
  gfxDrawCard(x, y, kTileW, kTileH, R_MODAL, C_SURFACE, bd);
  drawTileIcon(x + kTileW / 2, y + 52, item);
  gfxTextCenter(y + 98, kItems[item].label, 2, C_WHITE, x + kTileW / 2);
}
} // namespace

void homeLoadOrder() {
  Preferences p;
  p.begin("coldtype", true);
  uint8_t buf[4] = { 0, 1, 2, 3 };
  if (p.getBytesLength("horder") == 4) p.getBytes("horder", buf, 4);
  p.end();

  bool seen[4] = { false, false, false, false };
  bool valid = true;
  for (int i = 0; i < 4; i++) {
    if (buf[i] >= 4 || seen[buf[i]]) { valid = false; break; }
    seen[buf[i]] = true;
  }
  for (uint8_t i = 0; i < 4; i++) s_order[i] = valid ? buf[i] : i;
}

void homeExitReorder() {
  if (!s_reorder && s_dragSlot < 0) return;
  s_reorder = false;
  s_dragSlot = -1;
  saveOrder();
}

void drawHome() {
  gfxClear(C_BLACK);
  gfxDrawStatusBar(true, settings.bleEnabled, btConnected, usbReady);

  gfxTextAt(SAFE_PAD, STATUS_H + 12, "Vault", 3, C_WHITE);
  if (s_reorder) {
    gfxDrawCard(kDoneX, kDoneY, kDoneW, kDoneH, kDoneH / 2, C_BTN_GREEN, C_BTN_GREEN);
    gfxTextCenter(kDoneY + 9, "Done", 2, C_WHITE, kDoneX + kDoneW / 2);
  } else {
    char countBuf[24];
    snprintf(countBuf, sizeof(countBuf), "%u entries", (unsigned)dbCount());
    int16_t cw = (int16_t)strlen(countBuf) * 6;
    gfxTextAt(LCD_WIDTH - SAFE_PAD - cw, STATUS_H + 20, countBuf, 1, C_TEXT_DIM);
  }

  for (uint8_t i = 0; i < 4; i++) {
    if (i == (uint8_t)s_dragSlot) continue;
    int16_t x, y;
    slotRect(i, x, y);
    drawTile(i, x, y, false);
  }

  if (s_dragSlot >= 0 && s_dragSlot < 4) {
    drawTile((uint8_t)s_dragSlot, s_dragX - kTileW / 2, s_dragY - kTileH / 2, true);
  }
  gfxFlush();
}

void homeLongPress(int16_t tx, int16_t ty) {
  int8_t slot = slotAt(tx, ty);
  if (slot < 0) return;
  s_reorder = true;
  s_dragSlot = slot;
  s_dragX = tx;
  s_dragY = ty;
  drawHome();
}

void homeDrag(int16_t cx, int16_t cy) {
  if (!s_reorder) return;
  if (s_dragSlot < 0) {
    int8_t hit = slotAt(cx, cy);
    if (hit < 0) return;
    s_dragSlot = hit;
  }
  s_dragX = cx;
  s_dragY = cy;
  drawHome();
}

void homeRelease() {
  if (s_dragSlot < 0) return;
  uint8_t from = (uint8_t)s_dragSlot;
  uint8_t to   = nearestSlot(s_dragX, s_dragY);
  if (to != from) {
    uint8_t moved = s_order[from];
    if (from < to) for (uint8_t i = from; i < to; i++) s_order[i] = s_order[i + 1];
    else           for (uint8_t i = from; i > to; i--) s_order[i] = s_order[i - 1];
    s_order[to] = moved;
    saveOrder();
    ledSet(0x10B981, 140);
  }
  s_dragSlot = -1;
  drawHome();
}

void onTapHome(int16_t tx, int16_t ty) {
  if (s_reorder) {
    if (tx >= kDoneX && tx < kDoneX + kDoneW && ty >= kDoneY && ty < kDoneY + kDoneH) {
      homeExitReorder();
      drawHome();
    } else if (s_dragSlot >= 0) {
      s_dragSlot = -1;
      drawHome();
    }
    return;
  }

  int8_t slot = slotAt(tx, ty);
  if (slot < 0) return;

  int16_t x, y;
  slotRect((uint8_t)slot, x, y);
  drawTile((uint8_t)slot, x, y, true);
  gfxFlush();

  uint8_t item = s_order[slot];
  Screen target = kItems[item].target;
  if (target == SCR_LIST) {
    listFavOnly = false;
    listReset();
    buildList();
  } else if (target == SCR_GENERATOR) {
    generatorInit();
  } else if (target == SCR_ADD) {
    addInit();
  } else if (target == SCR_SETTINGS) {
    settingsInit();
  }
  pushNav(target);
}
