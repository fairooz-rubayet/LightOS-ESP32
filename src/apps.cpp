#include "apps.h"
#include "lightos_config.h"
#include "kernel.h"
#include "console.h"
#include "settings.h"
#include "vfs.h"
#include "services.h"
#include <vector>

// ============================================================ calculator
struct Parser {
  const char *s;
  int pos = 0;
  bool ok = true;
  void skip() { while (s[pos] == ' ') pos++; }
  double expr() {
    double v = term();
    while (true) {
      skip();
      if (s[pos] == '+') { pos++; v += term(); }
      else if (s[pos] == '-') { pos++; v -= term(); }
      else break;
    }
    return v;
  }
  double term() {
    double v = factor();
    while (true) {
      skip();
      if (s[pos] == '*') { pos++; v *= factor(); }
      else if (s[pos] == '/') { pos++; double d = factor(); if (d == 0) ok = false; else v /= d; }
      else if (s[pos] == '%') { pos++; double d = factor(); if (d == 0) ok = false; else v = (double)((long)v % (long)d); }
      else break;
    }
    return v;
  }
  double factor() {
    skip();
    if (s[pos] == '-') { pos++; return -factor(); }
    if (s[pos] == '+') { pos++; return factor(); }
    if (s[pos] == '(') {
      pos++;
      double v = expr();
      skip();
      if (s[pos] == ')') pos++; else ok = false;
      return v;
    }
    char *end = nullptr;
    double v = strtod(s + pos, &end);
    if (end == s + pos) { ok = false; return 0; }
    pos = (int)(end - s);
    return v;
  }
};

double calc_eval(const String &e, bool &ok) {
  Parser p; p.s = e.c_str();
  double v = p.expr();
  p.skip();
  ok = p.ok && p.s[p.pos] == '\0';
  return v;
}

static void calcTask(void *) {
  con_println("Calc - type an expression like 12*(3+4)  |  'q' to exit");
  while (true) {
    String line;
    if (!con_readLine(line, "calc> ")) return;
    line.trim();
    if (line == "q" || line == "quit" || line == "exit") return;
    if (!line.length()) continue;
    bool ok; double v = calc_eval(line, ok);
    if (!ok) con_println("error: bad expression");
    else con_printf("= %g\r\n", v);
  }
}

// ============================================================ text editor
static void editorTask(void *arg) {
  String *pathPtr = (String *)arg;
  String path = pathPtr ? *pathPtr : String("/untitled.txt");
  delete pathPtr;
  String abs = g_vfs.resolve(path);
  String existing;
  std::vector<String> lines;
  if (g_vfs.readFile(abs, existing)) {
    con_printf("Editing existing file %s (%u bytes)\r\n", abs.c_str(), (unsigned)existing.length());
    int start = 0;
    while (true) {
      int nl = existing.indexOf('\n', start);
      if (nl < 0) { if (start < (int)existing.length()) lines.push_back(existing.substring(start)); break; }
      lines.push_back(existing.substring(start, nl));
      start = nl + 1;
    }
  }
  con_println("Editor: type lines, then '.save' to write (Ctrl-C / '.quit' discards, '.list' shows)");
  if (lines.empty()) con_println("(new file - lines you type will be saved)");
  while (true) {
    String line;
    if (!con_readLine(line, "> ")) return; // Ctrl-C: discard
    if (line == ".save") break;
    if (line == ".quit") { con_println("discarded."); return; }
    if (line == ".list") {
      for (size_t i = 0; i < lines.size(); i++) con_printf("%3u: %s\r\n", (unsigned)(i + 1), lines[i].c_str());
      continue;
    }
    lines.push_back(line);
  }
  String data;
  for (auto &l : lines) data += l + "\n";
  if (g_vfs.writeFile(abs, data)) con_printf("saved %s (%u bytes)\r\n", abs.c_str(), (unsigned)data.length());
  else con_println("error: could not write file (disk full?)");
}

// ============================================================ snake
struct Pt { int x, y; };
static void snakeTask(void *) {
  const int W = 26, H = 13;
  std::vector<Pt> body = {{8, 6}, {7, 6}, {6, 6}};
  int dx = 1, dy = 0, score = 0;
  randomSeed(micros());
  Pt food = {(int)random(1, W - 1), (int)random(1, H - 1)};
  con_clear();
  con_println("SNAKE  WASD or arrow keys to steer, Q to quit");
  while (true) {
    // drain key input
    while (con_available()) {
      int c = Serial.read();
      if (c == 'q' || c == 'Q' || c == 3) { con_println("\r\nbye! score=" + String(score)); return; }
      if (c == 'w' || c == 'W') { dx = 0; dy = -1; }
      else if (c == 's' || c == 'S') { dx = 0; dy = 1; }
      else if (c == 'a' || c == 'A') { dx = -1; dy = 0; }
      else if (c == 'd' || c == 'D') { dx = 1; dy = 0; }
      else if (c == 27) { // arrow keys: ESC [ X
        int c2 = con_readChar(30), c3 = con_readChar(30);
        if (c2 == '[') {
          if (c3 == 'A') { dx = 0; dy = -1; }
          else if (c3 == 'B') { dx = 0; dy = 1; }
          else if (c3 == 'C') { dx = 1; dy = 0; }
          else if (c3 == 'D') { dx = -1; dy = 0; }
        }
      }
    }
    Pt head = {body[0].x + dx, body[0].y + dy};
    bool dead = head.x < 1 || head.x >= W - 1 || head.y < 1 || head.y >= H - 1;
    for (size_t i = 0; i + 1 < body.size() && !dead; i++)
      if (body[i].x == head.x && body[i].y == head.y) dead = true;
    if (dead) {
      con_println("\r\n*** GAME OVER *** score=" + String(score));
      con_println("press any key to return to shell");
      con_readChar(-1);
      return;
    }
    body.insert(body.begin(), head);
    if (head.x == food.x && head.y == food.y) {
      score += 10;
      food = {(int)random(1, W - 1), (int)random(1, H - 1)};
    } else {
      body.pop_back();
    }
    // render one frame
    String frame;
    for (int y = 0; y < H; y++) {
      for (int x = 0; x < W; x++) {
        char ch = '.';
        if (x == 0 || y == 0 || x == W - 1 || y == H - 1) ch = '#';
        else if (x == food.x && y == food.y) ch = '*';
        else {
          for (size_t i = 0; i < body.size(); i++)
            if (body[i].x == x && body[i].y == y) { ch = (i == 0) ? '@' : 'o'; break; }
        }
        frame += ch;
      }
      frame += "\r\n";
    }
    con_home();
    Serial.print(frame);
    con_printf("score %d   (WASD/arrows, Q quits)\r\n", score);
    delay(140);
  }
}

// ============================================================ top (sysmon)
static void topTask(void *) {
  con_println("top - press any key to exit");
  while (!con_available()) {
    con_clear();
    con_printf("LightOS %s  uptime %lus  date %s\r\n", LIGHTOS_VERSION,
               (unsigned long)(millis() / 1000), os_dateString().c_str());
    con_printf("Heap free %u / total %u bytes (largest block %u)\r\n",
               (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getHeapSize(),
               (unsigned)ESP.getMaxAllocHeap());
    con_printf("%s\r\n", wifi_statusString().c_str());
    con_printf("FS %s: %u/%u KB used\r\n",
               g_vfs.mountedOnFlash() ? "LittleFS" : "RAMFS",
               (unsigned)(g_vfs.usedBytes() / 1024), (unsigned)(g_vfs.totalBytes() / 1024));
    Serial.println(kernel_psString());
    delay(1000);
  }
  con_readChar(10);
}

// ============================================================ settings
static void settingsTask(void *) {
  while (true) {
    con_println("\r\n--- Settings ---");
    con_printf("1) hostname  (now: %s)\r\n", g_settings.hostname.c_str());
    con_printf("2) username  (now: %s)\r\n", g_settings.username.c_str());
    con_printf("3) Wi-Fi     (now: %s)\r\n", g_settings.wifiSsid.length() ? g_settings.wifiSsid.c_str() : "(not set)");
    con_printf("4) LED pin   (fixed: GPIO %d)\r\n", LIGHTOS_LED_PIN);
    con_println("0) back");
    String choice;
    if (!con_readLine(choice, "choice> ")) return;
    choice.trim();
    if (choice == "0" || choice == "q") return;
    if (choice == "1") {
      String v; if (!con_readLine(v, "hostname> ")) continue;
      if (v.length()) { g_settings.hostname = v; g_settings.save(); con_println("saved."); }
    } else if (choice == "2") {
      String v; if (!con_readLine(v, "username> ")) continue;
      if (v.length()) { g_settings.username = v; g_settings.save(); con_println("saved."); }
    } else if (choice == "3") {
      String ssid, pass;
      if (!con_readLine(ssid, "SSID> ")) continue;
      if (!con_readLine(pass, "Password (blank=open)> ")) continue;
      g_settings.wifiSsid = ssid; g_settings.wifiPass = pass; g_settings.save();
      con_println("connecting...");
      con_println(wifi_connect(ssid, pass) ? ("connected: " + wifi_ipString()) : "FAILED to connect");
    } else {
      con_println("unknown choice");
    }
  }
}

// ============================================================ registry
static const AppDef APPS[] = {
  {"calc",     "interactive calculator",        calcTask,     true},
  {"editor",   "text editor: run editor <file>", editorTask,  true},
  {"snake",    "snake game (WASD / arrows)",    snakeTask,    true},
  {"top",      "live system monitor",           topTask,      true},
  {"settings", "hostname / user / Wi-Fi",       settingsTask, true},
};
static const int APPS_N = sizeof(APPS) / sizeof(APPS[0]);

const AppDef *apps_find(const String &name) {
  for (int i = 0; i < APPS_N; i++) if (name == APPS[i].name) return &APPS[i];
  return nullptr;
}
int apps_count() { return APPS_N; }
const AppDef *apps_get(int i) { return (i >= 0 && i < APPS_N) ? &APPS[i] : nullptr; }

void apps_spawnForeground(const String &name, const String &arg) {
  const AppDef *a = apps_find(name);
  if (!a) { con_println("app not found: " + name + " (try 'apps')"); return; }
  void *p = nullptr;
  if (name == "editor") p = new String(arg.length() ? arg : "/untitled.txt");
  if (kernel_spawn(a->name, a->fn, a->foreground, p) < 0) {
    con_println("error: could not start " + name + " (process table full?)");
    delete (String *)p;
  }
}
