---
title: "ColdType"
github: "https://github.com/sahilaw22/coldtype-hw"
description: "Offline AES-256 ESP32-S3 AMOLED pocket password manager (USB-C & BLE HID)."
created_at: "2026-12-05"
total_time: "3.4h"
---

# December 5, 2026: Mapping the MaTouch schematic & fighting PlatformIO USB flags

I don't have the board yet since I'm submitting the design review before ordering parts with the Fabricate grant. Today I went through the Makerfabs MaTouch V1.0 schematic, mapped out the pins, and got PlatformIO compiling for the ESP32-S3.

A few things in the schematic were easy to miss while writing `firmware/include/pin_config.h`:

- `GPIO 9` (`LCD_EN` / `O_PWR_EN`) powers the SH8601 AMOLED panel, so it has to be driven `HIGH` on boot or the screen stays dark even when QSPI is active.
- `GPIO 40` (`LCD_RST`) doubles as the `MTDO` strapping pin, which is fine after boot.
- Touch (`FT3168`, `0x38`) is on I2C (`SDA=2`, `SCL=1`, `INT=13`, `RST=14`), and the WS2812 LED is on `GPIO 3`.

![MaTouch ESP32-S3 V1.0 schematic pinout](docs/img/schematic.png)

For `firmware/platformio.ini`, I pinned ESP32 Arduino core `2.0.16` (`espressif32@6.7.0`) instead of 3.x because `NimBLE-Arduino@1.4.3` and Makerfabs' `Arduino_GFX-1.3.7` fork break on 3.x. I also added `firmware/partitions_16MB.csv` for the `3 MB` app / `9.9 MB` `ffat` split (`0x300000` for `app0`/`app1` and `0x9E0000` for `ffat`).

I ran into one annoying warning when setting `-DARDUINO_USB_MODE=0` in `build_flags` for TinyUSB OTG: every file threw `"ARDUINO_USB_MODE" redefined` because `esp32-s3-devkitc-1.json` already defines `-DARDUINO_USB_MODE=1`. Adding `build_unflags = -DARDUINO_USB_MODE=1` cleared the warnings.

With `pin_config.h` and a minimal `main.cpp` (Serial info + WS2812 heartbeat), `pio run` compiles cleanly. I'll flash and test it on the board once parts arrive.

![Windows PowerShell pio run build log](docs/img/pio_build.png)

**Total time spent: 3.4h**
