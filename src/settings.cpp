#include "settings.h"
#include "lightos_config.h"
#include <Preferences.h>

Settings g_settings;
static Preferences prefs;

void Settings::load() {
  if (!prefs.begin(LIGHTOS_PREFS_NAMESPACE, true)) return;
  hostname   = prefs.getString("host", LIGHTOS_HOSTNAME_DEFAULT);
  username   = prefs.getString("user", LIGHTOS_USERNAME_DEFAULT);
  wifiSsid   = prefs.getString("ssid", "");
  wifiPass   = prefs.getString("pass", "");
  clockEpoch = prefs.getUInt("epoch", 0);
  prefs.end();
}

void Settings::save() {
  if (!prefs.begin(LIGHTOS_PREFS_NAMESPACE, false)) return;
  prefs.putString("host", hostname);
  prefs.putString("user", username);
  prefs.putString("ssid", wifiSsid);
  prefs.putString("pass", wifiPass);
  prefs.putUInt("epoch", clockEpoch);
  prefs.end();
}

void Settings::wipe() {
  if (!prefs.begin(LIGHTOS_PREFS_NAMESPACE, false)) return;
  prefs.clear();
  prefs.end();
  hostname = LIGHTOS_HOSTNAME_DEFAULT;
  username = LIGHTOS_USERNAME_DEFAULT;
  wifiSsid = "";
  wifiPass = "";
  clockEpoch = 0;
}
