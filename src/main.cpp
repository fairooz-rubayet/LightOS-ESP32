#include <Arduino.h>
#include "kernel.h"
#include "shell.h"

// LightOS entry point: boot the kernel, then hand the console to lightsh.
void setup() {
  kernel_init();
  shell_run(); // never returns (PID 1)
}

void loop() {
  vTaskDelay(pdMS_TO_TICKS(1000)); // unreachable; shell_run() owns the main task
}
