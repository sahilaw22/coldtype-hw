#include "theme.h"
#include "pin_config.h"
#include "gfx_engine.h"
#include <esp_random.h>
#include <mbedtls/platform_util.h>
#include <string.h>

namespace {
constexpr int16_t kCardW  = LCD_WIDTH - 2 * SAFE_PAD;
constexpr int16_t kBoxY   = 92;
constexpr int16_t kBoxH   = 82;
constexpr int16_t kLenY   = 184;
constexpr int16_t kLenH   = 48;
constexpr int16_t kOptY   = 242;
constexpr int16_t kOptH   = 44;
constexpr int16_t kActY   = 296;
constexpr int16_t kActH   = 48;
constexpr int16_t kSaveY  = 354;
constexpr int16_t kSaveH  = 50;

uint8_t s_len        = 16;
bool    s_upper      = true;
bool    s_digits     = true;
bool    s_symbols    = true;
char    s_pass[36]   = {0};

const char kLower[]  = "abcdefghijkmnpqrstuvwxyz";
const char kUpper[]  = "ABCDEFGHJKLMNPQRSTUVWXYZ";
const char kDigits[] = "23456789";
const char kSym[]    = "!@#$%&*+-_=?";

void fillRandom(char *dst, size_t count) {
  char pool[96];
  size_t plen = 0;
  auto appendPool = [&](const char *s) {
    size_t n = strlen(s);
    if (plen + n < sizeof(pool)) {
      memcpy(pool + plen, s, n);
      plen += n;
    }
  };
  appendPool(kLower);
  if (s_upper)   appendPool(kUpper);
  if (s_digits)  appendPool(kDigits);
  if (s_symbols) appendPool(kSym);

  for (size_t i = 0; i < count; i++) {
    dst[i] = pool[esp_random() % plen];
  }
  dst[count] = '\0';
}

void regenerate() {
  uint8_t target = s_len;
  if (target > sizeof(s_pass) - 1) target = sizeof(s_pass) - 1;
  fillRandom(s_pass, target);
}
}

void generatorFillRandom(char *out, size_t maxLen) {
  if (!out || maxLen < 2) return;
  size_t n = s_len;
  if (n >= maxLen) n = maxLen - 1;
  fillRandom(out, n);
}

void generatorInit() {
  if (!s_pass[0]) regenerate();
}

void generatorClear() {
  mbedtls_platform_zeroize(s_pass, sizeof(s_pass));
}

void drawGenerator() {
  gfxClear(C_BLACK);
  gfxDrawStatusBar(true, settings.bleEnabled, btConnected, usbReady);
  gfxDrawNavBar("Generate", true);

  gfxDrawCard(SAFE_PAD, kBoxY, kCardW, kBoxH, R_CARD, C_SURFACE, C_BORDER);
  gfxTextAt(SAFE_PAD + 16, kBoxY + 14, "HARDWARE TRNG", 1, C_EMERALD);
  if (strlen(s_pass) <= 22) {
    gfxTextCenter(kBoxY + 38, s_pass, 2, C_WHITE);
  } else {
    char line1[23];
    memcpy(line1, s_pass, 22);
    line1[22] = '\0';
    gfxTextCenter(kBoxY + 32, line1, 2, C_WHITE);
    mbedtls_platform_zeroize(line1, sizeof(line1));
    gfxTextCenter(kBoxY + 54, s_pass + 22, 2, C_WHITE);
  }

  gfxDrawCard(SAFE_PAD, kLenY, kCardW, kLenH, R_CARD, C_SURFACE, C_BORDER);
  char lenTxt[20];
  snprintf(lenTxt, sizeof(lenTxt), "Length: %u", (unsigned)s_len);
  gfxTextAt(SAFE_PAD + 16, kLenY + 16, lenTxt, 2, C_WHITE);

  gfxDrawCard(240, kLenY + 7, 46, 34, 17, C_BLACK, C_BORDER);
  gfxTextCenter(kLenY + 16, "-", 2, C_WHITE, 263);
  gfxDrawCard(296, kLenY + 7, 46, 34, 17, C_BLACK, C_BORDER);
  gfxTextCenter(kLenY + 16, "+", 2, C_WHITE, 319);

  int16_t chipW = (kCardW - 16) / 3;
  struct Chip { const char *lbl; bool on; };
  Chip chips[3] = { { "A-Z", s_upper }, { "0-9", s_digits }, { "!@#", s_symbols } };
  for (int i = 0; i < 3; i++) {
    int16_t cx = SAFE_PAD + i * (chipW + 8);
    gfxDrawCard(cx, kOptY, chipW, kOptH, kOptH / 2, C_SURFACE, chips[i].on ? C_EMERALD : C_BORDER);
    gfxCanvas()->fillCircle(cx + 16, kOptY + kOptH / 2, 4, chips[i].on ? C_EMERALD : C_TEXT_MUTED);
    gfxTextAt(cx + 28, kOptY + 15, chips[i].lbl, 2, chips[i].on ? C_WHITE : C_TEXT_DIM);
  }

  int16_t halfW = (kCardW - 12) / 2;
  gfxDrawCard(SAFE_PAD, kActY, halfW, kActH, kActH / 2, C_SURFACE, C_BORDER);
  gfxTextCenter(kActY + 16, "Refresh", 2, C_WHITE, SAFE_PAD + halfW / 2);

  int16_t typeX = SAFE_PAD + halfW + 12;
  gfxDrawCard(typeX, kActY, halfW, kActH, kActH / 2, C_SURFACE, C_BORDER);
  gfxTextCenter(kActY + 16, "Type HID", 2, C_WHITE, typeX + halfW / 2);

  gfxDrawCard(SAFE_PAD, kSaveY, kCardW, kSaveH, kSaveH / 2, C_BTN_GREEN, C_BTN_GREEN);
  gfxTextCenter(kSaveY + 17, "Use in Entry", 2, C_WHITE);
  gfxFlush();
}

void onTapGenerator(int16_t tx, int16_t ty) {
  if (gfxHitBackButton(tx, ty)) {
    popNav();
    return;
  }
  if (tx < SAFE_PAD || tx >= SAFE_PAD + kCardW) return;

  if (ty >= kBoxY && ty < kBoxY + kBoxH) {
    regenerate();
    drawGenerator();
    return;
  }

  if (ty >= kLenY && ty < kLenY + kLenH) {
    if (tx >= 236 && tx < 290 && s_len > 8) {
      s_len -= 2;
      regenerate();
      drawGenerator();
    } else if (tx >= 292 && s_len < 32) {
      s_len += 2;
      regenerate();
      drawGenerator();
    }
    return;
  }

  if (ty >= kOptY && ty < kOptY + kOptH) {
    int16_t chipW = (kCardW - 16) / 3;
    int col = (tx - SAFE_PAD) / (chipW + 8);
    if (col == 0)      s_upper   = !s_upper;
    else if (col == 1) s_digits  = !s_digits;
    else if (col == 2) s_symbols = !s_symbols;
    regenerate();
    drawGenerator();
    return;
  }

  if (ty >= kActY && ty < kActY + kActH) {
    int16_t halfW = (kCardW - 12) / 2;
    if (tx < SAFE_PAD + halfW) {
      regenerate();
      drawGenerator();
    } else if (tx >= SAFE_PAD + halfW + 12) {
      typeViaHID(s_pass);
    }
    return;
  }

  if (ty >= kSaveY && ty < kSaveY + kSaveH) {
    addInit();
    addPrefillPass(s_pass);
    pushNav(SCR_ADD);
  }
}
