#include "display.h"
#include "lightos_config.h"

#if LIGHTOS_OLED
#include <Wire.h>
#include <U8g2lib.h>
static U8G2_SSD1306_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE);
#endif

static bool g_present = false;

bool display_init() {
#if LIGHTOS_OLED
  Wire.begin(LIGHTOS_OLED_SDA, LIGHTOS_OLED_SCL);
  Wire.beginTransmission(LIGHTOS_OLED_ADDR);
  bool ok = Wire.endTransmission() == 0;
  if (!ok) return false;
  u8g2.begin();
  u8g2.setFont(u8g2_font_6x10_tf);
  u8g2.clearBuffer();
  u8g2.drawStr(0, 12, "LightOS booting...");
  u8g2.sendBuffer();
  g_present = true;
  return true;
#else
  return false;
#endif
}

bool display_present() { return g_present; }

void display_status(const String &l1, const String &l2, const String &l3, const String &l4) {
#if LIGHTOS_OLED
  if (!g_present) return;
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_6x10_tf);
  u8g2.drawStr(0, 11, l1.c_str());
  u8g2.drawStr(0, 26, l2.c_str());
  u8g2.drawStr(0, 41, l3.c_str());
  u8g2.drawStr(0, 56, l4.c_str());
  u8g2.sendBuffer();
#else
  (void)l1; (void)l2; (void)l3; (void)l4;
#endif
}
