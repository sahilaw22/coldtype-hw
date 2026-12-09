---
title: "ColdType"
github: "https://github.com/sahilaw22/coldtype-hw"
description: "Offline AES-256 ESP32-S3 AMOLED pocket password manager (USB-C & BLE HID)."
created_at: "2026-12-05"
total_time: "6.0h"
---

# December 5, 2026: Pinout & PlatformIO setup

Dont have the board on my desk yet since im doing the design review first before ordering parts with the Fabricate grant. Today I went through the Makerfabs MaTouch V1.0 scematic, wrote down the pins, and got PlatformIO compileing for ESP32-S3.

Couple things from the schematic were easy to miss when setting up `firmware/include/pin_config.h`:

- `GPIO 9` (`LCD_EN` / `O_PWR_EN`) powers the SH8601 AMOLED panel itself, so if u forget to pull it `HIGH` at boot the screen just stays black even if QSPI runs.
- `GPIO 40` (`LCD_RST`) is also the `MTDO` strapping pin, works fine after boot tho.
- Touch (`FT3168`, `0x38`) sits on I2C (`SDA=2`, `SCL=1`, `INT=13`, `RST=14`), and the WS2812 LED is on `GPIO 3`.

![MaTouch ESP32-S3 V1.0 schematic pinout](docs/img/schematic.png)

For `firmware/platformio.ini` I pinned ESP32 Arduino core `2.0.16` (`espressif32@6.7.0`) instead of 3.x because `NimBLE-Arduino@1.4.3` and Makerfabs `Arduino_GFX-1.3.7` break on 3.x. Also made `firmware/partitions_16MB.csv` for the `3 MB` app / `9.9 MB` `ffat` layout (`0x300000` for `app0`/`app1`, `0x9E0000` for `ffat`).

Hit one annoying issue when adding `-DARDUINO_USB_MODE=0` in `build_flags` for TinyUSB OTG: every file started throwing `"ARDUINO_USB_MODE" redefined` warnings because `esp32-s3-devkitc-1.json` already sets `-DARDUINO_USB_MODE=1`. Put `build_unflags = -DARDUINO_USB_MODE=1` and the warnings went away.

Added a small `main.cpp` (Serial info + WS2812 heartbeat) and `pio run` builds fine. Will flash and test once the board arrives.

![Windows PowerShell pio run build log](docs/img/build_setup.png)

**Total time spent: 3.4h**

# December 6, 2026: Display driver, touch & PIN screen

Today I added the display driver, touch state machine, and the first two screens (`Lock` and `PIN`) so the UI flow is ready when parts get here.

To drive the 368x448 SH8601 AMOLED over QSPI I grabbed Makerfabs' `Arduino_GFX-1.3.7` fork because the normal upstream version doesnt have `Arduino_SH8601` or `Display_Brightness()`. When I compiled it, `Arduino_TFT.cpp` failed on a random `#include "pin_config.h"` on line 9. Adding `-I include` to `build_flags` in `firmware/platformio.ini` pointed it to `firmware/include/pin_config.h` without needing to touch the library itself.

For the UI (`firmware/include/theme.h` and `firmware/src/ui/gfx_engine.cpp`), I followed my `docs/svg/showcase.svg` layout instead of heavy glow effects: pure `#000000` background, `#0E1013` dark cards, `#10B981` only for the ColdType logo and main `OK` button, and `#5E646E` key borders so everything stays readable on black.

![Lock and PIN screen layout](docs/img/lock_pin_ui.png)

In `firmware/src/ui/touch_sm.cpp`, `FT3168` reads go through a 2-poll debounce, an out-of-range check (`< 368x448`), and an auto `TP_RST` pulse if I2C NACKs 25 times straight. `main.cpp` handles `pushNav()`, `popNav()`, `popToLock()`, and saves failed PIN count (`pinf`) in NVS so the `30s -> 60s -> 2m -> 5m` lockout stays across reboots.

`pio run` compiles cleanly with `Arduino_GFX @ 1.3.7` (`9.6%` RAM, `11.9%` flash), ready to flash when parts arrive.

![Windows PowerShell display and PIN build log](docs/img/build_display.png)

**Total time spent: 2.6h**
