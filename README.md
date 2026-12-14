<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/svg/coldtype-wordmark-dark.svg" />
    <img alt="ColdType" src="docs/svg/coldtype-wordmark.svg" width="360" />
  </picture>
</p>

<p align="center">
  <b>A tiny device that types your password.</b>
</p>

<p align="center">
  <img src="https://img.shields.io/badge/MCU-ESP32--S3--R8-10B981?logo=espressif&logoColor=white" alt="ESP32-S3" />
  <img src="https://img.shields.io/badge/Build-PlatformIO-F5822A?logo=platformio&logoColor=white" alt="PlatformIO" />
  <img src="https://img.shields.io/badge/Language-C%2B%2B-00599C?logo=cplusplus&logoColor=white" alt="C++" />
</p>

> **ColdType** is an offline, AES-256 hardware password manager for the Makerfabs MaTouch ESP32-S3 1.8" AMOLED board. Pick an entry on the screen and it types your credentials over **USB-C HID** or **Bluetooth LE HID** without host software, browser extensions, or a cloud account. *(WIP: firmware, 3D enclosure CAD/STLs, and BOM are complete; CI build check, wiring docs, and on-board hardware tests are next.)*

<p align="center">
  <img src="docs/svg/showcase.svg" alt="ColdType on-device UI preview: Lock, Vault, and Detail screens" width="100%" />
  <br /><sub><i>Mockups of the Lock, Vault, and Detail screens on the 368 × 448 AMOLED</i></sub>
</p>

---

## Screen flow

```mermaid
flowchart LR
    L["Lock<br/>Tap or swipe up"] <--> P["PIN Entry<br/>4-digit + backoff"]
    P --> H["Home (2x2)<br/>Long-press reorder"]
    H <--> LS["Passwords<br/>6x5 Search + Fav"]
    LS <--> DT["Detail<br/>Type / Auto-Login"]
    DT <--> ED["Add / Edit<br/>5-step form"]
    H <--> GN["Generate<br/>esp_random TRNG"]
    GN --> ED
    H <--> ST["Settings<br/>Reset / Brightness"]
    ST <--> DV["Devices<br/>Trusted BLE hosts"]
    ST <--> CP["Change PIN<br/>dbRekey AES vault"]
    ST <--> WP["Wi-Fi Portal<br/>SoftAP CSV / JSON"]
```

---

## Hardware Target

| Subsystem | MaTouch ESP32-S3 1.8" AMOLED (FT3168) |
|---|---|
| **MCU & Memory** | ESP32-S3-R8, 16 MB QIO Flash (`3 MB APP / 9.9 MB FFat`), 8 MB OPI PSRAM |
| **Display** | 1.8" SH8601 AMOLED (`368 × 448` over QSPI) |
| **Touch** | FT3168 capacitive touch (`I2C`, `0x38`) |
| **I/O & Power** | WS2812 RGB LED (`GPIO 3`), User button (`GPIO 8`), Boot (`GPIO 0`), USB-C OTG, 3.7 V LiPo |

---

## Enclosure & BOM

- **Outer shell:** `45.5 × 58.5 × 17.0 mm` split PLA enclosure (`10.0 mm` bezel top, `7.0 mm` base) secured by `4× M2 × 8 mm` countersunk screws from underneath.
- **Internal clearances:** `43.5 × 47.45 × 3.8 mm` mid-frame board mount, `26.8 × 40.3 × 6.0 mm` lower LiPo pocket, plus printed `SW1` power slider and `SW2` user button actuators.
- **Print volume & BOM:** `5` STL parts in [cad/stl/](cad/stl/) plus full assembly [coldtype_case.step](cad/coldtype_case.step) (`17.96 cm³` / ~25 g PLA at `0.2 mm` layer height). Total cost in [bom.csv](bom.csv) is **`$46.55 USD`** including shipping.

<p align="center">
  <img src="docs/img/model_render.png" alt="ColdType 3D enclosure render and dimensions" width="49%" />
  <img src="docs/img/cad_exploded.png" alt="ColdType assembled and exploded 3D enclosure stack" width="49%" />
</p>

---

## Quick Start (PlatformIO)

1. Pin **ESP32 Arduino core `2.0.16`** (`espressif32@6.7.0` in [platformio.ini](firmware/platformio.ini)) and install Makerfabs' `Arduino_GFX-1.3.7` fork from `MaTouch-ESP32-S3-AMOLED-with-Touch-1.8-FT3168` into `.pio/libdeps/matouch_esp32s3/Arduino_GFX`.
2. `build_flags` passes `-I include` so `Arduino_TFT.cpp`'s `#include "pin_config.h"` resolves directly to [pin_config.h](firmware/include/pin_config.h). `extra_scripts = pre:scripts/patch_ble_lib.py` automatically enables `USE_NIMBLE` and Just-Works bonding inside `ESP32 BLE Keyboard`.
3. Build from `firmware/`:

```powershell
pio run
```

---

## Code layout

- **PSRAM double-buffered UI:** `gfx_engine` draws `#000000` / `#0E1013` / `#10B981` frames into an `Arduino_Canvas` in OPI PSRAM and flushes complete frames over QSPI to the SH8601 panel.
- **Debounced capacitive touch:** `touch_sm` bounds-checks reads (`368 × 448`), filters single-poll spikes with a 2-poll debounce, and pulses `TP_RST` after 25 consecutive I2C NACKs.
- **AES-256-GCM vault & PSRAM index:** `aes_vault` derives a 256-bit key from the PIN via PBKDF2-HMAC-SHA256 (`10,000` rounds, 16-byte TRNG salt) and encrypts `256`-byte `PassRecord` entries in `/db.bin` (`284 B` with IV + GCM tag). On unlock, `ffat_store` loads `64`-byte `ListItem` entries into OPI PSRAM (`~1.9 MB` for `30,000` entries); locking zeroes both key and index.
- **Persistent PIN backoff:** Failed attempts increment `pinf` in NVS (`30s -> 60s -> 2m -> 5m`) and re-arm the lockout timer across power cycles.
- **Isolated dual HID & pairing gate:** `hid_usb.cpp` (TinyUSB) and `hid_ble.cpp` (NimBLE 1.4.3) compile separately behind `extern "C"` [hid_bridge.h](firmware/src/hid/hid_bridge.h) so `KEY_*` macros never collide. BLE types nothing until accepted on-device via `bleConnectGate()`, and trusted bonded hosts save to NVS (`SavedDevice`).
- **Vault UI, 6x5 keyboard & TRNG:** All core screens share `gfx_engine` and a 4-layer 6-column on-screen keyboard with prefix autocomplete (`keyboard.cpp`). Home tiles reorder on long-press (saved to NVS), `screen_list` keeps query/favorite/scroll state across `Detail` back navigation, `screen_generator` pulls hardware randomness from `esp_random()`, and `screen_change_pin` + PIN-gated Factory Reset keep NVS and `/db.bin` in sync.
- **Captive Wi-Fi import/export portal:** `wifi_portal` spins up an isolated 1-client SoftAP (`ColdType-Setup`) with a fresh TRNG WPA2 password and 6-digit gate code, pauses BLE while active so 2.4 GHz TX stays within battery headroom (`8.5 dBm`), serves `PORTAL_HTML` from flash, and routes Chrome/custom CSV import, edit, delete, and export through `ffat_store` so `/db.bin` stays AES-256-GCM encrypted.

| File | What it does |
|---|---|
| [platformio.ini](firmware/platformio.ini) | ESP32-S3-R8 config (core `2.0.16`, OPI PSRAM, `-I include`, `pre:` patch script) |
| [patch_ble_lib.py](firmware/scripts/patch_ble_lib.py) | Enables `USE_NIMBLE`, Just-Works bonding, and RemoteWake flags in `BleKeyboard` |
| [partitions_16MB.csv](firmware/partitions_16MB.csv) | `3 MB` app slots (`app0`/`app1`) and `9.9 MB` `ffat` vault partition |
| [pin_config.h](firmware/include/pin_config.h) | MaTouch V1.0 GPIO map (SH8601 QSPI, FT3168 I2C, WS2812, buttons) |
| [theme.h](firmware/include/theme.h) | Monochrome + `#10B981` RGB565 tokens and screen contracts |
| [keyboard.h](firmware/include/keyboard.h) | 6x5 touch keyboard API, active buffer, and suggestion strip coordinates |
| [vault_types.h](firmware/include/vault_types.h) | Packed `PassRecord` (`256 B`), `ListItem` (`64 B`), `VaultHeader` (`32 B`), `EncryptedRecord` (`284 B`), `SavedDevice` (`43 B`) |
| [hid_bridge.h](firmware/src/hid/hid_bridge.h) | C ABI boundary separating USB-C HID and BLE HID headers |
| [hid_usb.cpp](firmware/src/hid/hid_usb.cpp) | TinyUSB `USBHIDKeyboard` wrapper, `tud_mounted()` wait, Android `@`/`"` swap |
| [hid_ble.cpp](firmware/src/hid/hid_ble.cpp) | NimBLE `BleKeyboard` wrapper, 40/120 ms report pacing, cached peer handle ops |
| [aes_vault.cpp](firmware/src/crypto/aes_vault.cpp) | `mbedtls` PBKDF2-HMAC-SHA256 key derivation and AES-256-GCM encrypt/decrypt |
| [ffat_store.cpp](firmware/src/storage/ffat_store.cpp) | Encrypted `/db.bin` store, PSRAM search index, and atomic re-keying |
| [gfx_engine.cpp](firmware/src/ui/gfx_engine.cpp) | PSRAM double-buffered canvas, QSPI flush, nav/status bars, logo |
| [touch_sm.cpp](firmware/src/ui/touch_sm.cpp) | FT3168 2-poll debounce, I2C NACK recovery, tap/drag/swipe/long-press |
| [keyboard.cpp](firmware/src/ui/keyboard.cpp) | 4-layer 6x5 grid keyboard (`ABC`, `123`, `SYM`) and prefix word suggestions |
| [screen_lock.cpp](firmware/src/ui/screens/screen_lock.cpp) | Lock screen with centered ColdType mark and tap-to-unlock |
| [screen_pin.cpp](firmware/src/ui/screens/screen_pin.cpp) | 4-digit PIN pad, slide-in, wrong-PIN text, and lockout timer |
| [screen_home.cpp](firmware/src/ui/screens/screen_home.cpp) | 2x2 vault home grid with long-press drag reorder saved to NVS |
| [screen_list.cpp](firmware/src/ui/screens/screen_list.cpp) | Virtual-scroll entry list, inline search, favorites chip, inertia scroll |
| [screen_detail.cpp](firmware/src/ui/screens/screen_detail.cpp) | Username/password reveal & type, one-tap `Auto-Login`, `Edit`, and `Delete` modal |
| [screen_generator.cpp](firmware/src/ui/screens/screen_generator.cpp) | Hardware `esp_random()` password generator with length and charset toggles |
| [screen_add.cpp](firmware/src/ui/screens/screen_add.cpp) | 5-step Add/Edit entry form with TRNG `Gen` shortcut and validation |
| [screen_settings.cpp](firmware/src/ui/screens/screen_settings.cpp) | Live BLE/USB toggles, brightness slider, HID test, Device Info, PIN-gated Reset |
| [screen_change_pin.cpp](firmware/src/ui/screens/screen_change_pin.cpp) | 3-step current/new/confirm PIN flow triggering `dbRekey()` on `/db.bin` |
| [screen_devices.cpp](firmware/src/ui/screens/screen_devices.cpp) | Trusted BLE device list, connect/disconnect pause, and bond removal |
| [screen_wifi.cpp](firmware/src/ui/screens/screen_wifi.cpp) | SoftAP credential view (`ColdType-Setup`, WPA2 key, 6-digit code) and stop button |
| [portal_html.h](firmware/src/portal/portal_html.h) | Flash-resident web UI for portal gate unlock, CRUD, and Chrome/custom CSV import |
| [wifi_portal.h](firmware/src/portal/wifi_portal.h) | Public SoftAP lifecycle, status accessors, and idle-timeout loop interface |
| [wifi_portal.cpp](firmware/src/portal/wifi_portal.cpp) | Captive DNS + HTTP endpoints backed by decrypted `ffat_store` helpers |
| [main.cpp](firmware/src/main.cpp) | `pushNav` / `popNav` / `popToLock`, BLE gate, HID routing, NVS lockout |
