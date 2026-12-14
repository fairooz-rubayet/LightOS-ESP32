#include "webserv.h"
#include "lightos_config.h"
#include "kernel.h"
#include "console.h"
#include "vfs.h"
#include "services.h"
#include <WebServer.h>

static WebServer *g_srv = nullptr;
static volatile bool g_run = false;

static String htmlList(const String &absDir) {
  std::vector<VfsEntry> e;
  String out = "<h2>Files in " + absDir + "</h2><ul>";
  if (g_vfs.listDir(absDir, e)) {
    for (auto &en : e) {
      out += "<li>";
      if (en.isDir) out += "<b>[dir]</b> " + en.name;
      else out += "<a href=\"/f?p=" + absDir + (absDir == "/" ? "" : "/") + en.name + "\">" +
                  en.name + "</a> (" + String(en.size) + " B)";
      out += "</li>";
    }
  }
  return out + "</ul>";
}

static void webTask(void *) {
  g_srv = new WebServer(80);
  g_srv->on("/", []() {
    String h = "<html><head><title>LightOS</title></head><body>"
               "<h1>LightOS ESP32</h1><p>Computer in your browser. "
               "<a href=\"/sys\">System info</a></p>";
    h += htmlList("/");
    h += "<p><small>Files: /f?p=/welcome.txt &nbsp;|&nbsp; /sys for stats</small></p></body></html>";
    g_srv->send(200, "text/html", h);
  });
  g_srv->on("/sys", []() {
    String s = "LightOS " + String(LIGHTOS_VERSION) + "\n";
    s += "Chip: " + os_chipString() + "\n";
    s += "Uptime: " + String(millis() / 1000) + "s\n";
    s += "Heap free: " + String(ESP.getFreeHeap()) + " bytes\n";
    s += "Date: " + os_dateString() + "\n";
    s += wifi_statusString() + "\n";
    s += kernel_psString();
    g_srv->send(200, "text/plain", s);
  });
  g_srv->on("/f", []() {
    String p = g_vfs.resolve(g_srv->arg("p"));
    String data;
    if (!g_vfs.readFile(p, data)) { g_srv->send(404, "text/plain", "not found: " + p); return; }
    if (data.length() > 65536) data = data.substring(0, 65536);
    g_srv->send(200, "text/plain", data);
  });
  g_srv->onNotFound([]() { g_srv->send(404, "text/plain", "LightOS: not found"); });
  g_srv->begin();
  con_printf("[web] http://%s/  (browse files, /sys for system info)\r\n",
             wifi_ipString().c_str());
  while (g_run) { g_srv->handleClient(); delay(5); }
  g_srv->stop();
  delete g_srv;
  g_srv = nullptr;
}

bool webserv_start() {
  if (g_run) return true;
  if (!wifi_connected()) return false;
  g_run = true;
  return kernel_spawn("webserv", webTask, false, nullptr, 6144, 1) >= 0;
}

void webserv_stop() {
  g_run = false;
  delay(300); // let the task shut the server down cleanly
  kernel_kill("webserv");
}

bool webserv_running() { return g_run; }
