#include "console.h"
#include "lightos_config.h"
#include <stdarg.h>

void con_init() {
  Serial.begin(LIGHTOS_SERIAL_BAUD);
  unsigned long t0 = millis();
  while (!Serial && millis() - t0 < 1500) delay(10); // wait for USB serial on native-USB boards
}

void con_print(const String &s) { Serial.print(s); }
void con_println(const String &s) { Serial.println(s); }

void con_printf(const char *fmt, ...) {
  char buf[512];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  Serial.print(buf);
}

void con_clear() { Serial.print("\033[2J\033[H"); }
void con_home()  { Serial.print("\033[H"); }
bool con_available() { return Serial.available() > 0; }

int con_readChar(int timeoutMs) {
  if (timeoutMs < 0) {
    while (!Serial.available()) delay(2);
    return Serial.read();
  }
  unsigned long t0 = millis();
  while (!Serial.available()) {
    if (millis() - t0 >= (unsigned long)timeoutMs) return -1;
    delay(1);
  }
  return Serial.read();
}

// Blocking line input with echo + backspace editing. Used by interactive apps
// (editor, calculator, settings). The shell has its own editor with history.
bool con_readLine(String &out, const String &prompt) {
  out = "";
  if (prompt.length()) Serial.print(prompt);
  while (true) {
    int c = con_readChar(-1);
    if (c == '\r' || c == '\n') {
      Serial.println();
      return true;
    }
    if (c == 3) { // Ctrl-C cancels the line
      Serial.println("^C");
      out = "";
      return false;
    }
    if (c == 8 || c == 127) { // Backspace
      if (out.length()) {
        out.remove(out.length() - 1);
        Serial.print("\b \b");
      }
      continue;
    }
    if (c >= 32 && c < 127 && (int)out.length() < LIGHTOS_MAX_LINE) {
      out += (char)c;
      Serial.write(c);
    }
  }
}
