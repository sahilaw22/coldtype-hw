---
title: "ColdType"
github: "https://github.com/sahilaw22/coldtype-hw"
description: "Offline AES-256 ESP32-S3 AMOLED pocket password manager (USB-C & BLE HID)."
created_at: "2026-12-05"
total_time: "20.0h"
---

# December 5, 2026: Pinout & PlatformIO setup

Dont have the board on my desk yet since im finishing up the firmware, 3D case, and BOM first before ordering parts with the Fabricate grant. Today I went through the Makerfabs MaTouch V1.0 scematic, wrote down the pins, and got PlatformIO compileing for ESP32-S3.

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

# December 9, 2026: Display driver, touch & PIN screen

Today I added the display driver, touch state machine, and the first two screens (`Lock` and `PIN`) so the UI flow is ready when parts get here.

To drive the 368x448 SH8601 AMOLED over QSPI I grabbed Makerfabs' `Arduino_GFX-1.3.7` fork because the normal upstream version doesnt have `Arduino_SH8601` or `Display_Brightness()`. When I compiled it, `Arduino_TFT.cpp` failed on a random `#include "pin_config.h"` on line 9. Adding `-I include` to `build_flags` in `firmware/platformio.ini` pointed it to `firmware/include/pin_config.h` without needing to touch the library itself.

For the UI (`firmware/include/theme.h` and `firmware/src/ui/gfx_engine.cpp`), I followed my `docs/svg/showcase.svg` layout instead of heavy glow effects: pure `#000000` background, `#0E1013` dark cards, `#10B981` only for the ColdType logo and main `OK` button, and `#5E646E` key borders so everything stays readable on black.

![Lock and PIN screen layout](docs/img/lock_pin_ui.png)

In `firmware/src/ui/touch_sm.cpp`, `FT3168` reads go through a 2-poll debounce, an out-of-range check (`< 368x448`), and an auto `TP_RST` pulse if I2C NACKs 25 times straight. `main.cpp` handles `pushNav()`, `popNav()`, `popToLock()`, and saves failed PIN count (`pinf`) in NVS so the `30s -> 60s -> 2m -> 5m` lockout stays across reboots.

`pio run` compiles cleanly with `Arduino_GFX @ 1.3.7` (`9.6%` RAM, `11.9%` flash), ready to flash when parts arrive.

![Windows PowerShell display and PIN build log](docs/img/build_display.png)

**Total time spent: 2.6h**

# December 10, 2026: Encrypted vault & PSRAM index

Finished the encrypted storage layer today using `mbedtls` (PBKDF2-HMAC-SHA256 + AES-256-GCM) and an in-PSRAM search index so the UI never has to scan flash while scrolling.

Every entry is a packed `256`-byte `PassRecord`, encrypted with a fresh hardware-random 12-byte IV (`esp_fill_random`) and a 16-byte GCM auth tag (`284` bytes total on flash in `/db.bin` after a 32-byte `CTV1` header + 16-byte salt). At unlock, `main.cpp` derives the 256-bit key from the PIN and loads compact `64`-byte `ListItem` entries into OPI PSRAM (`30,000` entries use ~1.9 MB out of 8 MB). Locking wipes both the key and the PSRAM index with `mbedtls_platform_zeroize`.

![Encrypted vault and PSRAM index diagram](docs/img/vault_crypto.png)

Also guarded against an annoying ESP32 `FFat` quirk: opening `/db.bin` with `"a"` fails silently when the file doesnt exist yet, so `dbLoadOrCreateHeader` creates the header in `"w"` mode first before `dbAppend` opens with `"a"`. Updates, deletes, and PIN re-keying (`dbRekey`) rewrite cleanly through `/db_tmp.bin`.

`static_assert(sizeof(PassRecord) == 256)` and `pio run` both pass cleanly (`9.9%` RAM, `14.0%` flash). Will verify real flash read/write dumps once the board arrives.

![Windows PowerShell vault build log](docs/img/build_vault.png)

**Total time spent: 2.9h**

# December 11, 2026: Isolated USB-C + BLE HID & pairing gate

Hooked up both typing paths today: native USB-C HID (`TinyUSB`) and Bluetooth LE HID (`NimBLE-Arduino @ 1.4.3` + `ESP32 BLE Keyboard`), plus the on-device pairing gate and trusted devices screen.

Trying to include `USBHIDKeyboard.h` and `BleKeyboard.h` in the same file blows up immediately because both libraries `#define` `KEY_TAB`, `KEY_RETURN`, and their own `KeyReport` struct. Putting `hid_usb.cpp` and `hid_ble.cpp` in separate translation units behind an `extern "C"` header (`firmware/src/hid/hid_bridge.h`) keeps the headers completely isolated while `typeViaHID()` in `main.cpp` dispatches to every ready transport.

Also wanted `pio run` to work on a clean checkout without manually editing files inside `.pio/libdeps`, so I added `extra_scripts = pre:scripts/patch_ble_lib.py`. Before PlatformIO compiles, it enables `#define USE_NIMBLE` in `BleKeyboard.h` (which halves RAM vs Bluedroid and lets USB-OTG coexist) and switches `setSecurityAuth(true, true, true)` to `setSecurityAuth(true, false, true)` plus `hidInfo(0x00, 0x03)` so Just-Works bonding and iOS reconnects work without passkey prompts.

![Isolated USB-C and BLE HID pairing gate architecture](docs/img/hid_gate.png)

On the BLE path I kept keystroke timing conservative (`40 ms` hold, single-report `kb.release()`, `120 ms` gap) so fast host intervals dont drop key-up packets and cause stuck repeating characters, and cached the peer connection handle once per connect instead of polling `getPeerDevices()` per frame. `bleConnectGate()` blocks typing until you tap `ACCEPT`, `REJECT`, or `BLOCK 5 MIN` on the 368x448 screen, and accepted bonded hosts save to NVS (`SavedDevice`, 8 slots max) for `screen_devices.cpp`.

`pio run` links `USB @ 2.0.0`, `NimBLE-Arduino @ 1.4.3`, and `ESP32 BLE Keyboard` cleanly with zero `KEY_*` collisions (`13.4%` RAM / `43,840 B`, `22.2%` flash / `699,225 B`). Real host typing tests on PC and Android wait until the board gets here.

![Windows PowerShell dual HID build log](docs/img/build_hid.png)

**Total time spent: 3.3h**

# December 12, 2026: Core vault screens, 6x5 keyboard & TRNG generator

Built out all the main vault screens today (`screen_home`, `screen_list`, `screen_detail`, `screen_generator`, `screen_add`, `screen_settings`, `screen_change_pin`) plus the shared 6-column keyboard in `firmware/src/ui/keyboard.cpp`.

Fitting a full typing keyboard on a 368px wide screen is super tight if you try a 10-key QWERTY layout, so I stuck with a 6x5 grid (`52x42` keys across 4 character layers: lowercase, uppercase, numbers/common symbols, and brackets) plus a small prefix suggestion strip right above it. That gives generous touch targets that line up with the `18px` safe padding and still leave `18px` at the bottom for the rounded AMOLED corners.

For the UI flow (`docs/img/screen_flow.png`), I matched `docs/svg/showcase.svg` with `#0E1013` monochrome cards for the 2x2 Home grid and saved my green (`#047857`) and red (`#DC2626`) fills with white text strictly for action buttons like `Auto-Login`, `Save`, `Use in Entry`, and `Delete`. Long-pressing any Home tile lets you drag-reorder slots and writes the layout to NVS (`horder`), while locking clears decrypted records, password buffers, and PIN scratch memory with `mbedtls_platform_zeroize`.

![ColdType core screen navigation and 6x5 keyboard wireframe](docs/img/screen_flow.png)

A couple small things caught me while compiling: `ListItem` in PSRAM keeps things at 64 bytes by holding `title`, `folder`, and `favorite` instead of `username` (which lives encrypted inside `PassRecord` in `/db.bin`), so I tuned `screen_list.cpp` to show `folder` subtitles when present instead of hitting flash during list scrolling. Also kept delete and factory reset confirmations non-blocking instead of looping inside `touchReadRaw`, so `bleTick()` and auto-lock keep running cleanly even while a dialog is open.

`pio run` links everything cleanly (`13.6%` RAM / `44,616 B`, `22.9%` flash / `719,457 B` inside the 3 MB app slot). Wi-Fi import captive portal is left cleanly stubbed in `Settings` for the next milestone, and real on-screen tap/drag feel will be verified as soon as the board arrives.

![Windows PowerShell core screens build log](docs/img/build_screens.png)

**Total time spent: 2.4h**

# December 13, 2026: Wi-Fi SoftAP import/export portal

Added the local Wi-Fi import and export portal (`firmware/src/portal/portal_html.h`, `wifi_portal.h`, `wifi_portal.cpp`, and `firmware/src/ui/screens/screen_wifi.cpp`) so bulk Chrome/CSV imports and edits can happen from a phone browser without touching cloud sync.

One key difference from an unencrypted setup showed up right away while wiring `/list` and `/export`: since `/db.bin` holds a 32-byte `VaultHeader` followed by AES-256-GCM `EncryptedRecord` blocks, reading the file directly would only stream ciphertext. Routing every endpoint through `dbIndex()`, `dbLoadRecord()`, `dbAppend()`, `dbUpdate()`, and `dbDelete()` keeps flash encrypted at rest while zeroizing temporary `PassRecord` copies right after formatting JSON/CSV chunks.

To avoid browning out the 2.4 GHz radio on small LiPo packs, `wifiPortalStart()` pauses BLE (`hidBleEnd()`) while the SoftAP is live, caps TX power at `WIFI_POWER_8_5dBm`, limits `ColdType-Setup` to 1 client with fresh TRNG WPA2 credentials + a 6-digit gate code, and restores BLE when `wifiPortalStop()` exits or hits the 3-minute idle timeout. `popToLock()` also stops the SoftAP so auto-lock never leaves Wi-Fi running.

Caught a couple layout details while checking the screens on the `368x448` AMOLED: consolidating the Wi-Fi credentials into one hairline-divided `#0E1013` card (`y=96..342`) with `20-24px` concentric card corners (`R_CARD`, `R_MODAL`) and full capsule pill buttons (`r = h / 2`) filled out the screen cleanly above the bottom corners (`Turn Off Wi-Fi` at `y=362..412`) with zero empty black space. Carried the same rounded-card, hairline-divider, and pill-button style across `screen_home`, `screen_list`, `screen_detail`, `screen_generator`, `screen_add`, `screen_settings`, `screen_change_pin`, `screen_devices`, `screen_pin`, `keyboard`, and `PORTAL_HTML` (`portal_preview.png`).

![ColdType Wi-Fi portal screen, Verify Access gate, and Passwords portal dock showcase](docs/img/portal_preview.png)

`pio run` links Wi-Fi, `DNSServer`, `WebServer`, NimBLE, TinyUSB, and `Arduino_GFX` with zero project warnings (`20.3%` RAM / `66,600 B`, `36.6%` flash / `1,152,333 B`, well inside the 3 MB app slot). Captive DNS popup and phone CSV transfers will be verified once hardware arrives.

![Windows PowerShell Wi-Fi portal build log](docs/img/build_portal.png)

**Total time spent: 1.8h**

# December 14, 2026: 3D enclosure CAD & hardware BOM

Finished packaging the pocket enclosure CAD assembly (`cad/coldtype_case.step`, public [Onshape document](https://cad.onshape.com/documents/3bb1aa8a78c122d8775f7df3/w/c6e5dbbab6c06b1d743d8747/e/15910ca2393a619dcce78f0f), and 5 STL parts under `cad/stl/`) and verified all part pricing and links in `bom.csv`.

Checked the STL mesh dimensions directly before locking the split case dimensions: `top_cover.stl` (`45.5 x 58.5 x 10.0 mm`, `7.00 cm3`) and `bottom_plate.stl` (`45.5 x 58.5 x 7.0 mm`, `9.14 cm3`) join cleanly around `mid_plate.stl` (`43.5 x 47.45 x 3.8 mm`, `1.64 cm3`) using `4x M2 x 8 mm` countersunk screws from the bottom face. The lower recess measures `26.8 x 40.3 x 6.0 mm`, leaving plenty of room for a 150-250 mAh 3.7 V LiPo pack + 1.25 mm 2-pin pigtail, while `power_switch.stl` (`8.94 x 6.50 x 8.54 mm`) and `key_button.stl` (`6.90 x 3.80 x 3.00 mm`) bring the onboard `SW1` slide switch and `SW2` user button out flush with the bezel.

![ColdType full 3D enclosure model and fit specs](docs/img/model_render.png)

![ColdType assembled and exploded enclosure stack](docs/img/cad_exploded.png)

Laid out all 5 printable STLs flat on a single 0.2 mm Black PLA build plate (`17.96 cm3` total, ~25 g with skirt/brim, ~1h 18m print time without supports).

![ColdType 0.2 mm PLA slicer preview](docs/img/slicer_preview.png)

Put together the full `bom.csv` with direct vendor links: MaTouch ESP32-S3 AMOLED (`$21.90`), 3.7 V 150 mAh LiPo (`$5.95`), 1.25 mm JST pigtail (`$0.75`), 4x M2 screws (`$0.75`), pro-rated Black PLA (`$0.25`), USB-C data cable (`$4.95`), plus `$12.00` shipping for a **`$46.55 USD`** total.

Also mapped out the off-board power connection (`docs/img/wiring_diagram.svg` checked cleanly in headless Chrome): the 3.7 V LiPo plugs straight into MaTouch `J4` over a 1.25 mm 2-pin JST cable (`+ Red / VBAT`, `- Black / GND`), while USB-C (`USB1`), `SW1`, `SW2` (`GPIO 8`), AMOLED (`GPIO 9`), and `TP4054` stay on-board. Wrote up the module layout in `docs/ARCHITECTURE.md`, added an MIT `LICENSE`, and wired `.github/workflows/build.yml` (sparse-cloning Makerfabs' `Arduino_GFX-1.3.7` fork before `pio run`). Will print the shell, test real board/battery fit, and flash firmware once grant hardware arrives.

![ColdType off-board battery wiring diagram](docs/img/wiring_diagram.svg)

**Total time spent: 3.6h**
