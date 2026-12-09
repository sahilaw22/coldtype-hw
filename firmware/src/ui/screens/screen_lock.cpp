#include "theme.h"
#include "gfx_engine.h"
#include "pin_config.h"

void drawLock() {
  gfxClear(C_BLACK);
  gfxDrawStatusBar(false, settings.bleEnabled, btConnected, usbReady);
  gfxDrawColdTypeLogo(LCD_WIDTH / 2, 188);
  gfxTextCenter(350, "Tap to unlock", 2, C_TEXT_MUTED);
  gfxFlush();
}

void onTapLock(int16_t /*tx*/, int16_t /*ty*/) {
  pushNav(SCR_PIN);
}
