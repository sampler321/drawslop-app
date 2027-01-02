// A newer version, see native/update.h: of the AppImage the file itself, of an installed one the program in ~/.local/bin, by the install.sh that comes with it. curl or wget brings it in.
#pragma once
#include <atomic>
static std::atomic<int> updPart{0};
#include <sys/wait.h>
#ifndef DS_VERSION
#define DS_VERSION ""
#endif
static bool updTest() { return true; }
static std::string updOwn() { const char *v = getenv("DS_VERSION"); return v ? v : DS_VERSION; }
static std::string updSelf() { return linuxReal("/proc/self/exe"); }
static std::string updImage() { const char *a = getenv("APPIMAGE"); return a && access(a, W_OK) == 0 ? a : ""; }
static std::string updKind() {
#if defined(__aarch64__)
  const std::string cpu = "aarch64";
#else
  const std::string cpu = "x86_64";
#endif
  if (!updImage().empty()) return "appimage-" + cpu;
  const char *h = getenv("HOME");
  return h && updSelf() == linuxReal(std::string(h) + "/.local/bin/drawslop") ? "linux-" + cpu : "";
}
static std::string updRoom() {
  const char *c = getenv("XDG_CACHE_HOME"), *h = getenv("HOME");
  const std::string at = c && *c ? c : std::string(h ? h : "/tmp") + "/.cache";
  mkdir(at.c_str(), 0700); mkdir((at + "/drawslop-update").c_str(), 0700);
  return at + "/drawslop-update";
}
/// Runs a program and takes what it says. No shell: nothing of an address or a name is ever read as a command.
static bool updRun(std::vector<std::string> v, std::string *say) {
  int p[2]; if (pipe2(p, O_CLOEXEC)) return false;
  std::vector<char *> a; for (auto &s : v) a.push_back(&s[0]); a.push_back(nullptr);
  const pid_t id = fork();
  if (!id) { dup2(p[1], 1); int n = open("/dev/null", O_RDWR); dup2(n, 0); dup2(n, 2); execvp(a[0], a.data()); _exit(127); }
  close(p[1]);
  char b[4096]; for (ssize_t n; id > 0 && ((n = read(p[0], b, sizeof b)) > 0 || (n < 0 && errno == EINTR));) if (n > 0 && say && say->size() < 1u << 20) say->append(b, (size_t)n);
  close(p[0]); int st = 1; if (id > 0) while (waitpid(id, &st, 0) < 0 && errno == EINTR) {}
  return id > 0 && WIFEXITED(st) && WEXITSTATUS(st) == 0;
}
static bool updGet(const std::string &url, const std::string &file, std::string *text) {
  const std::string to = file.empty() ? "-" : file;
  return updRun({"curl", "-fsSL", "--connect-timeout", "15", "-A", "Drawslop", "-o", to, url}, text) || updRun({"wget", "-q", "-T", "15", "-U", "Drawslop", "-O", to, url}, text);
}
static std::string updSum(const std::string &file) { std::string s; return updRun({"sha256sum", file}, &s) && s.size() > 64 ? s.substr(s[0] == '\\' ? 1 : 0, 64) : ""; }
/// Starts `me` as soon as this one is gone.
static bool linuxStartAgain(const std::string &me) {
  // Not before that: two at once would hand their files to each other. Z: it has ended, and nobody took note of it.
  char mine[32]; snprintf(mine, sizeof mine, "%d", (int)getpid());
  const pid_t id = fork();
  if (!id) {
    setsid(); for (int f = 3; f < 256; f++) close(f);
    if (fork()) _exit(0);
    execl("/bin/sh", "sh", "-c", "while kill -0 \"$1\" 2>/dev/null && ! grep -q \"^State:.Z\" /proc/$1/status 2>/dev/null; do sleep 0.2; done; exec \"$2\"", "sh", mine, me.c_str(), (char *)nullptr); _exit(127);
  }
  waitpid(id, nullptr, 0); return id > 0;
}
static bool updStart(const std::string &file) {
  const std::string image = updImage(), me = image.empty() ? updSelf() : image;
  if (!image.empty()) {
    const std::string next = image + ".new"; std::string none;
    if (!updRun({"cp", "--", file, next}, &none) || chmod(next.c_str(), 0755) || rename(next.c_str(), image.c_str())) { remove(next.c_str()); return false; }
  } else {
    const std::string at = updRoom() + "/new"; std::string none;
    updRun({"rm", "-rf", "--", at}, &none); mkdir(at.c_str(), 0700);
    if (!updRun({"tar", "-xzf", file, "-C", at}, &none) || !updRun({"sh", at + "/drawslop/install.sh"}, &none)) return false;
  }
  remove(file.c_str());
  return linuxStartAgain(me);
}
static void updPage(const std::string &u) { linuxSpawnDetached({"xdg-open", u}); }
static void updClose() { closing = true; push(9, 0, 0, 0, 0, 0, 0); }
#include "../update.h"
/// The graphics went away, and the app is closing, which saves: it comes back with the drawing open, as on Windows and Android. A driver that goes away again and again gets a moment, and four times in a row is no use.
static void lostAgain() {
  const char *e = getenv("DS_LOST");
  const int n = nowms() < 20000 ? (e ? atoi(e) : 0) + 1 : 1;
  if (n > 3) { logf("four times in a row: not started again"); return; }
  setenv("DS_LOST", std::to_string(n).c_str(), 1);
  const std::string image = updImage();
  if (!linuxStartAgain(image.empty() ? updSelf() : image)) logf("could not be started again");
}
