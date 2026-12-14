#pragma once
#include <Arduino.h>
#include <vector>

// Virtual filesystem (VFS) layer.
// On real hardware files live in LittleFS (persistent flash partition).
// If no LittleFS partition is present the OS falls back to a small RAM
// filesystem, so the computer is still usable on any board config.

struct VfsEntry {
  String name;   // base name only, e.g. "notes.txt"
  bool   isDir = false;
  size_t size  = 0;
};

class VFS {
public:
  bool begin();                       // mount LittleFS (+ auto-format once), else RAMFS
  bool mountedOnFlash() const { return _flash; }
  size_t totalBytes() const;
  size_t usedBytes() const;

  String cwd() const { return _cwd; }
  String resolve(const String &path) const; // -> absolute, normalised "/a/b/c"
  bool chdir(const String &path);
  bool exists(const String &absPath) const;
  bool isDir(const String &absPath) const;
  long fileSize(const String &absPath) const; // -1 if missing

  bool listDir(const String &absPath, std::vector<VfsEntry> &out);
  bool readFile(const String &absPath, String &out);
  bool writeFile(const String &absPath, const String &data, bool append = false);
  bool removePath(const String &absPath);
  bool mkdirPath(const String &absPath);
  bool renamePath(const String &fromAbs, const String &toAbs);
  void formatAll();

private:
  bool _flash = false;
  String _cwd = "/";
  bool ensureParents(const String &absPath); // mkdir -p for the parent chain

  struct RamEntry { String path; String data; bool dir; };
  std::vector<RamEntry> _ram; // only used when _flash == false
};

extern VFS g_vfs;
