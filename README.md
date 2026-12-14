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
  <a href="https://github.com/sahilaw22/coldtype-hw/actions/workflows/build.yml"><img src="https://github.com/sahilaw22/coldtype-hw/actions/workflows/build.yml/badge.svg" alt="Build CI" /></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/License-MIT-10B981" alt="MIT License" /></a>
  <a href="#code-layout"><img src="https://img.shields.io/badge/Vault-30%2C000%20entries-181B20" alt="Vault capacity" /></a>
</p>

> **ColdType** is an offline hardware password manager for the Makerfabs MaTouch ESP32-S3 1.8" AMOLED board. Unlock it with a PIN, tap an entry, and it types straight into your computer or phone over **USB-C** or **Bluetooth** like a real keyboard. No host app, no browser plugin, no cloud sync. *(Firmware already builds cleanly under PlatformIO and GitHub Actions CI, and the 3D shell, wiring diagram, and BOM are ready; real-board bring-up and test prints start once parts arrive.)*

<p align="center">
  <img src="docs/svg/showcase.svg" alt="ColdType on-device UI preview: Lock, Vault, and Detail screens" width="100%" />
  <br /><sub><i>Mockups of the Lock, Vault, and Detail screens on the 368 × 448 AMOLED</i></sub>
</p>

---

## How it compares

| | **ColdType** | Cloud manager | Browser autofill |
|---|:---:|:---:|:---:|
| Where secrets live | On-device flash (`AES-256-GCM`) | Remote server | Browser profile |
| Needs an account | No | Yes | Yes |
| Needs host software | No | Yes | Yes |
| Works on any OS over HID | Yes | No | No |
| Usable fully offline | Yes | No | No |
| Open firmware + case CAD | Yes | No | No |

---

## What it does

- **USB-C & BLE keyboard typing:** Shows up as a standard HID keyboard over USB-C (`TinyUSB`) and Bluetooth LE (`NimBLE`), and both can stay active together.
- **Encrypted flash vault:** Derives a 256-bit key from your PIN (`PBKDF2-HMAC-SHA256`, `10,000` rounds) and encrypts every record in `/db.bin` with `AES-256-GCM`.
- **Fast PSRAM scrolling:** Keeps a compact `64 B` index per entry in `8 MB` OPI PSRAM (up to `30,000` entries) so searching and scrolling never hit flash.
- **Persistent PIN lockout:** Failed PINs trigger `30 s -> 60 s -> 2 m -> 5 m` delays saved in NVS so unplugging does not clear the timer.
- **BLE approval gate:** A paired phone or laptop cannot receive keystrokes until you unlock ColdType and tap `Accept` (or `Reject` / `Block 5 Min`).
- **One-tap Auto-Login & field typing:** Tap Username, Password (first tap reveals, second tap types), URL, or run `Auto-Login` (`username -> Tab -> password -> Enter`).
- **6x5 touch keyboard & hardware TRNG:** Add or search entries on screen using a 4-layer 6-column keyboard with word suggestions, or generate random passwords from `esp_random()`.
- **Local Wi-Fi import/export portal:** Spin up a temporary 1-client `ColdType-Setup` SoftAP protected by a fresh TRNG Wi-Fi password and 6-digit gate code to load Chrome/CSV exports from a browser.
- **Small quality-of-life touches:** Long-press Home tiles to drag-reorder them (saved in NVS) and flip `Android @ Fix` in Settings if `@` types as `"` on UK/Android layouts.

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

## Using it

1. Tap the Lock screen (or swipe up) and enter your PIN (starts at `1234`, change it in **Settings -> Change PIN**).
2. Open **Passwords**, filter with the 6x5 keyboard or favorites chip, and tap an entry.
3. For **USB-C**, just plug ColdType into a data port and tap any field or **Auto-Login**. For **Bluetooth**, turn on **Bluetooth HID** in Settings, pair `ColdType` from your phone or PC, unlock the screen, and tap **Accept** on the prompt.
4. Passwords stay masked until tapped once, then type on the second tap. Enable **Settings -> Android @ Fix** if your phone swaps `@` and `"`.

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

- **Outer shell:** `45.5 × 58.5 × 17.0 mm` split PLA enclosure (`10.0 mm` bezel top, `7.0 mm` base) held together by `4× M2 × 8 mm` countersunk screws from the bottom.
- **Fit & buttons:** `43.5 × 47.45 × 3.8 mm` mid-frame board mount, `26.8 × 40.3 × 6.0 mm` lower pocket for a `150-250 mAh` LiPo, plus printed `SW1` slider and `SW2` button actuators.
- **Print & BOM:** `5` STL parts in [cad/stl/](cad/stl/), full STEP assembly [coldtype_case.step](cad/coldtype_case.step) (includes MaTouch PCB, `3.7 V` LiPo, and shell solids), and public [Onshape CAD source](https://cad.onshape.com/documents/3bb1aa8a78c122d8775f7df3/w/c6e5dbbab6c06b1d743d8747/e/15910ca2393a619dcce78f0f) (`17.96 cm³` / ~25 g PLA at `0.2 mm` layer height). Total BOM cost in [bom.csv](bom.csv) is **`$46.55 USD`** with shipping.

<p align="center">
  <img src="docs/img/model_render.png" alt="ColdType 3D enclosure render and dimensions" width="49%" />
  <img src="docs/img/cad_exploded.png" alt="ColdType assembled and exploded 3D enclosure stack" width="49%" />
</p>

---

## Wiring & Architecture

Only the `3.7 V` LiPo is wired off-board (`1.25 mm` 2-pin JST into `J4`, routed past `SW1` on `+ VBAT` and `- GND`). Everything else (`1.8"` AMOLED, `FT3168` touch, `USB1`, `SW2` on `GPIO 8`, and `TP4054` charger) sits directly on the MaTouch PCB.

<p align="center">
  <img src="docs/img/wiring_diagram.svg" alt="ColdType off-board 3.7 V LiPo wiring diagram" width="100%" />
</p>

- Architecture notes: [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md)
- Board pinout schematic: [docs/img/schematic.png](docs/img/schematic.png)
- Build log: [JOURNAL.md](JOURNAL.md)

---

## Under the hood

### Separating USB and BLE HID
`USBHIDKeyboard.h` (TinyUSB) and `BleKeyboard.h` (NimBLE) define the same `KEY_*` macros and `KeyReport` struct, so including both in one file breaks compilation. Keeping [hid_usb.cpp](firmware/src/hid/hid_usb.cpp) and [hid_ble.cpp](firmware/src/hid/hid_ble.cpp) as separate translation units behind [hid_bridge.h](firmware/src/hid/hid_bridge.h) lets both link together cleanly. On BLE, `bleConnectGate()` keeps typing disabled until you approve the peer on screen:

```mermaid
sequenceDiagram
    participant Host
    participant ColdType
    participant User
    Host->>ColdType: BLE connect
    Note over ColdType: Typing stays blocked
    ColdType->>User: Show peer MAC (after PIN unlock)
    User-->>ColdType: Accept / Reject / Block 5 Min
    Note over ColdType: Only Accept enables HID reports
    ColdType->>Host: Type requested field
```

### Vault layout & Wi-Fi radio sharing
`/db.bin` starts with a `32`-byte `CTV1` header (`16`-byte TRNG salt included), followed by `284`-byte `EncryptedRecord` blocks (`12 B` IV + `256 B` `PassRecord` ciphertext + `16 B` GCM tag). Locking the screen calls `mbedtls_platform_zeroize` on the derived AES key, record buffers, and PSRAM index. When you open the Wi-Fi portal, `wifiPortalStart()` temporarily turns off BLE (`hidBleEnd()`) and caps TX power at `WIFI_POWER_8_5dBm` so a small LiPo pack will not brown out, then restarts BLE on exit or after 3 minutes idle.

### Security notes
- `/db.bin` stays encrypted at rest with AES-256-GCM keyed from your PIN, brute-force lockouts (`pinf`) survive reboots in NVS, and SoftAP imports go through `ffat_store` without writing plaintext to flash.
- Hardware Flash Encryption and Secure Boot v2 eFuses are not burned yet, and real board flash/HID tests are still waiting on physical parts, so treat this as a hobbyist hardware build and change the default `1234` PIN immediately.

---

## Quick Start (PlatformIO)

1. Pin **ESP32 Arduino core `2.0.16`** (`espressif32@6.7.0` in [platformio.ini](firmware/platformio.ini)) and drop Makerfabs' `Arduino_GFX-1.3.7` fork from `MaTouch-ESP32-S3-AMOLED-with-Touch-1.8-FT3168` into `.pio/libdeps/matouch_esp32s3/Arduino_GFX`.
2. `build_flags` includes `-I include` so `Arduino_TFT.cpp`'s `#include "pin_config.h"` picks up [pin_config.h](firmware/include/pin_config.h), and `extra_scripts = pre:scripts/patch_ble_lib.py` enables `USE_NIMBLE` and Just-Works bonding inside `ESP32 BLE Keyboard` automatically.
3. Build from `firmware/` (same setup [.github/workflows/build.yml](.github/workflows/build.yml) runs in CI):

```powershell
pio run
```

---

## Code layout

Custom double-buffered QSPI AMOLED rendering (`Arduino_Canvas` in PSRAM), debounced `FT3168` gestures, AES-256-GCM flash storage, USB-C/BLE HID modules, and SoftAP import portal:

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

---

## License

[MIT](LICENSE)
