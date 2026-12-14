#include "services.h"
#include "lightos_config.h"
#include "kernel.h"
#include "console.h"
#include "settings.h"
#include "display.h"
#include <WiFi.h>

// ---------------------------------------------------------- LED heartbeat
static void ledTask(void *) {
  uint32_t last = 0;
  while (true) {
    uint32_t now = millis();
    if (now - last >= 2000) { // double-blink every 2 seconds
      last = now;
      digitalWrite(LIGHTOS_LED_PIN, HIGH); delay(60);
      digitalWrite(LIGHTOS_LED_PIN, LOW);  delay(120);
      digitalWrite(LIGHTOS_LED_PIN, HIGH); delay(60);
      digitalWrite(LIGHTOS_LED_PIN, LOW);
    }
    delay(20);
  }
}

// ---------------------------------------------------------- clock + OLED
static void clockTask(void *) {
  uint32_t lastSave = 0, lastOled = 0;
  while (true) {
    uint32_t now = millis();
    if (now - lastSave >= 60000) { // persist wall clock ~1/min (NVS wear friendly)
      lastSave = now;
      g_settings.clockEpoch = os_now();
      g_settings.save();
    }
    if (display_present() && now - lastOled >= 1000) {
      lastOled = now;
      char l3[24], l4[24];
      snprintf(l3, sizeof(l3), "Heap %uKB", (unsigned)(ESP.getFreeHeap() / 1024));
      snprintf(l4, sizeof(l4), "IP %s", wifi_connected() ? wifi_ipString().c_str() : "-");
      display_status(g_settings.hostname,
                     "up " + String(now / 1000) + "s",
                     String(l3), String(l4));
    }
    delay(250);
  }
}

// ---------------------------------------------------------- Wi-Fi
bool wifi_connect(const String &ssid, const String &pass, uint32_t timeoutMs) {
  if (!ssid.length()) return false;
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid.c_str(), pass.length() ? pass.c_str() : nullptr);
  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < timeoutMs) delay(100);
  return WiFi.status() == WL_CONNECTED;
}

void wifi_disconnect() {
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
}

bool wifi_connected() { return WiFi.status() == WL_CONNECTED; }
String wifi_ipString() { return wifi_connected() ? WiFi.localIP().toString() : "0.0.0.0"; }

String wifi_statusString() {
  if (wifi_connected()) {
    char buf[160];
    snprintf(buf, sizeof(buf), "WiFi connected to \"%s\"  IP %s  RSSI %d dBm",
             WiFi.SSID().c_str(), WiFi.localIP().toString().c_str(), (int)WiFi.RSSI());
    return String(buf);
  }
  if (g_settings.wifiSsid.length())
    return "WiFi not connected (saved SSID: \"" + g_settings.wifiSsid + "\")";
  return "WiFi off / not configured -- use: wifi connect <ssid> [password]";
}

static void wifiTask(void *) {
  // Auto-connect with the saved credentials, then keep the link up.
  if (g_settings.wifiSsid.length()) wifi_connect(g_settings.wifiSsid, g_settings.wifiPass, 15000);
  uint32_t lastCheck = 0;
  while (true) {
    uint32_t now = millis();
    if (now - lastCheck >= 10000) {
      lastCheck = now;
      if (!wifi_connected() && g_settings.wifiSsid.length())
        wifi_connect(g_settings.wifiSsid, g_settings.wifiPass, 8000); // silent reconnect
    }
    delay(500);
  }
}

void services_start() {
  kernel_spawn("led",    ledTask,   false, nullptr, 2048, 1);
  kernel_spawn("clock",  clockTask, false, nullptr, 3072, 1);
  kernel_spawn("wifimgr", wifiTask, false, nullptr, 4096, 1);
}
