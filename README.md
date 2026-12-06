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

> **ColdType** is an offline, AES-256 hardware password manager for the Makerfabs MaTouch ESP32-S3 1.8" AMOLED board. Pick an entry on the screen and it types your credentials over **USB-C HID** or **Bluetooth LE HID** without host software, browser extensions, or a cloud account. *(WIP: firmware builds cleanly; waiting on hardware to test on-board.)*

<p align="center">
  <img src="docs/svg/showcase.svg" alt="ColdType on-device UI preview — Lock, Vault, and Detail screens" width="100%" />
  <br /><sub><i>On-device UI concept · 368 × 448 AMOLED · AES-256 · USB-C &amp; BLE HID</i></sub>
</p>

---

## Hardware Target

| Subsystem | MaTouch ESP32-S3 1.8" AMOLED (FT3168) |
|---|---|
| **MCU & Memory** | ESP32-S3-R8, 16 MB QIO Flash (`3 MB APP / 9.9 MB FFat`), 8 MB OPI PSRAM |
| **Display** | 1.8" SH8601 AMOLED (`368 × 448` over QSPI) |
| **Touch** | FT3168 capacitive touch (`I2C`, `0x38`) |
| **I/O & Power** | WS2812 RGB LED (`GPIO 3`), User button (`GPIO 8`), Boot (`GPIO 0`), USB-C OTG, 3.7 V LiPo |
