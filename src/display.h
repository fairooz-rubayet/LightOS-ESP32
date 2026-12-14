#pragma once
#include <Arduino.h>

// Display abstraction.
// The serial terminal is always the main display. When built with the
// `esp32-oled` PlatformIO env (LIGHTOS_OLED=1) an SSD1306 128x64 OLED on
// I2C (default pins SDA=21, SCL=22) shows a live status screen.

bool display_init();        // probes + initialises OLED if compiled in
bool display_present();     // true when an OLED was found at boot
void display_status(const String &l1, const String &l2, const String &l3, const String &l4);
