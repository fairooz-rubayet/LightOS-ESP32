#pragma once
#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

// LightOS kernel: process table, task spawning, soft wall clock, boot banner.
// Processes are FreeRTOS tasks managed by this tiny kernel layer.

struct Proc {
  int id = -1;
  String name;
  TaskHandle_t handle = nullptr;
  bool foreground = false;
  bool running = false;
  uint32_t startedMs = 0;
};

void kernel_init();
void kernel_banner();

int  kernel_spawn(const String &name, TaskFunction_t fn, bool foreground,
                  void *arg = nullptr, uint32_t stackWords = 4096, int priority = 1);
bool kernel_kill(int id);
bool kernel_kill(const String &name);
Proc *kernel_find(const String &name);
bool kernel_fgRunning();            // true while a foreground app owns the console
String kernel_psString();           // formatted process table (for `ps` / `top`)
int  kernel_procCount();

// Soft wall clock (unix seconds). Set with `date <epoch>` in the shell,
// persisted to NVS roughly once a minute by the clock service.
uint32_t os_now();
void os_setNow(uint32_t epoch);
String os_dateString();             // "2026-12-15 12:34:56"
String os_chipString();             // e.g. "ESP32-D0WD (rev v1.0)"
