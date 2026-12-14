#pragma once
#include <Arduino.h>
#include "lightos_config.h"

// Persistent user settings, stored in NVS flash (survive reboots).
struct Settings {
  String hostname = LIGHTOS_HOSTNAME_DEFAULT;
  String username = LIGHTOS_USERNAME_DEFAULT;
  String wifiSsid = "";
  String wifiPass = "";
  uint32_t clockEpoch = 0; // last saved wall-clock time (unix seconds)

  void load();
  void save();
  void wipe(); // factory reset of settings only
};

extern Settings g_settings;
