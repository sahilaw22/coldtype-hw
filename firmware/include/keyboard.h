#pragma once
#include <Arduino.h>

static constexpr size_t KB_MAX_LEN = 63;
static constexpr int16_t KB_TOP_Y  = 204;
static constexpr int16_t KB_SUGG_Y = 168;

extern char    kbBuffer[KB_MAX_LEN + 1];
extern uint8_t kbLen;
extern uint8_t kbLayer;

void kbClear();
void kbSet(const char *s);
void kbDraw(int16_t topY = KB_TOP_Y);
bool kbHandleTap(int16_t tx, int16_t ty);
void kbDrawSuggestions(int16_t y = KB_SUGG_Y);
bool kbHandleSuggestionTap(int16_t tx, int16_t ty, int16_t y = KB_SUGG_Y);
