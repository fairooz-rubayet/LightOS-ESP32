#include "kernel.h"
#include "lightos_config.h"
#include "console.h"
#include "settings.h"
#include "vfs.h"
#include "display.h"
#include "services.h"
#include <time.h>

static Proc g_procs[LIGHTOS_MAX_PROCS];
static uint32_t g_epochBase = 0;      // wall clock at boot (unix s)
static uint32_t g_bootOffsetMs = 0;   // millis() value at boot

struct SpawnCtx {
  TaskFunction_t fn = nullptr;
  void *arg = nullptr;
  Proc *proc = nullptr;
};
static SpawnCtx g_ctx[LIGHTOS_MAX_PROCS];

static void trampoline(void *p) {
  SpawnCtx *ctx = (SpawnCtx *)p;
  if (ctx && ctx->fn) ctx->fn(ctx->arg);
  if (ctx && ctx->proc) { ctx->proc->running = false; ctx->proc->handle = nullptr; }
  vTaskDelete(nullptr);
}

static const char *LOGO =
  "\r\n"
  "   _     _       _     ___  ____  \r\n"
  "  | |   (_) __ _| |_  / _ \\/ ___| \r\n"
  "  | |   | |/ _` | __|| | | \\___ \\ \r\n"
  "  | |___| | (_| | |_ | |_| |___) |\r\n"
  "  |_____|_|\\__,_|\\__| \\___/|____/ \r\n";

void kernel_banner() {
  con_clear();
  con_print(String(LOGO));
  con_printf("\033[1m%s %s\033[0m (\"%s\")  shell: %s\r\n",
             LIGHTOS_NAME, LIGHTOS_VERSION, LIGHTOS_CODENAME, LIGHTOS_SHELL_NAME);
  con_printf("Chip: %s  Flash: %u MB  CPU: %u MHz\r\n",
             os_chipString().c_str(),
             (unsigned)(ESP.getFlashChipSize() / (1024 * 1024)),
             (unsigned)ESP.getCpuFreqMHz());
  con_printf("Heap free: %u bytes   Filesystem: %s (%u/%u KB)\r\n",
             (unsigned)ESP.getFreeHeap(),
             g_vfs.mountedOnFlash() ? "LittleFS" : "RAMFS (fallback)",
             (unsigned)(g_vfs.usedBytes() / 1024),
             (unsigned)(g_vfs.totalBytes() / 1024));
  con_printf("\033[0;36mType 'help' for commands, 'apps' for programs, 'neofetch' for system info.\033[0m\r\n");
}

void kernel_init() {
  con_init();
  g_bootOffsetMs = millis();
  g_settings.load();
  g_epochBase = g_settings.clockEpoch;
  pinMode(LIGHTOS_LED_PIN, OUTPUT);
  digitalWrite(LIGHTOS_LED_PIN, LOW);

  g_vfs.begin();
  // Seed a welcome file on a brand-new filesystem.
  std::vector<VfsEntry> root;
  if (g_vfs.listDir("/", root) && root.empty()) {
    g_vfs.writeFile("/welcome.txt",
      "Welcome to LightOS!\n\n"
      "Type 'help' in the shell to see every command.\n"
      "Try: ls, cat welcome.txt, apps, run snake\n\n"
      "Files you save here survive reboots (LittleFS flash).\n");
    g_vfs.writeFile("/about.txt",
      "LightOS is a super-lightweight computer system for the ESP32.\n"
      "Kernel + lightsh shell + LittleFS + built-in apps + Wi-Fi/web services.\n"
      "Source: https://github.com/fairooz-rubayet/LightOS-ESP32\n");
  }

  display_init();
  services_start(); // LED heartbeat, clock, Wi-Fi auto-connect
  kernel_banner();
}

// ------------------------------------------------------------ process table
int kernel_spawn(const String &name, TaskFunction_t fn, bool foreground,
                 void *arg, uint32_t stackWords, int priority) {
  for (int i = 0; i < LIGHTOS_MAX_PROCS; i++) {
    if (g_procs[i].running) continue;
    Proc &p = g_procs[i];
    p.id = i + 1;
    p.name = name;
    p.foreground = foreground;
    p.running = true;
    p.startedMs = millis();
    g_ctx[i].fn = fn;
    g_ctx[i].arg = arg;
    g_ctx[i].proc = &p;
    BaseType_t ok = xTaskCreate(trampoline, name.c_str(), stackWords,
                                &g_ctx[i], priority, &p.handle);
    if (ok != pdPASS) { p.running = false; p.handle = nullptr; return -1; }
    return p.id;
  }
  return -1;
}

bool kernel_kill(int id) {
  for (int i = 0; i < LIGHTOS_MAX_PROCS; i++) {
    if (g_procs[i].running && g_procs[i].id == id) {
      if (g_procs[i].handle) vTaskDelete(g_procs[i].handle);
      g_procs[i].running = false;
      g_procs[i].handle = nullptr;
      return true;
    }
  }
  return false;
}

bool kernel_kill(const String &name) {
  Proc *p = kernel_find(name);
  return p ? kernel_kill(p->id) : false;
}

Proc *kernel_find(const String &name) {
  for (int i = 0; i < LIGHTOS_MAX_PROCS; i++)
    if (g_procs[i].running && g_procs[i].name == name) return &g_procs[i];
  return nullptr;
}

bool kernel_fgRunning() {
  for (int i = 0; i < LIGHTOS_MAX_PROCS; i++)
    if (g_procs[i].running && g_procs[i].foreground) return true;
  return false;
}

String kernel_psString() {
  String s = " PID  NAME              STATE      UPTIME\n";
  for (int i = 0; i < LIGHTOS_MAX_PROCS; i++) {
    if (!g_procs[i].running) continue;
    char line[96];
    snprintf(line, sizeof(line), " %3d  %-16s %-10s %lus\r\n", g_procs[i].id,
             g_procs[i].name.c_str(), g_procs[i].foreground ? "FG" : "BG",
             (unsigned long)((millis() - g_procs[i].startedMs) / 1000));
    s += line;
  }
  // PID 1 is the shell itself, running on the main task.
  s = "   1  " + String(LIGHTOS_SHELL_NAME) + " (init)   FG         " +
      String(millis() / 1000) + "s\r\n" + s.substring(s.indexOf('\n') + 1);
  return s;
}

int kernel_procCount() {
  int n = 1; // shell
  for (int i = 0; i < LIGHTOS_MAX_PROCS; i++) if (g_procs[i].running) n++;
  return n;
}

// ------------------------------------------------------------ soft clock
uint32_t os_now() {
  return g_epochBase + (uint32_t)((millis() - g_bootOffsetMs) / 1000);
}

void os_setNow(uint32_t epoch) {
  g_epochBase = epoch;
  g_bootOffsetMs = millis();
  g_settings.clockEpoch = epoch;
  g_settings.save();
}

String os_dateString() {
  time_t t = (time_t)os_now();
  struct tm tmv;
  gmtime_r(&t, &tmv);
  char buf[32];
  strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &tmv);
  return String(buf);
}

String os_chipString() {
  char buf[64];
  snprintf(buf, sizeof(buf), "%s (rev v%d.%d)", ESP.getChipModel(),
           ESP.getChipRevision() / 10, ESP.getChipRevision() % 10);
  return String(buf);
}
