// FT3168 capacitive touch driver and gesture state machine

#pragma once
#include <Arduino.h>
#include "theme.h"

struct TouchCallbacks {
  void (*onTap)(int16_t x, int16_t y);
  void (*onDrag)(int16_t x, int16_t y, int16_t dx, int16_t dy);
  void (*onSwipeEnd)(int16_t totalDx, int16_t totalDy);
  void (*onLongPress)(int16_t x, int16_t y);
  void (*onActivity)();
};

void touchInit();
bool touchReadRaw(uint16_t &x, uint16_t &y);
void touchPoll(Screen activeScreen, bool screenOff, const TouchCallbacks &cb);
bool touchIsActive();
