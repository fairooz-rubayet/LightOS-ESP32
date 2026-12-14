#pragma once
#include <Arduino.h>

// Background system services started by the kernel at boot.
void services_start();

// Wi-Fi manager (used by services + the `wifi` shell command).
bool wifi_connect(const String &ssid, const String &pass, uint32_t timeoutMs = 10000);
void wifi_disconnect();
bool wifi_connected();
String wifi_statusString();
String wifi_ipString();
