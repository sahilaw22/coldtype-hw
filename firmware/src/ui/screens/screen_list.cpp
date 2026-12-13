#include "theme.h"
#include "pin_config.h"
#include "gfx_engine.h"
#include "keyboard.h"
#include "storage/ffat_store.h"
#include <esp_heap_caps.h>
#include <mbedtls/platform_util.h>
#include <string.h>

bool  listFavOnly  = false;
float listVelocity = 0.0f;

namespace {
constexpr int16_t kBarY      = LIST_TOP + 8;
constexpr int16_t kBarH      = 40;
constexpr int16_t kSearchW   = 258;
constexpr int16_t kFavX      = SAFE_PAD + kSearchW + 8;
constexpr int16_t kFavW      = LCD_WIDTH - SAFE_PAD - kFavX;
constexpr int16_t kListTop   = kBarY + kBarH + 10;
constexpr int16_t kListBot   = LCD_HEIGHT - 18;
constexpr int16_t kListH     = kListBot - kListTop;
constexpr int16_t kRowH      = 52;
constexpr int16_t kRowStep   = 60;

uint16_t *s_matched    = nullptr;
uint16_t  s_matchCount = 0;
int32_t   s_scrollY    = 0;
char      s_query[40]  = {0};
bool      s_searchOpen = false;

void ensureMatchBuffer() {
  if (s_matched) return;
  size_t bytes = (size_t)MAX_PASSWORDS * sizeof(uint16_t);
  s_matched = (uint16_t *)ps_malloc(bytes);
  if (!s_matched) s_matched = (uint16_t *)malloc(bytes);
}

int32_t maxScroll() {
  int32_t total = (int32_t)s_matchCount * kRowStep - 8;
  return (total > kListH) ? (total - kListH) : 0;
}

void drawListRow(int16_t y, const ListItem &item, bool pressed) {
  int16_t w = LCD_WIDTH - 2 * SAFE_PAD;
  gfxDrawCard(SAFE_PAD, y, w, kRowH, R_CARD, C_SURFACE, pressed ? C_EMERALD : C_BORDER);
  if (item.folder[0]) {
    gfxTextClipped(SAFE_PAD + 16, y + 10, item.title, 2, C_WHITE, (uint16_t)(w - 44));
    gfxTextClipped(SAFE_PAD + 16, y + 32, item.folder, 1, C_TEXT_DIM, (uint16_t)(w - 44));
  } else {
    gfxTextClipped(SAFE_PAD + 16, y + 18, item.title, 2, C_WHITE, (uint16_t)(w - 44));
  }
  if (item.favorite) {
    gfxCanvas()->fillCircle(SAFE_PAD + w - 18, y + kRowH / 2, 4, C_EMERALD);
  }
}
} // namespace

void listReset() {
  mbedtls_platform_zeroize(s_query, sizeof(s_query));
  s_scrollY    = 0;
  listVelocity = 0.0f;
  s_searchOpen = false;
  kbClear();
}

bool listIsSearchOpen() {
  return s_searchOpen;
}

void listCloseSearch() {
  s_searchOpen = false;
}

void buildList() {
  ensureMatchBuffer();
  if (!s_matched) {
    s_matchCount = 0;
    return;
  }
  s_matchCount = dbSearch(s_query, s_matched, MAX_PASSWORDS, listFavOnly);
  int32_t mx = maxScroll();
  if (s_scrollY > mx) s_scrollY = mx;
  if (s_scrollY < 0)  s_scrollY = 0;
}

void listScroll(int16_t dy) {
  int32_t mx = maxScroll();
  int32_t next = s_scrollY + dy;
  if (next < 0) next = 0;
  if (next > mx) next = mx;
  if (next != s_scrollY) {
    s_scrollY = next;
    drawList();
  } else {
    listVelocity = 0.0f;
  }
}

void listTickInertia() {
  if (s_searchOpen || fabsf(listVelocity) < 0.8f) {
    listVelocity = 0.0f;
    return;
  }
  listScroll((int16_t)listVelocity);
  listVelocity *= 0.84f;
}

void drawList() {
  gfxClear(C_BLACK);
  gfxDrawStatusBar(true, settings.bleEnabled, btConnected, usbReady);
  gfxDrawNavBar(listFavOnly ? "Favorites" : "Passwords", true);

  uint16_t sBorder = s_searchOpen ? C_EMERALD : C_BORDER;
  gfxDrawCard(SAFE_PAD, kBarY, kSearchW, kBarH, kBarH / 2, C_SURFACE, sBorder);
  const char *qShow = s_query[0] ? s_query : "Search...";
  uint16_t qCol     = s_query[0] ? C_WHITE : C_TEXT_DIM;
  gfxTextClipped(SAFE_PAD + 16, kBarY + 13, qShow, 2, qCol, kSearchW - 44);
  if (s_query[0]) {
    gfxTextAt(SAFE_PAD + kSearchW - 22, kBarY + 13, "x", 2, C_TEXT_DIM);
  }

  gfxDrawCard(kFavX, kBarY, kFavW, kBarH, kBarH / 2, C_SURFACE, listFavOnly ? C_EMERALD : C_BORDER);
  gfxCanvas()->fillCircle(kFavX + 15, kBarY + kBarH / 2, 4, listFavOnly ? C_EMERALD : C_TEXT_MUTED);
  gfxTextAt(kFavX + 25, kBarY + 16, "Fav", 1, listFavOnly ? C_WHITE : C_TEXT_DIM);

  const ListItem *idx = dbIndex();
  if (s_searchOpen) {
    int16_t pY = kBarY + kBarH + 6;
    if (s_matchCount > 0 && idx) {
      gfxDrawCard(SAFE_PAD, pY, LCD_WIDTH - 2 * SAFE_PAD, 28, 14, C_SURFACE, C_BORDER);
      char summary[44];
      snprintf(summary, sizeof(summary), "%u found: %s",
               (unsigned)s_matchCount, idx[s_matched[0]].title);
      gfxTextClipped(SAFE_PAD + 10, pY + 10, summary, 1, C_TEXT_DIM,
                     (uint16_t)(LCD_WIDTH - 2 * SAFE_PAD - 20));
    } else {
      gfxTextCenter(pY + 10, "No matches", 1, C_TEXT_MUTED);
    }
    kbDrawSuggestions(KB_SUGG_Y);
    kbDraw(KB_TOP_Y);
    gfxFlush();
    return;
  }

  if (s_matchCount == 0 || !idx) {
    gfxTextCenter(kListTop + 70, s_query[0] ? "No matches found" : "No saved passwords", 2, C_TEXT_DIM);
    gfxTextCenter(kListTop + 102, listFavOnly ? "Star an entry to see it here" : "Tap Add Entry on Home",
                  1, C_TEXT_MUTED);
    gfxFlush();
    return;
  }

  int32_t first = s_scrollY / kRowStep;
  for (int32_t i = first; i < (int32_t)s_matchCount; i++) {
    int16_t rowY = (int16_t)(kListTop + i * kRowStep - s_scrollY);
    if (rowY >= kListBot) break;
    if (rowY + kRowH <= kListTop) continue;
    drawListRow(rowY, idx[s_matched[i]], false);
  }

  int32_t mx = maxScroll();
  if (mx > 0) {
    int16_t thumbH = (kListH * kListH) / ((int32_t)s_matchCount * kRowStep);
    if (thumbH < 20) thumbH = 20;
    int16_t thumbY = kListTop + (int16_t)((s_scrollY * (kListH - thumbH)) / mx);
    gfxCanvas()->fillRoundRect(LCD_WIDTH - 6, thumbY, 3, thumbH, 1, C_BORDER_CTRL);
  }
  gfxFlush();
}

void onTapList(int16_t tx, int16_t ty) {
  if (gfxHitBackButton(tx, ty)) {
    if (s_searchOpen) {
      s_searchOpen = false;
      drawList();
    } else {
      popNav();
    }
    return;
  }

  if (ty >= kBarY && ty < kBarY + kBarH) {
    if (tx >= kFavX) {
      listFavOnly = !listFavOnly;
      s_scrollY = 0;
      buildList();
      drawList();
      return;
    }
    if (s_query[0] && tx >= SAFE_PAD + kSearchW - 34) {
      mbedtls_platform_zeroize(s_query, sizeof(s_query));
      s_scrollY = 0;
      kbClear();
      buildList();
      drawList();
      return;
    }
    s_searchOpen = true;
    listVelocity = 0.0f;
    kbSet(s_query);
    drawList();
    return;
  }

  if (s_searchOpen) {
    int16_t pY = kBarY + kBarH + 6;
    if (ty >= pY && ty < pY + 28 && s_matchCount > 0 && dbIndex()) {
      s_searchOpen = false;
      detailInit(dbIndex()[s_matched[0]].id);
      pushNav(SCR_DETAIL);
      return;
    }
    if (kbHandleSuggestionTap(tx, ty, KB_SUGG_Y) || kbHandleTap(tx, ty)) {
      strncpy(s_query, kbBuffer, sizeof(s_query) - 1);
      s_query[sizeof(s_query) - 1] = '\0';
      s_scrollY = 0;
      buildList();
      drawList();
      return;
    }
    return;
  }

  const ListItem *idx = dbIndex();
  if (ty < kListTop || ty >= kListBot || !idx || !s_matched || s_matchCount == 0) return;

  int32_t hit = ((int32_t)(ty - kListTop) + s_scrollY) / kRowStep;
  int32_t offset = ((int32_t)(ty - kListTop) + s_scrollY) % kRowStep;
  if (hit < 0 || hit >= (int32_t)s_matchCount || offset >= kRowH) return;

  int16_t rowY = (int16_t)(kListTop + hit * kRowStep - s_scrollY);
  drawListRow(rowY, idx[s_matched[hit]], true);
  gfxFlush();

  detailInit(idx[s_matched[hit]].id);
  pushNav(SCR_DETAIL);
}
