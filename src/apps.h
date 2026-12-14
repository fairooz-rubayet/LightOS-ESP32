#pragma once
#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

// Built-in applications ("programs" you can run from the shell with `run <name>`).
struct AppDef {
  const char *name;
  const char *desc;
  TaskFunction_t fn;
  bool foreground; // true = owns the console until it exits
};

const AppDef *apps_find(const String &name);
int apps_count();
const AppDef *apps_get(int i);
void apps_spawnForeground(const String &name, const String &arg = ""); // helper for the shell

// Calculator expression evaluator shared by the `calc` command and app.
double calc_eval(const String &expr, bool &ok);
