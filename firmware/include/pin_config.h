// MaTouch ESP32-S3 1.8" AMOLED (FT3168) pinout
// Source: Makerfabs MaTouch V1.0 schematic (2024-08-05)
// MCU: ESP32-S3-R8 (16 MB QIO Flash, 8 MB OPI PSRAM)

#pragma once

// SH8601 368x448 AMOLED over QSPI
#define LCD_WIDTH       368
#define LCD_HEIGHT      448

#define LCD_CS          4    // O_CS
#define LCD_SCK         5    // O_CLK
#define LCD_SDIO0       7    // O_I0 (D0)
#define LCD_SDIO1       10   // O_I1 (D1)
#define LCD_SDIO2       11   // O_I2 (D2)
#define LCD_SDIO3       12   // O_I3 (D3)
#define LCD_RST         40   // O_RST (MTDO strap pin)
#define LCD_TE          6    // O_TE (tear effect)
#define LCD_EN          9    // O_PWR_EN: drive HIGH to power AMOLED

// FT3168 capacitive touch over I2C (addr 0x38)
#define IIC_SDA         2
#define IIC_SCL         1
#define TP_INT          13   // O_TP_INT
#define TP_RST          14   // O_TP_RST
#define FT3168_ADDR     0x38

// WS2812 addressable RGB LED
#define RGB_LED_PIN     3    // LED_2812
#define RGB_LED_COUNT   1

// Buttons
#define USER_BTN_PIN    8    // SW2 "Key" (active LOW)
#define BOOT_BTN_PIN    0    // SW4 (strapping pin)

// Native USB-OTG (fixed on ESP32-S3)
#define USB_DM          19
#define USB_DP          20
