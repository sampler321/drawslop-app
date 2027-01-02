// Linux filesystem, XDG data directory, safe fork/execvp dialogs/launchers, and /proc/meminfo.
#pragma once
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

static void linuxMkdirP(const std::string &path) {
  if (path.empty()) return;
  std::string cur;
  cur.reserve(path.size());
  for (size_t i = 0; i < path.size(); i++) {
    cur.push_back(path[i]);
    if (path[i] == '/' && cur.size() > 1) {
      ::mkdir(cur.c_str(), 0755);
    }
  }
  ::mkdir(cur.c_str(), 0755);
}

static bool linuxEndsWithCI(const std::string &s, const char *ext) {
  const size_t elen = strlen(ext);
  if (s.size() < elen + 1 || s[s.size() - elen - 1] != '.') return false;
  const size_t off = s.size() - elen;
  for (size_t i = 0; i < elen; i++) {
    if (std::tolower((unsigned char)s[off + i]) != std::tolower((unsigned char)ext[i])) return false;
  }
  return true;
}

static std::string linuxEnsureSaveExt(std::string path, uint32_t k) {
  static const char *X[14] = {
      "slop", "slop", "svg", "png", "svg", "png", "slopbrush", "slopbrush", "pdf", "jpg", "ai", "psd", "ttf", "ase"};
  if (k > 13) k = 13;
  if (linuxEndsWithCI(path, X[k])) return path;
  if (k == 9 && linuxEndsWithCI(path, "jpeg")) return path;
  path += ".";
  path += X[k];
  return path;
}

// Runs a helper process with argv (no shell) and captures stdout.
// Returns child exit code (0 on success, 127 if execvp failed, -1 on fork/pipe error).
static int linuxRunCapture(const std::vector<std::string> &args, std::string &stdoutOut) {
  stdoutOut.clear();
  if (args.empty()) return -1;
  // Build argv in parent before fork() so child only executes async-signal-safe syscalls.
  std::vector<char *> argv;
  argv.reserve(args.size() + 1);
  for (const auto &a : args) argv.push_back(const_cast<char *>(a.c_str()));
  argv.push_back(nullptr);

  int pipefd[2];
  if (pipe2(pipefd, O_CLOEXEC) != 0) return -1;

  const pid_t pid = fork();
  if (pid < 0) {
    close(pipefd[0]);
    close(pipefd[1]);
    return -1;
  }
  if (pid == 0) {
    close(pipefd[0]);
    dup2(pipefd[1], STDOUT_FILENO);
    close(pipefd[1]);
    int devnull = open("/dev/null", O_RDWR);
    if (devnull >= 0) {
      dup2(devnull, STDIN_FILENO);
      dup2(devnull, STDERR_FILENO);
      if (devnull > 2) close(devnull);
    }
    execvp(argv[0], argv.data());
    _exit(127);
  }

  close(pipefd[1]);
  char buf[512];
  for (;;) {
    // The window goes on answering the desktop meanwhile, or that says it hangs.
    struct pollfd q = {pipefd[0], POLLIN, 0};
    if (poll(&q, 1, 100) == 0) { dslx_wl_idle(); continue; }
    const ssize_t r = read(pipefd[0], buf, sizeof(buf));
    if (r > 0) stdoutOut.append(buf, (size_t)r);
    else if (r == 0) break;
    else if (errno != EINTR) break;
  }
  close(pipefd[0]);

  int status = 0;
  while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {}
  while (!stdoutOut.empty() && (stdoutOut.back() == '\n' || stdoutOut.back() == '\r')) {
    stdoutOut.pop_back();
  }
  if (WIFEXITED(status)) return WEXITSTATUS(status);
  return -1;
}

// Launches a detached process (double-fork to avoid zombies) with no shell.
static void linuxSpawnDetached(const std::vector<std::string> &args) {
  if (args.empty()) return;
  // Build argv in parent before fork() so child only executes async-signal-safe syscalls.
  std::vector<char *> argv;
  argv.reserve(args.size() + 1);
  for (const auto &a : args) argv.push_back(const_cast<char *>(a.c_str()));
  argv.push_back(nullptr);

  const pid_t pid = fork();
  if (pid < 0) return;
  if (pid == 0) {
    const pid_t pid2 = fork();
    if (pid2 == 0) {
      int devnull = open("/dev/null", O_RDWR);
      if (devnull >= 0) {
        dup2(devnull, STDIN_FILENO);
        dup2(devnull, STDOUT_FILENO);
        dup2(devnull, STDERR_FILENO);
        if (devnull > 2) close(devnull);
      }
      execvp(argv[0], argv.data());
      _exit(127);
    }
    _exit(0);
  }
  int status = 0;
  while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {}
}

API int64_t ds_datadir(uint8_t *o, size_t n) {
  std::string dir;
  if (const char *e = getenv("DS_DATA"); e && *e) {
    dir = e;
  } else if (const char *xdg = getenv("XDG_DATA_HOME"); xdg && *xdg) {
    dir = std::string(xdg) + "/drawslop";
  } else if (const char *home = getenv("HOME"); home && *home) {
    dir = std::string(home) + "/.local/share/drawslop";
  } else {
    dir = "/tmp/drawslop";
  }
  linuxMkdirP(dir);
  return out(dir, o, n);
}

API int64_t ds_files(const uint8_t *p, size_t n, uint8_t *o, size_t m) {
  const std::string d = wide(p, n);
  std::vector<std::string> v;
  if (DIR *h = opendir(d.c_str())) {
    while (dirent *e = readdir(h)) {
      std::string f = e->d_name;
      if (f.empty() || f[0] == '.') continue;
      struct stat s = {};
      if (::stat((d + "/" + f).c_str(), &s) == 0 && S_ISREG(s.st_mode)) {
        v.push_back(std::move(f));
      }
    }
    closedir(h);
  }
  std::sort(v.begin(), v.end());
  std::string r;
  for (const auto &f : v) {
    r += f;
    r += '\n';
  }
  return out(r, o, m);
}

API uint64_t ds_mtime(const uint8_t *p, size_t n) {
  struct stat s = {};
  if (::stat(wide(p, n).c_str(), &s) != 0) return 0;
  return (uint64_t)s.st_mtim.tv_sec * 1000000000ull + (uint64_t)s.st_mtim.tv_nsec;
}

API int32_t ds_put(const uint8_t *p, size_t n, const uint8_t *d, size_t m) {
  (void)p; (void)n; (void)d; (void)m;
  return -1; // Direct filesystem writes work on Linux, same as Windows.
}

API int32_t ds_backup(uint32_t, const uint8_t *, size_t, const uint8_t *, size_t) { return -1; }

#include "one.h"

/// Asks before a file is written over that the file window did not ask about: it was picked as "foo", and "foo.slop" is there.
static bool linuxReplace(const std::string &path, bool kde) {
  const size_t slash = path.find_last_of('/');
  const std::string text = "\"" + path.substr(slash == std::string::npos ? 0 : slash + 1) + "\" is already there. Replace it?";
  std::string no;
  if (kde) return linuxRunCapture({"kdialog", "--title", "Drawslop", "--warningyesno", text}, no) == 0;
  return linuxRunCapture({"zenity", "--question", "--no-markup", "--default-cancel", "--title=Drawslop", "--ok-label=Replace", "--cancel-label=Back", "--text=" + text}, no) == 0;
}

/// A filter for zenity that also finds IMG_0001.JPG: it takes capitals for other letters, and the files of most cameras have them. Written as *.[jJ][pP][gG], which people do not see.
static std::string linuxAnyCase(const char *f) {
  std::string o;
  const char *bar = strchr(f, '|');
  for (const char *c = f; *c; c++) {
    if (bar && c > bar && isalpha((unsigned char)*c)) { o += '['; o += (char)tolower((unsigned char)*c); o += (char)toupper((unsigned char)*c); o += ']'; }
    else o += *c;
  }
  return o;
}
/// What ds_dialog answers when this computer has nothing to pick a file with: the app says so, see App.ask_as.
static const int64_t NO_FILE_WINDOW = -2;

API int64_t ds_dialog(uint32_t k, uint8_t *o, size_t n) {
  if (script) { // a test says beforehand what is picked
    const char *env = getenv("DS_DIALOG");
    if (env && !strcmp(env, "none")) return NO_FILE_WINDOW;
    return env && *env ? out(std::string(env), o, n) : 0;
  }

  if (k == 14) { // a folder, for backups or an export
    std::string dir;
    int rc = linuxRunCapture({"zenity", "--file-selection", "--directory", "--title=Choose a folder"}, dir);
    if (rc == 127) rc = linuxRunCapture({"kdialog", "--getexistingdirectory", ".", "--title", "Choose a folder"}, dir);
    if (rc == 127) { logf("no file window: install zenity or kdialog"); return NO_FILE_WINDOW; }
    return rc == 0 && !dir.empty() ? out(dir, o, n) : 0;
  }

  k = std::min(k, 13u);
  const bool save = (k == 0 || k == 2 || k == 3 || k == 6 || (k >= 8 && k < 12));
  static const char *titles[14] = {
      "Save Drawslop document", "Open Drawslop document", "Export SVG", "Export PNG",
      "Open SVG", "Open Image", "Save Drawslop brush", "Open Brush",
      "Export PDF", "Export JPG", "Export Illustrator", "Export Photoshop", "Open Font", "Open Palette"};
  static const char *zFilters[14] = {
      "Drawslop document | *.slop",
      "Drawslop document | *.slop",
      "SVG | *.svg",
      "PNG image | *.png",
      "SVG artwork | *.svg",
      "Images | *.png *.jpg *.jpeg *.jfif *.bmp *.gif *.webp *.tif *.tiff *.heic *.heif *.avif",
      "Drawslop brush | *.slopbrush",
      "Brushes and artwork | *.brushset *.brush *.brushlibrary *.abr *.slopbrush *.ai *.svg",
      "PDF | *.pdf",
      "JPG image | *.jpg *.jpeg",
      "Illustrator | *.ai",
      "Photoshop | *.psd",
      "Fonts | *.ttf *.otf *.ttc *.otc",
      "Palettes | *.ase *.aco *.act *.gpl *.swatches *.hex *.pal *.txt"};
  static const char *kFilters[14] = {
      "*.slop|Drawslop document",
      "*.slop|Drawslop document",
      "*.svg|SVG",
      "*.png|PNG image",
      "*.svg|SVG artwork",
      "*.png *.jpg *.jpeg *.jfif *.bmp *.gif *.webp *.tif *.tiff *.heic *.heif *.avif|Images",
      "*.slopbrush|Drawslop brush",
      "*.brushset *.brush *.brushlibrary *.abr *.slopbrush *.ai *.svg|Brushes and artwork",
      "*.pdf|PDF",
      "*.jpg *.jpeg|JPG image",
      "*.ai|Illustrator",
      "*.psd|Photoshop",
      "*.ttf *.otf *.ttc *.otc|Fonts",
      "*.ase *.aco *.act *.gpl *.swatches *.hex *.pal *.txt|Palettes"};

  std::string proposed;
  if (save) {
    size_t z = 0;
    while (z < n && o[z]) z++;
    proposed = z ? wide(o, z) : "Untitled";
    for (char &c : proposed) {
      if ((unsigned char)c < 32 || strchr("<>:\"/\\|?*", c)) c = '-';
    }
    if (proposed.size() > 200) proposed.resize(200);
    proposed = linuxEnsureSaveExt(proposed, k);
  }

  for (;;) {
    std::vector<std::string> zargs = {"zenity", "--file-selection", std::string("--title=") + titles[k]};
    if (save) {
      zargs.push_back("--save");
      zargs.push_back("--confirm-overwrite");
      zargs.push_back(std::string("--filename=") + proposed);
    }
    zargs.push_back("--file-filter=" + linuxAnyCase(zFilters[k]));
    zargs.push_back("--file-filter=All files | *");

    std::string picked;
    bool kde = false;
    int rc = linuxRunCapture(zargs, picked);
    if (rc == 127) {
      kde = true;
      std::string kStart = ".";
      if (save) kStart = (!proposed.empty() && proposed[0] == '-') ? ("./" + proposed) : proposed;
      rc = linuxRunCapture({"kdialog", save ? "--getsavefilename" : "--getopenfilename", kStart, kFilters[k], "--title", titles[k]}, picked);
      if (rc == 127) { logf("no file window: install zenity or kdialog"); return NO_FILE_WINDOW; }
    }
    if (rc != 0 || picked.empty()) return 0;
    if (!save) return out(picked, o, n);
    const std::string full = linuxEnsureSaveExt(picked, k);
    struct stat s = {};
    if (full == picked || ::lstat(full.c_str(), &s) != 0 || linuxReplace(full, kde)) return out(full, o, n);
    proposed = full; // back to the file window, with that name
  }
}

API int64_t ds_clip(uint32_t how, const uint8_t *p, size_t n, uint8_t *o, size_t m) {
  if (script && !getenv("DS_CLIP")) return 0; // a test takes nothing that somebody copied meanwhile
  if (!how) { dslx_clip_mine(); return 0; }
  if (how == 2) return dslx_clip_give(wide(p, n).c_str());
  char b[4096];
  return dslx_clip_take(wide(p, n).c_str(), b, sizeof b) ? out(std::string(b), o, m) : 0;
}

API void ds_reveal(const uint8_t *p, size_t n) {
  if (!n) return;
  linuxSpawnDetached({"xdg-open", wide(p, n)});
}

API int32_t ds_share(const uint8_t *p, size_t n) {
  if (!n) return 0;
  const std::string path = wide(p, n);
  const size_t slash = path.find_last_of('/');
  const std::string dir = (slash == std::string::npos) ? "." : (slash == 0 ? "/" : path.substr(0, slash));
  linuxSpawnDetached({"xdg-open", dir});
  return 0;
}

API uint32_t ds_left(void) {
  double left = 0.0;
  if (FILE *f = fopen("/proc/meminfo", "r")) {
    char b[256];
    long k = 0;
    while (fgets(b, sizeof(b), f)) {
      if (sscanf(b, "MemAvailable: %ld", &k) == 1) {
        left = (double)k / 1024.0;
        break;
      }
    }
    fclose(f);
  }
  if (left <= 0.0) return 0;
  if (getenv("DS_SCRIPT")) {
    if (const char *z = getenv("DS_LEFT"); z && *z) {
      long a = 0, r = 0;
      if (FILE *f = fopen("/proc/self/statm", "r")) {
        if (fscanf(f, "%ld %ld", &a, &r) != 2) r = 0;
        fclose(f);
      }
      left = atof(z) - (double)r * (double)sysconf(_SC_PAGESIZE) / 1048576.0;
    }
  }
  return (uint32_t)std::clamp(left, 1.0, 1e6);
}

API void ds_export_log(const uint8_t *p, size_t n, const uint8_t *path, size_t m) {
  static double from = 0.0;
  if (!n) { from = tick(); return; }
  struct stat a = {};
  if (m) ::stat(wide(path, m).c_str(), &a);
  logf("export %.*s: %.2f s, %.2f MB file", (int)n, (const char *)p, (tick() - from) / 1000.0, (double)a.st_size / 1048576.0);
}
