# ColdType Architecture

Design notes for the ColdType firmware, storage layout, HID isolation, and hardware interfaces. For quick setup and the module table, see [README.md](../README.md).

---

## 1. Main Loop & Screen Stack

ColdType runs on a single non-blocking Arduino loop in [main.cpp](../firmware/src/main.cpp) at ~60 Hz (`16 ms` touch polling cadence), while TinyUSB and NimBLE service their radios on background FreeRTOS tasks.

- **Navigation stack:** `navStack[10]` tracks active screens (`pushNav`, `popNav`, `popToLock`). Returning from `SCR_DETAIL` back to `SCR_LIST` restores search query, favorite filter, and scroll position.
- **Zeroization on lock:** `popToLock()` (triggered manually, via `SW2`, or after `settings.autoLockSec` idle) clears decrypted record buffers, password/PIN scratch buffers, PSRAM index (`dbClearIndex()`), derived AES key (`aesVaultLock()`), and stops any active Wi-Fi SoftAP (`wifiPortalStop()`).
- **Double-buffered AMOLED rendering:** [gfx_engine.cpp](../firmware/src/ui/gfx_engine.cpp) renders full `368 × 448` frames into an OPI PSRAM `Arduino_Canvas` and pushes them over QSPI to the SH8601 display via `gfxFlush()`.

---

## 2. Touch State Machine

[touch_sm.cpp](../firmware/src/ui/touch_sm.cpp) polls the FT3168 over I2C (`0x38`) and translates raw touch samples into `TouchCallbacks`:

| Gesture | Condition | Handler |
|---|---|---|
| Tap | Release within `MAX_TAP_MS` without crossing `DRAG_THRESHOLD_PX` | `dispatchTap()` |
| Drag | Movement past `DRAG_THRESHOLD_PX` | `dispatchDrag()` (scroll / Home reorder) |
| Swipe / Release | Lift after drag (`SCR_LOCK` up, `SCR_PIN` down, inertia) | `dispatchSwipeEnd()` |
| Long press | Held `> 500 ms` on `SCR_HOME` without moving | `dispatchLongPress()` |

Reads outside `368 × 448` are discarded, noisy single-poll drops are debounced across 2 polls, and `25` consecutive I2C NACKs trigger a hardware `TP_RST` pulse recovery.

---

## 3. Encrypted Vault & PSRAM Index

[vault_types.h](../firmware/include/vault_types.h), [aes_vault.cpp](../firmware/src/crypto/aes_vault.cpp), and [ffat_store.cpp](../firmware/src/storage/ffat_store.cpp) manage on-flash storage:

- **Key derivation:** `aesVaultUnlock()` runs `mbedtls` PBKDF2-HMAC-SHA256 (`10,000` rounds with a `16`-byte TRNG salt from the `32`-byte `CTV1` `VaultHeader` in `/db.bin`) to derive the `256`-bit key.
- **Record encryption:** Each `256`-byte packed `PassRecord` is encrypted with AES-256-GCM using a fresh hardware-random `12`-byte IV (`esp_fill_random`) and `16`-byte authentication tag (`EncryptedRecord` = `284 B` on flash).
- **In-RAM search index:** Unlocking loads up to `30,000` compact `64`-byte `ListItem` structs (`~1.9 MB` in `8 MB` OPI PSRAM) so virtual scrolling and search filtering never scan FFat per frame.
- **PIN lockout:** Failed PIN attempts increment `pinf` in NVS, surviving power cycles with `30s -> 60s -> 2m -> 5m` backoff.

---

## 4. Dual HID Isolation & BLE Pairing Gate

`USBHIDKeyboard.h` (TinyUSB) and `BleKeyboard.h` (NimBLE) both define `KEY_*` macros and `KeyReport`. Including them in the same translation unit causes compile collisions, so ColdType separates them behind an `extern "C"` boundary in [hid_bridge.h](../firmware/src/hid/hid_bridge.h):

- [hid_usb.cpp](../firmware/src/hid/hid_usb.cpp): waits on `tud_mounted()` so USB chargers never trigger phantom typing, and applies the Android `@`/`"` layout toggle when enabled.
- [hid_ble.cpp](../firmware/src/hid/hid_ble.cpp): uses `NimBLE-Arduino@1.4.3` and `patch_ble_lib.py` (`USE_NIMBLE`, Just-Works bonding, RemoteWake `0x03`). Conservative `40 ms` key hold / `120 ms` gap prevents dropped key-up packets on fast BLE hosts.
- **On-device pairing gate:** `bleConnectGate()` blocks BLE keystrokes until accepted on screen; bonded peers save to NVS (`SavedDevice`, up to `8` hosts) for one-tap reconnect.

---

## 5. Wi-Fi Captive Portal

[wifi_portal.cpp](../firmware/src/portal/wifi_portal.cpp) starts a 1-client `ColdType-Setup` SoftAP with a TRNG WPA2 password and 6-digit gate code, pausing BLE (`hidBleEnd()`) and capping TX power (`WIFI_POWER_8_5dBm`) to share the 2.4 GHz radio cleanly. Requests pass through `dbIndex()`, `dbLoadRecord()`, `dbAppend()`, `dbUpdate()`, and `dbDelete()`, keeping `/db.bin` encrypted at rest and stopping automatically after 3 minutes idle or on vault lock.

---

## 6. Hardware Wiring & Enclosure

ColdType uses the off-the-shelf MaTouch ESP32-S3 1.8" AMOLED (`MTEA18FT`), leaving only the `3.7 V` LiPo pack (`1.25 mm` 2-pin JST on `J4`) wired off-board inside a `45.5 × 58.5 × 17.0 mm` split PLA shell (`cad/coldtype_case.step`, `cad/stl/*.stl`). See [wiring_diagram.svg](img/wiring_diagram.svg) and [schematic.png](img/schematic.png).
