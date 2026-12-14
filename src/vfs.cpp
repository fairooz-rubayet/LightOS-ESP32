#include "vfs.h"
#include "lightos_config.h"
#include <LittleFS.h>

VFS g_vfs;

static String baseName(const String &p) {
  int i = p.lastIndexOf('/');
  return i >= 0 ? p.substring(i + 1) : p;
}

// ---------------------------------------------------------------- path utils
String VFS::resolve(const String &path) const {
  String in = path.length() ? path : ".";
  if (in == "~") in = "/";
  String full;
  if (in[0] == '/') full = in;
  else full = (_cwd == "/") ? ("/" + in) : (_cwd + "/" + in);

  std::vector<String> segs;
  String cur;
  for (size_t i = 0; i <= full.length(); i++) {
    char c = (i < full.length()) ? full[i] : '/';
    if (c == '/') {
      if (cur == "..") { if (!segs.empty()) segs.pop_back(); }
      else if (cur.length() && cur != ".") segs.push_back(cur);
      cur = "";
    } else cur += c;
  }
  String out = "/";
  for (size_t i = 0; i < segs.size(); i++) {
    if (i) out += "/";
    out += segs[i];
  }
  return out;
}

bool VFS::begin() {
  _cwd = "/";
  _flash = LittleFS.begin(true); // format-once if the partition is blank/new
  if (_flash) {
    if (!LittleFS.exists("/.lightos")) {
      File f = LittleFS.open("/.lightos", "w");
      if (f) { f.print("LightOS data partition\n"); f.close(); }
    }
    return true;
  }
  _ram.clear();
  _ram.push_back({"/", "", true});
  return false;
}

size_t VFS::totalBytes() const {
  return _flash ? (size_t)LittleFS.totalBytes() : LIGHTOS_RAMFS_MAX_BYTES;
}
size_t VFS::usedBytes() const {
  if (_flash) return (size_t)LittleFS.usedBytes();
  size_t n = 0;
  for (auto &e : _ram) n += e.data.length();
  return n;
}

bool VFS::exists(const String &absPath) const {
  if (absPath == "/") return true;
  if (_flash) return LittleFS.exists(absPath);
  for (auto &e : _ram) if (e.path == absPath) return true;
  return false;
}

bool VFS::isDir(const String &absPath) const {
  if (absPath == "/") return true;
  if (_flash) {
    File f = LittleFS.open(absPath);
    if (!f) return false;
    bool d = f.isDirectory();
    f.close();
    return d;
  }
  for (auto &e : _ram) if (e.path == absPath) return e.dir;
  return false;
}

long VFS::fileSize(const String &absPath) const {
  if (_flash) {
    File f = LittleFS.open(absPath);
    if (!f || f.isDirectory()) return -1;
    long s = (long)f.size();
    f.close();
    return s;
  }
  for (auto &e : _ram) if (e.path == absPath && !e.dir) return (long)e.data.length();
  return -1;
}

bool VFS::ensureParents(const String &absPath) {
  int last = absPath.lastIndexOf('/');
  if (last <= 0) return true;
  String parent = absPath.substring(0, last);
  // create each level in order (mkdir -p)
  std::vector<String> segs;
  String cur = parent;
  while (cur.length() > 1) {
    segs.push_back(cur);
    int i = cur.lastIndexOf('/');
    if (i <= 0) break;
    cur = cur.substring(0, i);
  }
  for (int i = (int)segs.size() - 1; i >= 0; i--) {
    if (exists(segs[i])) continue;
    if (!mkdirPath(segs[i])) return false;
  }
  return true;
}

bool VFS::mkdirPath(const String &absPath) {
  if (absPath == "/" || exists(absPath)) return isDir(absPath);
  if (_flash) return LittleFS.mkdir(absPath);
  _ram.push_back({absPath, "", true});
  return true;
}

bool VFS::listDir(const String &absPath, std::vector<VfsEntry> &out) {
  out.clear();
  if (!isDir(absPath)) return false;
  if (_flash) {
    File root = LittleFS.open(absPath);
    if (!root) return false;
    File f = root.openNextFile();
    while (f) {
      VfsEntry e;
      e.name = baseName(f.name());
      e.isDir = f.isDirectory();
      e.size = e.isDir ? 0 : (size_t)f.size();
      if (e.name == ".lightos") { f = root.openNextFile(); continue; }
      out.push_back(e);
      f = root.openNextFile();
    }
    root.close();
    return true;
  }
  String prefix = (absPath == "/") ? "/" : absPath + "/";
  for (auto &e : _ram) {
    if (e.path == absPath) continue;
    if (!e.path.startsWith(prefix)) continue;
    String rest = e.path.substring(prefix.length());
    if (rest.indexOf('/') >= 0) continue; // direct children only
    out.push_back({rest, e.dir, e.dir ? 0 : e.data.length()});
  }
  return true;
}

bool VFS::readFile(const String &absPath, String &out) {
  out = "";
  if (isDir(absPath)) return false;
  if (_flash) {
    File f = LittleFS.open(absPath);
    if (!f) return false;
    while (f.available()) out += (char)f.read();
    f.close();
    return true;
  }
  for (auto &e : _ram) if (e.path == absPath && !e.dir) { out = e.data; return true; }
  return false;
}

bool VFS::writeFile(const String &absPath, const String &data, bool append) {
  if (isDir(absPath)) return false;
  if (!ensureParents(absPath)) return false;
  if (_flash) {
    File f = LittleFS.open(absPath, append ? "a" : "w");
    if (!f) return false;
    f.print(data);
    f.close();
    return true;
  }
  for (auto &e : _ram) {
    if (e.path == absPath && !e.dir) {
      e.data = append ? (e.data + data) : data;
      if (e.data.length() > LIGHTOS_RAMFS_MAX_BYTES) e.data = e.data.substring(0, LIGHTOS_RAMFS_MAX_BYTES);
      return true;
    }
  }
  if (_ram.size() >= LIGHTOS_RAMFS_MAX_FILES) return false;
  _ram.push_back({absPath, data.substring(0, LIGHTOS_RAMFS_MAX_BYTES), false});
  return true;
}

bool VFS::removePath(const String &absPath) {
  if (absPath == "/") return false;
  if (_flash) {
    if (isDir(absPath)) {
      std::vector<VfsEntry> kids;
      if (listDir(absPath, kids) && !kids.empty()) return false; // dir not empty
    }
    return LittleFS.remove(absPath);
  }
  for (size_t i = 0; i < _ram.size(); i++) {
    if (_ram[i].path == absPath) { _ram.erase(_ram.begin() + i); return true; }
  }
  return false;
}

bool VFS::renamePath(const String &fromAbs, const String &toAbs) {
  if (!exists(fromAbs) || isDir(fromAbs)) return false;
  String content;
  if (!readFile(fromAbs, content)) return false;
  if (!writeFile(toAbs, content)) return false;
  return removePath(fromAbs);
}

bool VFS::chdir(const String &path) {
  String abs = resolve(path);
  if (!exists(abs) || !isDir(abs)) return false;
  _cwd = abs;
  return true;
}

void VFS::formatAll() {
  _cwd = "/";
  if (_flash) {
    LittleFS.format();
    // note: LittleFS.begin() inside core keeps the mount; recreate marker
    begin();
  } else {
    _ram.clear();
    _ram.push_back({"/", "", true});
  }
}
