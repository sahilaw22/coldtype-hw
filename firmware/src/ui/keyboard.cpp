#include "keyboard.h"
#include "pin_config.h"
#include "theme.h"
#include "gfx_engine.h"
#include <mbedtls/platform_util.h>
#include <string.h>
#include <ctype.h>

static constexpr int KB_COLS  = 6;
static constexpr int KB_ROWS  = 5;
static constexpr int16_t KB_KEY_W = 52;
static constexpr int16_t KB_KEY_H = 40;
static constexpr int16_t KB_GAP   = 4;
static constexpr int16_t KB_X0    = 18;

static constexpr int KB_CELL_LAYER = 26;
static constexpr int KB_CELL_SPACE = 27;
static constexpr int KB_CELL_DEL   = 28;
static constexpr int KB_CELL_OK    = 29;
static constexpr int KB_LAYERS     = 4;

char    kbBuffer[KB_MAX_LEN + 1] = {0};
uint8_t kbLen                    = 0;
uint8_t kbLayer                  = 0;

static int16_t s_topY = KB_TOP_Y;

static const char *const kLayerChars[KB_LAYERS] = {
  "abcdefghijklmnopqrstuvwxyz",
  "ABCDEFGHIJKLMNOPQRSTUVWXYZ",
  "0123456789.-_@!#$%&*+/?:=~",
  "()[]{}<>^|\\\"'`,;"
};

static const char *const kLayerLabel[KB_LAYERS] = {
  "ABC", "123", "SYM", "abc"
};

static const char *const kWords[] = {
  "admin", "amazon", "apple", "bank", "cloudflare", "discord", "email",
  "facebook", "github", "gitlab", "gmail", "google", "icloud", "instagram",
  "linkedin", "login", "microsoft", "netflix", "notion", "outlook",
  "password", "paypal", "personal", "proton", "reddit", "root", "slack",
  "spotify", "steam", "stripe", "twitter", "user", "wifi", "work"
};
static constexpr int kWordCount = sizeof(kWords) / sizeof(kWords[0]);

static const char *s_sugg[3] = { nullptr, nullptr, nullptr };
static uint8_t     s_suggCount = 0;

static void updateSuggestions() {
  s_suggCount = 0;
  if (kbLen == 0) return;

  // Match the current word fragment after the last space or '@'
  const char *frag = kbBuffer;
  for (uint8_t i = kbLen; i > 0; i--) {
    if (kbBuffer[i - 1] == ' ' || kbBuffer[i - 1] == '@') {
      frag = kbBuffer + i;
      break;
    }
  }
  size_t flen = strlen(frag);
  if (flen == 0) return;

  for (int i = 0; i < kWordCount && s_suggCount < 3; i++) {
    if (strncasecmp(kWords[i], frag, flen) == 0 && strlen(kWords[i]) > flen) {
      s_sugg[s_suggCount++] = kWords[i];
    }
  }
}

void kbClear() {
  mbedtls_platform_zeroize(kbBuffer, sizeof(kbBuffer));
  kbLen = 0;
  kbLayer = 0;
  memset(s_sugg, 0, sizeof(s_sugg));
  s_suggCount = 0;
}

void kbSet(const char *s) {
  mbedtls_platform_zeroize(kbBuffer, sizeof(kbBuffer));
  if (s) {
    strncpy(kbBuffer, s, KB_MAX_LEN);
    kbBuffer[KB_MAX_LEN] = '\0';
  }
  kbLen = (uint8_t)strlen(kbBuffer);
  updateSuggestions();
}

static void drawKey(int16_t x, int16_t y, const char *lbl, bool okBtn) {
  uint16_t bg = okBtn ? C_BTN_GREEN : C_SURFACE;
  uint16_t bd = okBtn ? C_BTN_GREEN : C_BORDER;
  gfxDrawCard(x, y, KB_KEY_W, KB_KEY_H, okBtn ? (KB_KEY_H / 2) : R_KEY, bg, bd);
  if (lbl && lbl[0]) {
    uint8_t sz = (strlen(lbl) == 1) ? 2 : 1;
    int16_t ty = y + (KB_KEY_H - (sz == 2 ? 14 : 8)) / 2;
    gfxTextCenter(ty, lbl, sz, C_WHITE, x + KB_KEY_W / 2);
  }
}

void kbDraw(int16_t topY) {
  s_topY = topY;
  const char *chars = kLayerChars[kbLayer];
  int clen = (int)strlen(chars);

  for (int cell = 0; cell < KB_COLS * KB_ROWS; cell++) {
    int c = cell % KB_COLS;
    int r = cell / KB_COLS;
    int16_t x = KB_X0 + c * (KB_KEY_W + KB_GAP);
    int16_t y = topY + r * (KB_KEY_H + KB_GAP);

    if (cell < 26) {
      char buf[2] = { (cell < clen) ? chars[cell] : '\0', '\0' };
      drawKey(x, y, buf, false);
    } else if (cell == KB_CELL_LAYER) {
      drawKey(x, y, kLayerLabel[kbLayer], false);
    } else if (cell == KB_CELL_SPACE) {
      drawKey(x, y, nullptr, false);
      gfxCanvas()->fillRect(x + 12, y + KB_KEY_H / 2 - 1, KB_KEY_W - 24, 2, C_TEXT_DIM);
    } else if (cell == KB_CELL_DEL) {
      drawKey(x, y, "DEL", false);
    } else {
      drawKey(x, y, "OK", true);
    }
  }
}

bool kbHandleTap(int16_t tx, int16_t ty) {
  if (ty < s_topY) return false;
  int row = (ty - s_topY) / (KB_KEY_H + KB_GAP);
  if (row < 0 || row >= KB_ROWS) return false;

  int col = (tx - KB_X0) / (KB_KEY_W + KB_GAP);
  if (col < 0) col = 0;
  if (col >= KB_COLS) col = KB_COLS - 1;

  int cell = row * KB_COLS + col;
  char emit = '\0';

  if (cell < 26) {
    const char *chars = kLayerChars[kbLayer];
    if (cell >= (int)strlen(chars)) return true;
    emit = chars[cell];
  } else if (cell == KB_CELL_LAYER) {
    kbLayer = (kbLayer + 1) % KB_LAYERS;
    updateSuggestions();
    return true;
  } else if (cell == KB_CELL_SPACE) {
    emit = ' ';
  } else if (cell == KB_CELL_DEL) {
    if (kbLen > 0) kbBuffer[--kbLen] = '\0';
    updateSuggestions();
    return true;
  } else if (cell == KB_CELL_OK) {
    kbSubmit();
    return true;
  }

  if (emit && kbLen < KB_MAX_LEN) {
    kbBuffer[kbLen++] = emit;
    kbBuffer[kbLen] = '\0';
  }
  updateSuggestions();
  return true;
}

void kbDrawSuggestions(int16_t y) {
  if (s_suggCount == 0) return;
  int16_t pillW = (LCD_WIDTH - 2 * SAFE_PAD - 12) / 3;
  for (uint8_t i = 0; i < s_suggCount; i++) {
    int16_t x = SAFE_PAD + i * (pillW + 6);
    gfxDrawCard(x, y, pillW, 30, 15, C_SURFACE, C_BORDER);
    gfxTextClipped(x + 8, y + 11, s_sugg[i], 1, C_TEXT_DIM, (uint16_t)(pillW - 16));
  }
}

bool kbHandleSuggestionTap(int16_t tx, int16_t ty, int16_t y) {
  if (s_suggCount == 0 || ty < y || ty >= y + 30) return false;
  int16_t pillW = (LCD_WIDTH - 2 * SAFE_PAD - 12) / 3;
  for (uint8_t i = 0; i < s_suggCount; i++) {
    int16_t x = SAFE_PAD + i * (pillW + 6);
    if (tx < x || tx >= x + pillW) continue;

    uint8_t fragStart = 0;
    for (uint8_t j = kbLen; j > 0; j--) {
      if (kbBuffer[j - 1] == ' ' || kbBuffer[j - 1] == '@') {
        fragStart = j;
        break;
      }
    }
    strncpy(kbBuffer + fragStart, s_sugg[i], KB_MAX_LEN - fragStart);
    kbBuffer[KB_MAX_LEN] = '\0';
    kbLen = (uint8_t)strlen(kbBuffer);
    updateSuggestions();
    return true;
  }
  return false;
}
