#include "theme.h"
#include "pin_config.h"
#include "gfx_engine.h"
#include "keyboard.h"
#include "storage/ffat_store.h"
#include <mbedtls/platform_util.h>
#include <string.h>

namespace {
constexpr int16_t kBoxY     = 90;
constexpr int16_t kBoxH     = 70;
constexpr int16_t kCardW    = LCD_WIDTH - 2 * SAFE_PAD;
constexpr int16_t kGenBtnX  = LCD_WIDTH - SAFE_PAD - 58;
constexpr int16_t kGenBtnY  = kBoxY + 26;
constexpr int16_t kNavBtnX  = LCD_WIDTH - SAFE_PAD - 44;
constexpr int16_t kNavBtnY  = STATUS_H + 6;

constexpr uint8_t kNumSteps = 5;
const char *const kLabels[kNumSteps] = {
  "Title *", "Username *", "Password *", "URL", "Note"
};

uint16_t   s_editingId  = 0;
PassRecord s_draft;
uint8_t    s_step       = 0;
bool       s_reqError   = false;
bool       s_saveError  = false;

char *fieldPtr(uint8_t step, size_t &maxBytes) {
  switch (step) {
    case 0: maxBytes = sizeof(s_draft.title);    return s_draft.title;
    case 1: maxBytes = sizeof(s_draft.username); return s_draft.username;
    case 2: maxBytes = sizeof(s_draft.password); return s_draft.password;
    case 3: maxBytes = sizeof(s_draft.url);      return s_draft.url;
    default: maxBytes = sizeof(s_draft.note);    return s_draft.note;
  }
}

void storeCurrentField() {
  size_t cap = 0;
  char *dst = fieldPtr(s_step, cap);
  strncpy(dst, kbBuffer, cap - 1);
  dst[cap - 1] = '\0';
}

void loadStepField(uint8_t step) {
  s_step = step;
  s_reqError = false;
  s_saveError = false;
  size_t cap = 0;
  kbSet(fieldPtr(step, cap));
}

bool saveRecord() {
  s_saveError = false;
  storeCurrentField();
  if (!s_draft.title[0] || !s_draft.username[0] || !s_draft.password[0]) {
    if (!s_draft.title[0])         loadStepField(0);
    else if (!s_draft.username[0]) loadStepField(1);
    else                           loadStepField(2);
    s_reqError = true;
    return false;
  }

  bool ok = false;
  uint16_t savedId = s_editingId;
  if (s_editingId == 0) {
    ok = dbAppend(s_draft);
    savedId = s_draft.id;
  } else {
    ok = dbUpdate(s_editingId, s_draft);
  }
  if (ok) {
    dbLoadIndex();
    buildList();
    if (s_editingId != 0) detailInit(savedId);
    ledSet(0x10B981, 200);
  } else {
    s_saveError = true;
    ledSet(0xEF4444, 220);
  }
  return ok;
}
} // namespace

void addClear() {
  mbedtls_platform_zeroize(&s_draft, sizeof(s_draft));
  s_editingId = 0;
  s_step = 0;
  s_reqError = false;
  s_saveError = false;
  kbClear();
}

void addInit() {
  addClear();
  loadStepField(0);
}

void addEditInit(uint16_t id) {
  addClear();
  if (dbLoadRecord(id, s_draft)) {
    s_editingId = id;
  }
  loadStepField(0);
}

void addPrefillPass(const char *pass) {
  if (!pass) return;
  strncpy(s_draft.password, pass, sizeof(s_draft.password) - 1);
  s_draft.password[sizeof(s_draft.password) - 1] = '\0';
}

void addNextField() {
  storeCurrentField();
  if (s_step < 3 && kbBuffer[0] == '\0') {
    s_reqError = true;
    drawAdd();
    return;
  }
  if (s_step + 1 < kNumSteps) {
    loadStepField(s_step + 1);
    drawAdd();
  } else if (saveRecord()) {
    addClear();
    popNav();
  } else {
    drawAdd();
  }
}

void drawAdd() {
  gfxClear(C_BLACK);
  gfxDrawStatusBar(true, settings.bleEnabled, btConnected, usbReady);
  gfxDrawNavBar(s_editingId ? "Edit Entry" : "Add Entry", true);

  gfxDrawCard(kNavBtnX, kNavBtnY, 44, 32, 8, C_BTN_GREEN, C_BTN_GREEN);
  gfxTextCenter(kNavBtnY + 10, "Save", 1, C_WHITE, kNavBtnX + 22);

  bool hasError = s_reqError || s_saveError;
  gfxDrawCard(SAFE_PAD, kBoxY, kCardW, kBoxH, 12, C_SURFACE,
              hasError ? C_ERROR : C_BORDER_CTRL);

  char stepHeader[36];
  snprintf(stepHeader, sizeof(stepHeader), "Step %u/%u  %s",
           (unsigned)(s_step + 1), (unsigned)kNumSteps, kLabels[s_step]);
  gfxTextAt(SAFE_PAD + 14, kBoxY + 10,
            s_saveError ? "Save failed" : stepHeader,
            1, hasError ? C_ERROR : C_TEXT_DIM);

  int16_t maxW = (s_step == 2) ? (kCardW - 86) : (kCardW - 28);
  const char *displayValue = kbBuffer[0] ? kbBuffer : (s_reqError ? "Required" : "Tap keys below...");
  uint16_t valueColor = kbBuffer[0] ? C_WHITE : (s_reqError ? C_ERROR : C_TEXT_DIM);
  gfxTextClipped(SAFE_PAD + 14, kBoxY + 34, displayValue, 2, valueColor, (uint16_t)maxW);

  if (s_step == 2) {
    gfxDrawCard(kGenBtnX, kGenBtnY, 46, 32, 8, C_BLACK, C_BORDER_CTRL);
    gfxTextCenter(kGenBtnY + 10, "Gen", 1, C_EMERALD, kGenBtnX + 23);
  } else {
    kbDrawSuggestions(KB_SUGG_Y);
  }

  kbDraw(KB_TOP_Y);
  gfxFlush();
}

void onTapAdd(int16_t tx, int16_t ty) {
  s_saveError = false;
  if (gfxHitBackButton(tx, ty)) {
    if (s_step > 0) {
      storeCurrentField();
      loadStepField(s_step - 1);
      drawAdd();
    } else {
      addClear();
      popNav();
    }
    return;
  }

  if (tx >= kNavBtnX && tx < kNavBtnX + 44 && ty >= kNavBtnY && ty < kNavBtnY + 32) {
    if (saveRecord()) {
      addClear();
      popNav();
    } else {
      drawAdd();
    }
    return;
  }

  if (s_step == 2 && tx >= kGenBtnX && tx < kGenBtnX + 46 &&
      ty >= kGenBtnY && ty < kGenBtnY + 32) {
    char generatedPass[20];
    generatorFillRandom(generatedPass, 17);
    kbSet(generatedPass);
    mbedtls_platform_zeroize(generatedPass, sizeof(generatedPass));
    drawAdd();
    return;
  }

  if ((s_step != 2 && kbHandleSuggestionTap(tx, ty, KB_SUGG_Y)) || kbHandleTap(tx, ty)) {
    drawAll();
  }
}
