#define HID_USB_ENABLE 1

#include <Arduino.h>
#include "hid_bridge.h"

#if HID_USB_ENABLE
  #include <USB.h>
  #include <USBHIDKeyboard.h>

  static USBHIDKeyboard kb;
  static bool started = false;
  static bool androidFix = false;
  static const uint32_t kMountWaitMs = 3000;

  extern "C" bool tud_mounted(void);

  static bool ensureUsbMounted() {
    if (!started) hidUsbBegin();
    if (tud_mounted()) return true;
    uint32_t t0 = millis();
    while (!tud_mounted() && (millis() - t0) < kMountWaitMs) delay(50);
    return tud_mounted();
  }

  static void usbTypeStr(const char *s) {
    if (!s) return;
    for (const char *p = s; *p; p++) {
      char c = *p;
      if ((uint8_t)c >= 128) continue;
      if (androidFix && (c == '@' || c == '"')) {
        kb.press(KEY_LEFT_SHIFT);
        kb.press(c == '@' ? '\'' : '2');
        delay(6);
        kb.releaseAll();
      } else {
        kb.write((uint8_t)c);
      }
    }
  }
#endif

extern "C" {

void hidUsbBegin() {
#if HID_USB_ENABLE
  if (started) return;
  kb.begin();
  USB.begin();
  started = true;
  delay(200);
#endif
}

void hidUsbPrint(const char *s) {
#if HID_USB_ENABLE
  if (!s || !ensureUsbMounted()) return;
  usbTypeStr(s);
#else
  (void)s;
#endif
}

void hidUsbQuickFill(const char *user, const char *pass) {
#if HID_USB_ENABLE
  if (!ensureUsbMounted()) return;
  usbTypeStr(user);
  delay(80);
  kb.write(KEY_TAB);
  delay(80);
  usbTypeStr(pass);
  delay(80);
  kb.write(KEY_RETURN);
#else
  (void)user;
  (void)pass;
#endif
}

void hidUsbReturn() {
#if HID_USB_ENABLE
  if (!started || !tud_mounted()) return;
  delay(60);
  kb.write(KEY_RETURN);
#endif
}

void hidUsbSetAndroidFix(int on) {
#if HID_USB_ENABLE
  androidFix = (on != 0);
#else
  (void)on;
#endif
}

int hidUsbMounted() {
#if HID_USB_ENABLE
  if (!started) hidUsbBegin();
  return tud_mounted() ? 1 : 0;
#else
  return 0;
#endif
}

int hidUsbCompiled() { return HID_USB_ENABLE; }

}
