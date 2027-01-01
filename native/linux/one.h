// One Drawslop at a time for each data folder, as on Windows (win/hands.h): two of them would write the same autosave, and the last one to close would win.
// The first holds a lock on the folder until it is gone. A second start leaves its files there for the first one to open, and ends.
#pragma once
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdlib.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>
#include <deque>
#include <string>
#include <vector>

static std::deque<std::string> asked; // files to open, in the order they came
static std::string home;              // the folder of the app, as ds_datadir spells it

static bool linuxKnown(const std::string &p) {
  for (const char *x : {"slop", "svg", "ai", "abr", "slopbrush", "brush", "brushset", "brushlibrary", "png", "jpg", "jpeg", "bmp", "ttf", "otf", "ttc"}) if (linuxEndsWithCI(p, x)) return true;
  return false;
}
static std::string linuxReal(const std::string &p) {
  char *r = realpath(p.c_str(), nullptr);
  std::string s = r ? r : "";
  free(r);
  return s;
}
/// A path with all its folders. Files in the app's own folder begin with exactly what ds_datadir said, or a drawing of its own is taken for one from elsewhere.
static std::string linuxSpelled(const std::string &p) {
  const std::string real = linuxReal(p), own = linuxReal(home);
  if (!own.empty() && real.size() > own.size() && !real.compare(0, own.size(), own) && real[own.size()] == '/') return home + real.substr(own.size());
  if (!p.empty() && p[0] == '/') return p;
  char *c = getcwd(nullptr, 0);
  const std::string at = c ? c : "";
  free(c);
  return at + "/" + p;
}
static void linuxAskFor(const std::string &p) {
  struct stat s = {};
  if (p.empty() || p.size() > 1000 || p.find('\n') != std::string::npos || !linuxKnown(p) || asked.size() > 63) return;
  if (::stat(p.c_str(), &s) != 0 || !S_ISREG(s.st_mode)) return;
  asked.push_back(linuxSpelled(p));
}
/// The files this program was started with.
static std::vector<std::string> linuxGiven() {
  std::vector<std::string> o;
  FILE *f = fopen("/proc/self/cmdline", "rb");
  if (!f) return o;
  std::string raw;
  char b[4096];
  for (size_t r; (r = fread(b, 1, sizeof b, f)) > 0;) raw.append(b, r);
  fclose(f);
  bool first = true;
  for (size_t i = 0; i < raw.size();) {
    size_t e = raw.find('\0', i);
    if (e == std::string::npos) e = raw.size();
    if (!first && e > i && raw[i] != '-') o.push_back(raw.substr(i, e - i));
    first = false;
    i = e + 1;
  }
  return o;
}
static std::string linuxHandDir() { return home + "/.hand"; }
/// What later starts have left to open. Looks a few times a second at most.
static void linuxTaken() {
  static double at = -1e9;
  if (home.empty() || tick() - at < 300) return;
  at = tick();
  DIR *h = opendir(linuxHandDir().c_str());
  if (!h) return;
  std::vector<std::string> v;
  while (dirent *e = readdir(h)) if (e->d_name[0] != '.') v.push_back(linuxHandDir() + "/" + e->d_name);
  closedir(h);
  for (const auto &n : v) {
    std::string all;
    if (FILE *f = fopen(n.c_str(), "rb")) {
      char b[4096];
      for (size_t r; all.size() < (1u << 17) && (r = fread(b, 1, sizeof b, f)) > 0;) all.append(b, r);
      fclose(f);
    }
    unlink(n.c_str());
    for (size_t i = 0; i < all.size();) {
      size_t e = all.find('\n', i);
      if (e == std::string::npos) e = all.size();
      linuxAskFor(all.substr(i, e - i));
      i = e + 1;
    }
  }
}
/// False when another one works in this folder already: that has the files now, and this one is to end without a window.
/// One that is closing hears nothing any more but holds the lock for a moment: then this one waits, and takes its place.
static bool firstOne(uint32_t most = 60000) {
  const auto own = [] {
    // Left behind by a start that nobody answered: that was long ago.
    if (DIR *h = opendir(linuxHandDir().c_str())) {
      while (dirent *e = readdir(h)) if (e->d_name[0] != '.' || strlen(e->d_name) > 2) unlink((linuxHandDir() + "/" + e->d_name).c_str());
      closedir(h);
    }
    for (const auto &p : linuxGiven()) linuxAskFor(p);
    return true;
  };
  const int fd = open((home + "/.lock").c_str(), O_RDWR | O_CREAT | O_CLOEXEC, 0600); // stays open as long as this runs; never handed to another program
  if (fd < 0) { logf("no lock in %s: %s", home.c_str(), strerror(errno)); return own(); }
  const auto mine = [fd] {
    int r;
    while ((r = flock(fd, LOCK_EX | LOCK_NB)) != 0 && errno == EINTR) {}
    if (r && errno != EWOULDBLOCK) logf("no lock on this disk: %s", strerror(errno)); // some network folders can not do it: then without
    return r == 0 || errno != EWOULDBLOCK;
  };
  if (mine()) return own();
  std::string all;
  for (const auto &p : linuxGiven()) all += linuxSpelled(p) + "\n";
  ::mkdir(linuxHandDir().c_str(), 0700);
  const std::string to = linuxHandDir() + "/" + std::to_string(getpid()), part = linuxHandDir() + "/." + std::to_string(getpid());
  if (FILE *f = fopen(part.c_str(), "wb")) {
    fwrite(all.data(), 1, all.size(), f);
    fclose(f);
    rename(part.c_str(), to.c_str());
  }
  for (const double from = tick(); tick() - from < most; usleep(50000)) {
    if (access(to.c_str(), F_OK) != 0) { close(fd); logf("Drawslop is open already: it has been told"); return false; }
    if (mine()) return own();
  }
  unlink(to.c_str());
  close(fd);
  logf("Drawslop is open already, but does not answer. Close it and start again.");
  return false;
}
API int64_t ds_opened(uint8_t *o, size_t n) {
  linuxTaken();
  if (asked.empty()) return 0;
  const std::string p = asked.front();
  asked.pop_front();
  return out(p, o, n);
}
