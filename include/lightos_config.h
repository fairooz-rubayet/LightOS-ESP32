#pragma once
// LightOS for ESP32 - central configuration.
// Everything a user normally needs to tweak lives in this one header.

#define LIGHTOS_NAME        "LightOS"
#define LIGHTOS_CODENAME    "Feather"
#define LIGHTOS_VERSION     "1.0.0"
#define LIGHTOS_SHELL_NAME  "lightsh"

#define LIGHTOS_SERIAL_BAUD 115200

// Built-in status LED pin (most ESP32 dev boards use GPIO 2).
#ifndef LIGHTOS_LED_PIN
#define LIGHTOS_LED_PIN     2
#endif

// Optional SSD1306 OLED (enabled by the `esp32-oled` PlatformIO env).
#ifndef LIGHTOS_OLED
#define LIGHTOS_OLED        0
#endif
#define LIGHTOS_OLED_SDA    21
#define LIGHTOS_OLED_SCL    22
#define LIGHTOS_OLED_ADDR   0x3C

#define LIGHTOS_MAX_PROCS        10
#define LIGHTOS_MAX_LINE         255
#define LIGHTOS_RAMFS_MAX_FILES  24
#define LIGHTOS_RAMFS_MAX_BYTES  (48 * 1024)
#define LIGHTOS_CAT_MAX_BYTES    (16 * 1024)

#define LIGHTOS_HOSTNAME_DEFAULT "lightos"
#define LIGHTOS_USERNAME_DEFAULT "guest"
#define LIGHTOS_PREFS_NAMESPACE  "lightos"
