// ColdType UI theme tokens, layout metrics, and screen contracts
// Derived from docs/svg/showcase.svg (pure black AMOLED + restrained #10B981)

#pragma once
#include <Arduino.h>
#include "vault_types.h"

// RGB565 color palette
#define C_BLACK       0x0000  // #000000 canvas
#define C_SURFACE     0x0882  // #0E1013 card and key fill
#define C_DIVIDER     0x18C4  // #181B20 1 px hairlines
#define C_BORDER      0x1905  // #1E2228 card border
#define C_BORDER_CTRL 0x5B2D  // #5E646E interactive border (>= 3:1 on black)
#define C_TEXT_MUTED  0x73D0  // #777B83 secondary hints (>= 4.9:1 on black)
#define C_TEXT_DIM    0xA514  // #A1A1AA secondary labels (7.4:1 on surface)
#define C_TEXT_SOFT   0xE73C  // #E4E4E7 primary labels
#define C_WHITE       0xFFFF  // #FFFFFF headings and icons
#define C_EMERALD     0x15D0  // #10B981 primary accent and ColdType keyhole
#define C_BTN_GREEN   0x03CA  // #047857 green button fill (5.48:1 with white text)
#define C_BTN_RED     0xD924  // #DC2626 red button fill (4.83:1 with white text)
#define C_ERROR       0xEA28  // #EF4444 alert text (paired with label)

// Layout metrics for 368x448 AMOLED
#define STATUS_H      38
#define NAV_H         44
#define SAFE_PAD      18
#define LIST_TOP      (STATUS_H + NAV_H)

// Screen states for navigation stack
enum Screen : uint8_t {
  SCR_LOCK = 0,
  SCR_PIN,
  SCR_HOME,
  SCR_LIST,
  SCR_DETAIL,
  SCR_ADD,
  SCR_GEN,
  SCR_SETTINGS,
  SCR_CHGPIN,
  SCR_DEVICES,
  SCR_WIFI
};

struct UserSettings {
  uint8_t brightness;
  bool    bleEnabled;
  bool    usbHidEnabled;
  char    pin[5];
  uint8_t autoLockSec;
  bool    androidFix;
};

// Shared app state and navigation API implemented in main.cpp
extern UserSettings settings;
extern bool         btConnected;
extern bool         usbReady;
extern bool         bleAuthorized;
extern bool         bleUserPaused;
extern SavedDevice  savedDevs[MAX_BLE_DEVICES];
extern uint8_t      savedDevCount;
extern char         connPeerId[18];
extern char         connPeerOta[24];
extern uint8_t      pinFails;
extern uint32_t     pinLockUntil;
extern uint32_t     shakeUntil;

void pushNav(Screen s);
void popNav();
void popToLock();
void drawAll();
void ledSet(uint32_t rgb, uint32_t ms = 250);

// HID dispatch & trusted BLE device registry
void typeViaHID(const char *s);
void quickFillViaHID(const char *user, const char *pass);
void returnViaHID();
void saveSettings();
int  devsFind(const char *addr);
void devsAdd(const char *addr, int type);
void devsRemove(uint8_t idx);
void devsSave();
void bleConnectGate();

// PIN lockout persistence
void     pinRegisterFail();
void     pinRegisterSuccess();
uint32_t pinLockRemaining();

// Screen modules
void drawLock();
void onTapLock(int16_t tx, int16_t ty);

void drawPin();
void onTapPin(int16_t tx, int16_t ty);
void pinSlideIn();
void pinTick();

void devicesInit();
void drawDevices();
void onTapDevices(int16_t tx, int16_t ty);
