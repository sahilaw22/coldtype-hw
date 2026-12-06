/*
 * ColdType hardware bring-up
 * Serial chip info + WS2812 heartbeat on GPIO 3.
 */

#include <Arduino.h>
#include <Adafruit_NeoPixel.h>
#include "pin_config.h"

static Adafruit_NeoPixel statusLed(RGB_LED_COUNT, RGB_LED_PIN, NEO_GRB + NEO_KHZ800);

static uint32_t lastLogMs = 0;
static uint8_t  breath    = 8;
static int8_t   breathDir = 1;

void setup() {
  Serial.begin(115200);
  delay(250);

  Serial.println("\n[ColdType] booting...");
  Serial.printf("Chip: %s rev %d | CPU: %lu MHz\n",
                ESP.getChipModel(),
                ESP.getChipRevision(),
                (unsigned long)ESP.getCpuFreqMHz());
  Serial.printf("Flash: %lu MB | PSRAM: %lu bytes (free %lu)\n",
                (unsigned long)(ESP.getFlashChipSize() / (1024UL * 1024UL)),
                (unsigned long)ESP.getPsramSize(),
                (unsigned long)ESP.getFreePsram());

  pinMode(USER_BTN_PIN, INPUT_PULLUP);

  statusLed.begin();
  statusLed.clear();
  statusLed.show();
}

void loop() {
  breath += breathDir;
  if (breath >= 48 || breath <= 4) {
    breathDir = -breathDir;
  }

  statusLed.setBrightness(breath);
  statusLed.setPixelColor(0, statusLed.Color(16, 185, 129));
  statusLed.show();

  uint32_t now = millis();
  if (now - lastLogMs >= 1000) {
    lastLogMs = now;
    Serial.printf("[ColdType] uptime=%lus btn=%d\n",
                  (unsigned long)(now / 1000UL),
                  digitalRead(USER_BTN_PIN));
  }

  delay(25);
}
