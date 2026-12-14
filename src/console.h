#pragma once
#include <Arduino.h>

// Serial console: the primary "monitor + keyboard" of this computer.
// Any VT100 terminal (PlatformIO monitor, PuTTY, screen, Arduino Serial
// Monitor at 115200 baud) shows ANSI colours, cursor movement and prompts.

void con_init();
void con_print(const String &s);
void con_println(const String &s = "");
void con_printf(const char *fmt, ...);
void con_clear();                 // ANSI clear screen + home
void con_home();                  // ANSI cursor home (used by full-screen apps)
int  con_readChar(int timeoutMs = -1);  // -1 = block forever, else ms; -1 ret = timeout/EOF
bool con_readLine(String &out, const String &prompt = ""); // blocking line editor (echo, backspace)
bool con_available();
