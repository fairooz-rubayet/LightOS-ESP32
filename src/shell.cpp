#include "shell.h"
#include "lightos_config.h"
#include "kernel.h"
#include "console.h"
#include "settings.h"
#include "vfs.h"
#include "apps.h"
#include "services.h"
#include "webserv.h"
#include <WiFi.h>
#include <algorithm>
#include <vector>

// ------------------------------------------------------------ small helpers
static String lower(const String &s) { String r = s; r.toLowerCase(); return r; }

static void splitTokens(const String &s, std::vector<String> &out) {
  out.clear();
  String cur;
  for (size_t i = 0; i < s.length(); i++) {
    char c = s[i];
    if (c == ' ' || c == '\t') {
      if (cur.length()) { out.push_back(cur); cur = ""; }
    } else cur += c;
  }
  if (cur.length()) out.push_back(cur);
}

static String promptString() {
  String dir = (g_vfs.cwd() == "/") ? "~" : g_vfs.cwd();
  return "\033[0;32m" + g_settings.username + "@" + g_settings.hostname +
         "\033[0m:\033[0;34m" + dir + "\033[0m$ ";
}

static String formatList(const String &absDir) {
  std::vector<VfsEntry> e;
  if (!g_vfs.listDir(absDir, e)) return "";
  std::sort(e.begin(), e.end(),
            [](const VfsEntry &a, const VfsEntry &b) { return a.name < b.name; });
  String out;
  for (auto &en : e) {
    if (en.isDir) out += "  <DIR>        " + en.name + "/\r\n";
    else {
      char sz[20];
      snprintf(sz, sizeof(sz), "%9u", (unsigned)en.size);
      out += String(sz) + "  " + en.name + "\r\n";
    }
  }
  if (out.isEmpty()) out = "(empty)\r\n";
  return out;
}

static String readCapped(const String &abs, bool &truncated) {
  String d;
  truncated = false;
  if (!g_vfs.readFile(abs, d)) return "";
  if ((int)d.length() > LIGHTOS_CAT_MAX_BYTES) {
    d = d.substring(0, LIGHTOS_CAT_MAX_BYTES);
    truncated = true;
  }
  return d;
}

static void printNeofetch() {
  String ip = wifi_connected() ? wifi_ipString() : "-";
  con_printf("        _     _       _     %s@%s\r\n", g_settings.username.c_str(), g_settings.hostname.c_str());
  con_printf("       | |   (_) __ _| |_   --------------------------\r\n");
  con_printf("  _    | |   | |/ _` | __|  OS: %s %s (%s) %s\r\n",
             LIGHTOS_NAME, LIGHTOS_VERSION, LIGHTOS_CODENAME, os_chipString().c_str());
  con_printf(" | |___| |___| | (_| | |_  Kernel: lightos-kernel 1.0\r\n");
  con_printf(" |_____|_|\\__,_|\\__| \\___|  Shell: %s\r\n", LIGHTOS_SHELL_NAME);
  con_printf("                             Uptime: %lus   Date: %s\r\n",
             (unsigned long)(millis() / 1000), os_dateString().c_str());
  con_printf("                             Heap free: %u bytes\r\n", (unsigned)ESP.getFreeHeap());
  con_printf("                             CPU: %u MHz   Flash: %u MB\r\n",
             (unsigned)ESP.getCpuFreqMHz(), (unsigned)(ESP.getFlashChipSize() / (1024 * 1024)));
  con_printf("                             Display: Serial VT100 %s (115200 baud)\r\n", ip.c_str());
  con_printf("                             Programs: %d processes running\r\n", kernel_procCount());
}

static const char *COMMANDS[] = {
  "help","about","version","neofetch","sysinfo","date","uptime","free","df","ps","kill",
  "apps","run","ls","cd","pwd","cat","echo","touch","mkdir","rm","rmdir","mv","cp","edit",
  "grep","wc","hexdump","clear","calc","top","snake","settings","wifi","web","led",
  "hostname","whoami","uname","history","reboot","format","factory","exit"
};

static void printHelp() {
  con_println(
    "LightOS shell (" LIGHTOS_SHELL_NAME ") - commands:\r\n"
    "  help                this help        about / version   OS info\r\n"
    "  neofetch / sysinfo  system summary   uname             chip info\r\n"
    "  date [epoch]        date & time      uptime            seconds since boot\r\n"
    "  free                memory usage     df                filesystem usage\r\n"
    "  ps                  running programs kill <id|name>    stop a program\r\n"
    "  apps                list programs    run <app> [arg]   launch a program\r\n"
    "  ls [dir]            list files       cat <file>        show file\r\n"
    "  cd <dir>            change dir       pwd               current directory\r\n"
    "  echo <text>         print text       touch <file>      create empty file\r\n"
    "  mkdir <dir>         make directory   rm <path>         delete file (rmdir: empty dir)\r\n"
    "  mv <a> <b>          rename/move      cp <a> <b>        copy file\r\n"
    "  edit <file>         text editor      grep <pat> <file> search lines\r\n"
    "  wc <file>           lines/words/bytes\r\n"
    "  hexdump <file>      hex view         calc [expr]       calculator\r\n"
    "  top                 live monitor     snake             snake game\r\n"
    "  settings            hostname/user/Wi-Fi menu\r\n"
    "  wifi scan|connect <ssid> [pass]|disconnect|off\r\n"
    "  web start|stop|status   file browser at http://<ip>/\r\n"
    "  led on|off          status LED       hostname [name]   get/set hostname\r\n"
    "  whoami              current user     history           command history\r\n"
    "  clear               clear screen     reboot            restart the computer\r\n"
    "  format              erase all files  factory           erase files + settings\r\n"
    "  exit                back to banner (it's a tiny OS - it just reboots the shell)\r\n"
    "\r\n"
    "Tips: Up/Down = history, Tab = completion, Ctrl-C = cancel line,\r\n"
    "      redirection works too:  echo hello > hi.txt   cat hi.txt >> log.txt\r\n");
}

// ------------------------------------------------------------ command exec
static void execLine(const String &rawLine);

static bool tryRedirect(const String &line) {
  // Handles: <cmd...> > <file>  and  <cmd...> >> <file>  for echo / cat / ls.
  bool append = false;
  int idx = line.indexOf(" >> ");
  if (idx >= 0) append = true;
  else idx = line.indexOf(" > ");
  if (idx < 0) return false;

  String left = line.substring(0, idx);
  String target = line.substring(idx + (append ? 4 : 3));
  target.trim();
  std::vector<String> tok;
  splitTokens(left, tok);
  if (tok.empty() || target.isEmpty()) return true;
  String cmd = lower(tok[0]);
  String out;
  if (cmd == "echo") {
    out = left.substring(left.indexOf(' ') + 1) + "\n";
  } else if (cmd == "cat" && tok.size() >= 2) {
    if (!g_vfs.readFile(g_vfs.resolve(tok[1]), out)) {
      con_println("cat: no such file: " + tok[1]);
      return true;
    }
  } else if (cmd == "ls" || cmd == "dir") {
    out = formatList(g_vfs.resolve(tok.size() >= 2 ? tok[1] : "."));
  } else {
    return false; // fall through to normal handling without redirect
  }
  if (g_vfs.writeFile(g_vfs.resolve(target), out, append))
    con_printf("%s %s\r\n", append ? "appended to" : "written to", target.c_str());
  else
    con_println("error: could not write " + target);
  return true;
}

static void execLine(const String &rawLine) {
  String line = rawLine;
  line.trim();
  if (!line.length()) return;
  if (tryRedirect(line)) return;

  std::vector<String> tok;
  splitTokens(line, tok);
  String cmd = lower(tok[0]);
  String rest = (line.length() > tok[0].length()) ? line.substring(tok[0].length() + 1) : "";
  rest.trim();
  auto arg = [&](int i) -> String { return (i < (int)tok.size()) ? tok[i] : ""; };

  if (cmd == "help") printHelp();
  else if (cmd == "about" || cmd == "version") {
    con_printf("%s %s \"%s\" - a super-lightweight computer system for ESP32\r\n",
               LIGHTOS_NAME, LIGHTOS_VERSION, LIGHTOS_CODENAME);
    con_println("Kernel + lightsh shell + LittleFS + built-in apps + Wi-Fi/web services.");
    con_println("Source: https://github.com/fairooz-rubayet/LightOS-ESP32");
  }
  else if (cmd == "neofetch" || cmd == "sysinfo" || cmd == "info") printNeofetch();
  else if (cmd == "uname") con_println(os_chipString() + "  LightOS " LIGHTOS_VERSION);
  else if (cmd == "date") {
    if (!arg(1).length()) con_println(os_dateString() + "  (epoch " + String(os_now()) + ")");
    else if (arg(1) == "epoch") con_println(String(os_now()));
    else {
      os_setNow((uint32_t)strtoul(arg(1).c_str(), nullptr, 10));
      con_println("clock set to " + os_dateString());
    }
  }
  else if (cmd == "uptime") con_printf("%lu seconds (heap free %u bytes)\r\n",
                                       (unsigned long)(millis() / 1000), (unsigned)ESP.getFreeHeap());
  else if (cmd == "free") con_printf("heap free %u / total %u bytes, largest block %u\r\n",
                                     (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getHeapSize(),
                                     (unsigned)ESP.getMaxAllocHeap());
  else if (cmd == "df") con_printf("%s: %u KB used of %u KB total\r\n",
                                   g_vfs.mountedOnFlash() ? "LittleFS" : "RAMFS",
                                   (unsigned)(g_vfs.usedBytes() / 1024),
                                   (unsigned)(g_vfs.totalBytes() / 1024));
  else if (cmd == "whoami") con_println(g_settings.username);
  else if (cmd == "hostname") {
    if (arg(1).length()) { g_settings.hostname = arg(1); g_settings.save(); con_println("hostname set to " + arg(1)); }
    else con_println(g_settings.hostname);
  }
  else if (cmd == "clear" || cmd == "cls") con_clear();
  else if (cmd == "exit" || cmd == "logout") { con_clear(); kernel_banner(); }
  else if (cmd == "history") con_println("(use Up/Down arrows - history is kept in RAM)");
  else if (cmd == "reboot" || cmd == "restart") {
    con_println("rebooting..."); delay(150); ESP.restart();
  }
  else if (cmd == "format" || cmd == "factory") {
    String ans;
    con_readLine(ans, "Erase all files" + String(cmd == "factory" ? " and settings" : "") + "? type 'yes' > ");
    if (lower(ans) != "yes") { con_println("cancelled."); return; }
    if (cmd == "factory") g_settings.wipe();
    con_println("formatting...");
    g_vfs.formatAll();
    con_println("done - rebooting..."); delay(150); ESP.restart();
  }
  else if (cmd == "ps") Serial.print(kernel_psString());
  else if (cmd == "kill") {
    if (arg(1).length() && kernel_kill((int)arg(1).toInt()) ||
        (arg(1).length() && kernel_kill(arg(1))))
      con_println("killed " + arg(1));
    else con_println("kill: no such process '" + arg(1) + "' (try 'ps')");
  }
  else if (cmd == "apps") {
    con_println("Available programs (run <name>):");
    for (int i = 0; i < apps_count(); i++) {
      const AppDef *a = apps_get(i);
      con_printf("  %-10s %s\r\n", a->name, a->desc);
    }
    con_println("Background services: led heartbeat, clock, wifimgr (+ webserv when started)");
  }
  else if (cmd == "run" || cmd == "spawn" || cmd == "exec" || cmd == "start") {
    if (!arg(1).length()) { con_println("usage: run <app> [arg]  - try 'apps'"); return; }
    String aarg;
    for (size_t i = 2; i < tok.size(); i++) aarg += (i > 2 ? " " : "") + tok[i];
    apps_spawnForeground(lower(arg(1)), aarg);
  }
  else if (cmd == "calc") {
    if (arg(1).length()) {
      bool ok; double v = calc_eval(rest, ok);
      con_println(ok ? ("= " + String(v, 6)) : "error: bad expression");
    } else apps_spawnForeground("calc");
  }
  else if (cmd == "snake") apps_spawnForeground("snake");
  else if (cmd == "top") apps_spawnForeground("top");
  else if (cmd == "settings") apps_spawnForeground("settings");
  else if (cmd == "edit" || cmd == "editor") {
    if (!arg(1).length()) { con_println("usage: edit <file>"); return; }
    apps_spawnForeground("editor", arg(1));
  }
  else if (cmd == "ls" || cmd == "dir" || cmd == "ll") {
    String dir = g_vfs.resolve(arg(1).length() ? arg(1) : ".");
    if (!g_vfs.isDir(dir)) con_println("ls: not a directory: " + arg(1));
    else Serial.print(formatList(dir));
  }
  else if (cmd == "cd") {
    if (!arg(1).length()) { g_vfs.chdir("/"); return; }
    if (!g_vfs.chdir(arg(1))) con_println("cd: no such directory: " + arg(1));
  }
  else if (cmd == "pwd") con_println(g_vfs.cwd());
  else if (cmd == "cat" || cmd == "type") {
    if (!arg(1).length()) { con_println("usage: cat <file>"); return; }
    String abs = g_vfs.resolve(arg(1));
    if (!g_vfs.exists(abs) || g_vfs.isDir(abs)) { con_println("cat: no such file: " + arg(1)); return; }
    bool trunc;
    String d = readCapped(abs, trunc);
    Serial.print(d);
    if (!d.endsWith("\n")) Serial.println();
    if (trunc) con_println("... (truncated, file is larger than 16 KB)");
  }
  else if (cmd == "echo") con_println(rest);
  else if (cmd == "touch") {
    if (!arg(1).length()) { con_println("usage: touch <file>"); return; }
    String abs = g_vfs.resolve(arg(1));
    if (!g_vfs.exists(abs) && !g_vfs.writeFile(abs, ""))
      con_println("touch: could not create " + arg(1));
  }
  else if (cmd == "mkdir") {
    if (!arg(1).length()) { con_println("usage: mkdir <dir>"); return; }
    if (!g_vfs.mkdirPath(g_vfs.resolve(arg(1)))) con_println("mkdir: failed");
  }
  else if (cmd == "rm" || cmd == "del") {
    if (!arg(1).length()) { con_println("usage: rm <file>"); return; }
    String abs = g_vfs.resolve(arg(1));
    if (g_vfs.isDir(abs)) {
      std::vector<VfsEntry> k;
      if (g_vfs.listDir(abs, k) && !k.empty()) { con_println("rm: directory not empty (use rmdir on empty dirs)"); return; }
    }
    if (!g_vfs.removePath(abs)) con_println("rm: could not remove " + arg(1));
  }
  else if (cmd == "rmdir") {
    if (!arg(1).length()) { con_println("usage: rmdir <dir>"); return; }
    if (!g_vfs.removePath(g_vfs.resolve(arg(1)))) con_println("rmdir: failed (not empty?)");
  }
  else if (cmd == "mv" || cmd == "rename") {
    if (tok.size() < 3) { con_println("usage: mv <from> <to>"); return; }
    if (!g_vfs.renamePath(g_vfs.resolve(arg(1)), g_vfs.resolve(arg(2))))
      con_println("mv: failed (source missing or is a directory)");
  }
  else if (cmd == "cp") {
    if (tok.size() < 3) { con_println("usage: cp <from> <to>"); return; }
    String data;
    if (!g_vfs.readFile(g_vfs.resolve(arg(1)), data) ||
        !g_vfs.writeFile(g_vfs.resolve(arg(2)), data))
      con_println("cp: failed");
    else con_println("copied " + arg(1) + " -> " + arg(2));
  }
  else if (cmd == "grep") {
    if (tok.size() < 3) { con_println("usage: grep <pattern> <file>"); return; }
    String d;
    if (!g_vfs.readFile(g_vfs.resolve(arg(2)), d)) { con_println("grep: no such file"); return; }
    int start = 0, n = 0;
    while (start <= (int)d.length()) {
      int nl = d.indexOf('\n', start);
      String ln = (nl < 0) ? d.substring(start) : d.substring(start, nl);
      if (ln.indexOf(arg(1)) >= 0) { con_println(ln); n++; }
      if (nl < 0) break;
      start = nl + 1;
    }
    if (!n) con_println("(no matches)");
  }
  else if (cmd == "wc") {
    if (!arg(1).length()) { con_println("usage: wc <file>"); return; }
    String d;
    if (!g_vfs.readFile(g_vfs.resolve(arg(1)), d)) { con_println("wc: no such file"); return; }
    int lines = 1, words = 0; bool inWord = false;
    for (size_t i = 0; i < d.length(); i++) {
      char c = d[i];
      if (c == '\n') lines++;
      if (c == ' ' || c == '\n' || c == '\t' || c == '\r') inWord = false;
      else if (!inWord) { inWord = true; words++; }
    }
    con_printf("%6d lines %6d words %6u bytes  %s\r\n", lines, words, (unsigned)d.length(), arg(1).c_str());
  }
  else if (cmd == "hexdump" || cmd == "hd" || cmd == "xxd") {
    if (!arg(1).length()) { con_println("usage: hexdump <file>"); return; }
    String d;
    if (!g_vfs.readFile(g_vfs.resolve(arg(1)), d)) { con_println("hexdump: no such file"); return; }
    size_t lim = d.length() < 512 ? d.length() : 512;
    for (size_t i = 0; i < lim; i += 16) {
      con_printf("%08x  ", (unsigned)i);
      for (int j = 0; j < 16; j++) {
        if (i + j < lim) con_printf("%02x ", (unsigned char)d[i + j]);
        else Serial.print("   ");
      }
      Serial.print(" |");
      for (int j = 0; j < 16 && i + j < lim; j++) {
        unsigned char c = d[i + j];
        Serial.write((c >= 32 && c < 127) ? c : '.');
      }
      Serial.println("|");
    }
    if (d.length() > lim) con_println("... (first 512 bytes only)");
  }
  else if (cmd == "wifi") {
    String sub = lower(arg(1));
    if (!sub.length() || sub == "status") con_println(wifi_statusString());
    else if (sub == "scan") {
      con_println("scanning...");
      int n = WiFi.scanNetworks();
      for (int i = 0; i < n; i++)
        con_printf("  %2d dBm  %s%s\r\n", (int)WiFi.RSSI(i), WiFi.SSID(i).c_str(),
                   WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? "" : "  [locked]");
      if (!n) con_println("(no networks found)");
    } else if (sub == "connect") {
      if (!arg(2).length()) { con_println("usage: wifi connect <ssid> [password]"); return; }
      g_settings.wifiSsid = arg(2);
      g_settings.wifiPass = arg(3);
      g_settings.save();
      con_println("connecting to " + arg(2) + " ...");
      con_println(wifi_connect(arg(2), arg(3)) ? ("connected: " + wifi_ipString())
                                               : "FAILED (check SSID/password)");
    } else if (sub == "disconnect" || sub == "off") {
      wifi_disconnect();
      g_settings.wifiSsid = ""; g_settings.wifiPass = ""; g_settings.save();
      con_println("Wi-Fi off, saved network cleared");
    } else {
      con_println("usage: wifi [status|scan|connect <ssid> [pass]|disconnect]");
    }
  }
  else if (cmd == "web") {
    String sub = lower(arg(1));
    if (sub == "start") {
      if (webserv_start()) con_println("web server starting at http://" + wifi_ipString() + "/");
      else con_println("web: needs Wi-Fi first - try: wifi connect <ssid> [pass]");
    } else if (sub == "stop") { webserv_stop(); con_println("web server stopped"); }
    else con_println(webserv_running() ? ("running at http://" + wifi_ipString() + "/") : "web server not running ('web start')");
  }
  else if (cmd == "led") {
    if (arg(1) == "on") { digitalWrite(LIGHTOS_LED_PIN, HIGH); con_println("LED on (heartbeat service may toggle it)"); }
    else if (arg(1) == "off") { digitalWrite(LIGHTOS_LED_PIN, LOW); con_println("LED off"); }
    else con_println("usage: led on|off");
  }
  else {
    con_printf("lightsh: command not found: %s  (type 'help')\r\n", tok[0].c_str());
  }
}

// ------------------------------------------------------------ line editor
static void redraw(const String &prompt, const String &line) {
  Serial.print("\r\033[K");
  Serial.print(prompt);
  Serial.print(line);
}

static void completeWord(String &line, const String &prompt) {
  int sp = line.lastIndexOf(' ');
  String word = (sp >= 0) ? line.substring(sp + 1) : line;
  if (!word.length()) return;
  std::vector<String> cand;
  if (sp < 0) { // completing the command name
    for (auto *c : COMMANDS) if (String(c).startsWith(word)) cand.push_back(c);
  } else { // completing a filename in the current directory
    std::vector<VfsEntry> e;
    if (g_vfs.listDir(g_vfs.cwd(), e))
      for (auto &en : e) if (en.name.startsWith(word)) cand.push_back(en.name + (en.isDir ? "/" : ""));
  }
  if (cand.empty()) return;
  if (cand.size() == 1) {
    line = (sp >= 0 ? line.substring(0, sp + 1) : "") + cand[0];
    if (sp >= 0) line += " "; // ready for the next argument
    redraw(prompt, line);
    return;
  }
  // multiple matches: common prefix + list them
  String common = cand[0];
  for (size_t i = 1; i < cand.size(); i++) {
    int j = 0;
    while (common[j] && cand[i][j] && common[j] == cand[i][j]) j++;
    common = common.substring(0, j);
  }
  if ((int)common.length() > (int)word.length()) {
    line = (sp >= 0 ? line.substring(0, sp + 1) : "") + common;
  }
  Serial.println();
  for (auto &c : cand) Serial.print("  " + c);
  Serial.println();
  redraw(prompt, line);
}

void shell_run() {
  static std::vector<String> hist;
  while (true) {
    if (kernel_fgRunning()) { delay(50); continue; } // a foreground app owns the console
    String prompt = promptString();
    Serial.print(prompt);
    String line;
    int hpos = (int)hist.size(); // history cursor: == size means "current line"
    String savedDraft;
    bool cancelled = false;

    while (true) {
      int c = con_readChar(-1);
      if (c == 3) { Serial.println("^C"); cancelled = true; break; }       // Ctrl-C
      if (c == '\r' || c == '\n') { Serial.println(); break; }
      if (c == 8 || c == 127) {                                             // Backspace
        if (line.length()) { line.remove(line.length() - 1); Serial.print("\b \b"); }
        continue;
      }
      if (c == 9) { completeWord(line, prompt); continue; }                 // Tab
      if (c == 27) {                                                        // escape sequences
        int c2 = con_readChar(60), c3 = con_readChar(60);
        if (c2 != '[' && c2 != 'O') continue;
        if (c3 == 'A' || c3 == 'B') {                                       // Up / Down history
          if (c3 == 'A') {
            if (hpos == (int)hist.size()) savedDraft = line;
            if (hpos > 0) hpos--;
          } else if (hpos < (int)hist.size()) hpos++;
          line = (hpos < (int)hist.size()) ? hist[hpos] : savedDraft;
          redraw(prompt, line);
        }
        continue;
      }
      if (c >= 32 && c < 127 && (int)line.length() < LIGHTOS_MAX_LINE) {
        line += (char)c;
        Serial.write(c);
      }
    }
    if (cancelled) continue;
    line.trim();
    if (line.length()) {
      if (hist.empty() || hist.back() != line) hist.push_back(line);
      if (hist.size() > 64) hist.erase(hist.begin());
    }
    execLine(line);
  }
}
