#include "theme.h"
#include "pin_config.h"
#include "gfx_engine.h"
#include "storage/ffat_store.h"
#include <mbedtls/platform_util.h>
#include <string.h>

namespace {
constexpr int16_t kCardW     = LCD_WIDTH - 2 * SAFE_PAD;
constexpr int16_t kUserY     = 92;
constexpr int16_t kPassY     = 176;
constexpr int16_t kFieldH    = 74;
constexpr int16_t kMetaY     = 258;
constexpr int16_t kAutoY     = 296;
constexpr int16_t kAutoH     = 52;
constexpr int16_t kActionY   = 360;
constexpr int16_t kActionH   = 46;
constexpr int16_t kHalfW     = (kCardW - 12) / 2;

constexpr int16_t kFavBtnX   = LCD_WIDTH - SAFE_PAD - 44;
constexpr int16_t kFavBtnY   = STATUS_H + 6;

constexpr int16_t kModalW    = 312;
constexpr int16_t kModalH    = 176;
constexpr int16_t kModalX    = (LCD_WIDTH - kModalW) / 2;
constexpr int16_t kModalY    = (LCD_HEIGHT - kModalH) / 2;
constexpr int16_t kDlgBtnY   = kModalY + 112;
constexpr int16_t kDlgBtnW   = 130;
constexpr int16_t kDlgBtnH   = 44;

uint16_t    s_detailId    = 0;
PassRecord  s_rec;
bool        s_loaded      = false;
bool        s_showPass    = false;
bool        s_confirmDel  = false;
const char *s_actionError = nullptr;

void maskString(const char *src, char *out, size_t maxOut) {
  size_t len = strlen(src);
  if (len > maxOut - 1) len = maxOut - 1;
  if (len > 14) len = 14;
  memset(out, '*', len);
  out[len] = '\0';
}

void drawDeleteModal() {
  gfxDrawCard(kModalX, kModalY, kModalW, kModalH, 16, C_SURFACE, C_BORDER_CTRL);
  gfxTextCenter(kModalY + 24, "Delete entry?", 2, C_WHITE);
  gfxTextClipped(kModalX + 20, kModalY + 56, s_rec.title, 2, C_TEXT_DIM, (uint16_t)(kModalW - 40));
  gfxTextCenter(kModalY + 84, "Cannot be undone.", 1, C_TEXT_DIM);

  int16_t cancelX = kModalX + 18;
  int16_t delX    = kModalX + kModalW - 18 - kDlgBtnW;
  gfxDrawCard(cancelX, kDlgBtnY, kDlgBtnW, kDlgBtnH, 10, C_SURFACE, C_BORDER_CTRL);
  gfxTextCenter(kDlgBtnY + 15, "Cancel", 2, C_WHITE, cancelX + kDlgBtnW / 2);

  gfxDrawCard(delX, kDlgBtnY, kDlgBtnW, kDlgBtnH, 10, C_BTN_RED, C_BTN_RED);
  gfxTextCenter(kDlgBtnY + 15, "Delete", 2, C_WHITE, delX + kDlgBtnW / 2);
}
} // namespace

void detailInit(uint16_t id) {
  mbedtls_platform_zeroize(&s_rec, sizeof(s_rec));
  s_detailId = id;
  s_showPass = false;
  s_confirmDel = false;
  s_actionError = nullptr;
  s_loaded = dbLoadRecord(id, s_rec);
}

void detailClear() {
  mbedtls_platform_zeroize(&s_rec, sizeof(s_rec));
  s_detailId = 0;
  s_loaded = false;
  s_showPass = false;
  s_confirmDel = false;
  s_actionError = nullptr;
}

void drawDetail() {
  gfxClear(C_BLACK);
  gfxDrawStatusBar(true, settings.bleEnabled, btConnected, usbReady);
  gfxDrawNavBar(s_loaded ? s_rec.title : "Entry", true);

  if (!s_loaded) {
    gfxTextCenter(LIST_TOP + 90, "Entry unavailable", 2, C_ERROR);
    gfxFlush();
    return;
  }

  bool fav = (s_rec.favorite != 0);
  gfxDrawCard(kFavBtnX, kFavBtnY, 44, 32, 8, C_SURFACE, fav ? C_EMERALD : C_BORDER_CTRL);
  gfxTextCenter(kFavBtnY + 9, fav ? "Fav" : "Star", 1, fav ? C_EMERALD : C_TEXT_DIM, kFavBtnX + 22);

  gfxDrawCard(SAFE_PAD, kUserY, kCardW, kFieldH, 12, C_SURFACE, C_BORDER);
  gfxTextAt(SAFE_PAD + 14, kUserY + 12, "USERNAME", 1, C_TEXT_DIM);
  gfxTextClipped(SAFE_PAD + 14, kUserY + 34, s_rec.username, 2, C_WHITE, (uint16_t)(kCardW - 84));
  gfxDrawCard(LCD_WIDTH - SAFE_PAD - 64, kUserY + 21, 52, 30, 8, C_BLACK, C_BORDER_CTRL);
  gfxTextCenter(kUserY + 32, "Type", 1, C_TEXT_DIM, LCD_WIDTH - SAFE_PAD - 38);

  gfxDrawCard(SAFE_PAD, kPassY, kCardW, kFieldH, 12, C_SURFACE, C_BORDER);
  gfxTextAt(SAFE_PAD + 14, kPassY + 12, "PASSWORD", 1, C_TEXT_DIM);
  char masked[20];
  const char *pShow = s_rec.password;
  if (!s_showPass) {
    maskString(s_rec.password, masked, sizeof(masked));
    pShow = masked;
  }
  gfxTextClipped(SAFE_PAD + 14, kPassY + 34, pShow, 2, C_WHITE, (uint16_t)(kCardW - 88));
  gfxDrawCard(LCD_WIDTH - SAFE_PAD - 64, kPassY + 21, 52, 30, 8, C_BLACK, C_BORDER_CTRL);
  gfxTextCenter(kPassY + 32, s_showPass ? "Hide" : "Show", 1, C_TEXT_DIM, LCD_WIDTH - SAFE_PAD - 38);

  if (s_actionError) {
    gfxTextCenter(kMetaY + 6, s_actionError, 1, C_ERROR);
  } else if (s_rec.url[0]) {
    gfxTextClipped(SAFE_PAD + 4, kMetaY + 6, s_rec.url, 1, C_TEXT_MUTED, (uint16_t)(kCardW - 8));
  } else if (s_rec.note[0]) {
    gfxTextClipped(SAFE_PAD + 4, kMetaY + 6, s_rec.note, 1, C_TEXT_MUTED, (uint16_t)(kCardW - 8));
  }

  gfxDrawCard(SAFE_PAD, kAutoY, kCardW, kAutoH, 12, C_BTN_GREEN, C_BTN_GREEN);
  gfxTextCenter(kAutoY + 18, "Auto-Login", 2, C_WHITE);

  gfxDrawCard(SAFE_PAD, kActionY, kHalfW, kActionH, 12, C_SURFACE, C_BORDER_CTRL);
  gfxTextCenter(kActionY + 15, "Edit", 2, C_WHITE, SAFE_PAD + kHalfW / 2);

  int16_t delX = SAFE_PAD + kHalfW + 12;
  gfxDrawCard(delX, kActionY, kHalfW, kActionH, 12, C_BTN_RED, C_BTN_RED);
  gfxTextCenter(kActionY + 15, "Delete", 2, C_WHITE, delX + kHalfW / 2);

  if (s_confirmDel) drawDeleteModal();
  gfxFlush();
}

void onTapDetail(int16_t tx, int16_t ty) {
  if (s_confirmDel) {
    if (ty >= kDlgBtnY && ty < kDlgBtnY + kDlgBtnH) {
      int16_t cancelX = kModalX + 18;
      int16_t delX    = kModalX + kModalW - 18 - kDlgBtnW;
      if (tx >= cancelX && tx < cancelX + kDlgBtnW) {
        s_confirmDel = false;
        drawDetail();
        return;
      }
      if (tx >= delX && tx < delX + kDlgBtnW) {
        if (dbDelete(s_rec.id)) {
          detailClear();
          dbLoadIndex();
          buildList();
          ledSet(0xEF4444, 180);
          popNav();
        } else {
          s_confirmDel = false;
          s_actionError = "Delete failed";
          ledSet(0xEF4444, 180);
          drawDetail();
        }
        return;
      }
    }
    return;
  }

  if (gfxHitBackButton(tx, ty)) {
    detailClear();
    popNav();
    return;
  }
  if (!s_loaded) return;
  s_actionError = nullptr;

  if (tx >= kFavBtnX && tx < kFavBtnX + 44 && ty >= kFavBtnY && ty < kFavBtnY + 32) {
    uint8_t prevFav = s_rec.favorite;
    s_rec.favorite = prevFav ? 0 : 1;
    if (dbUpdate(s_rec.id, s_rec)) {
      dbLoadIndex();
      buildList();
      ledSet(s_rec.favorite ? 0x10B981 : 0x52525B, 120);
    } else {
      s_rec.favorite = prevFav;
      s_actionError = "Update failed";
      ledSet(0xEF4444, 180);
    }
    drawDetail();
    return;
  }

  if (tx < SAFE_PAD || tx >= SAFE_PAD + kCardW) return;

  if (ty >= kUserY && ty < kUserY + kFieldH) {
    typeViaHID(s_rec.username);
    return;
  }

  if (ty >= kPassY && ty < kPassY + kFieldH) {
    if (tx >= LCD_WIDTH - SAFE_PAD - 70) {
      s_showPass = !s_showPass;
      drawDetail();
    } else {
      typeViaHID(s_rec.password);
    }
    return;
  }

  if (ty >= kMetaY && ty < kMetaY + 26 && s_rec.url[0]) {
    typeViaHID(s_rec.url);
    return;
  }

  if (ty >= kAutoY && ty < kAutoY + kAutoH) {
    quickFillViaHID(s_rec.username, s_rec.password);
    return;
  }

  if (ty >= kActionY && ty < kActionY + kActionH) {
    if (tx < SAFE_PAD + kHalfW) {
      addEditInit(s_rec.id);
      pushNav(SCR_ADD);
    } else if (tx >= SAFE_PAD + kHalfW + 12) {
      s_confirmDel = true;
      drawDetail();
    }
  }
}
