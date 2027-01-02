// When the app was closed unexpectedly it says so at the next start, and keeps a note: when, why as far as it knows, what somebody was doing, and where in the program.
// As android/crash.h: what was going on is kept in a small file that is also memory (blackbox), which is still there when the app is gone. The note is in crashes.txt next
// to the drawings and goes nowhere. Closed on purpose, by the desktop too: `on` is 0 then, and nothing is said.
#pragma once
#include <cerrno>
#include <execinfo.h>
#include <fcntl.h>
#include <link.h>
#include <signal.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/ucontext.h>
#include <unistd.h>
#include <ctime>
#include <string>
#include <thread>

struct BlackBox {
  uint32_t magic;
  volatile int32_t on, sig, n, pid;
  double from, beat;
  float left, used;
  uint64_t at, base, end, pc[48];
  char doing[200], ver[40];
};
static BlackBox *box;
static const uint32_t BOX = 0xD5B0C301;
static const int B_CHECK = 100;
static std::string boxDir;
static char boxMaps[600];
static const int BOX_SIGS[] = {SIGSEGV, SIGBUS, SIGABRT, SIGTRAP, SIGILL, SIGFPE};
static std::string updOwn();

static double boxNow() { timespec t; clock_gettime(CLOCK_REALTIME, &t); return (double)t.tv_sec + t.tv_nsec / 1e9; }
/// A process that was split off to start something else has the same memory: what becomes of it is not about the app.
static bool boxMine() { return box && box->pid == getpid(); }
/// Which files lie where in memory right now: the places only mean something with that.
static void boxWhere() {
  int a = open("/proc/self/maps", O_RDONLY | O_CLOEXEC), b = open(boxMaps, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
  static char q[4096];
  if (a >= 0 && b >= 0) for (ssize_t n; (n = read(a, q, sizeof q)) > 0;) if (write(b, q, (size_t)n) != n) break;
  if (a >= 0) close(a);
  if (b >= 0) close(b);
}
/// Who called whom. pc: where it went wrong, which comes first. What is known so far is kept at once, in case a spoiled stack ends this too.
static void boxWalk(uint64_t pc) {
  if (pc) { box->pc[0] = pc; box->n = 1; }
  void *p[48];
  const int n = backtrace(p, 48);
  int from = 0;
  if (pc) for (int i = 0; i < n; i++) if ((uint64_t)p[i] == pc) from = i + 1;
  int k = pc ? 1 : 0;
  for (int i = from; i < n && k < 48; i++) box->pc[k++] = (uint64_t)p[i];
  box->n = k;
}
/// After this the system does with it what it always does.
static void crashed(int s, siginfo_t *i, void *u) {
  if (boxMine() && !box->sig) {
    box->sig = s;
    box->at = i && i->si_code > 0 ? (uint64_t)i->si_addr : 0;
    const auto &m = ((ucontext_t *)u)->uc_mcontext;
#if defined(__x86_64__)
    const uint64_t pc = (uint64_t)m.gregs[REG_RIP];
#else
    const uint64_t pc = m.pc;
#endif
    boxWhere();
    boxWalk(pc);
  }
  signal(s, SIG_DFL);
  if (!i || i->si_code <= 0) syscall(SYS_tgkill, getpid(), syscall(SYS_gettid), s);
}
/// The desktop is closed, or somebody ends the app from outside. It closes as when its window is closed, which saves: the line drawn last was lost when this ended it at once. See ds_pump().
/// Asked the same a second time, or when it has not come to that in twenty seconds, it ends where it is.
static volatile sig_atomic_t boxTold;
static void boxAsked(int s) {
  signal(s, SIG_DFL);
  if (!boxMine()) { raise(s); return; } // split off to start something else
  box->on = 0;
  if (boxTold) return; // another word for the same: logging off can say it in two ways
  boxTold = 1;
  signal(SIGALRM, SIG_DFL);
  alarm(20);
}
/// A check of the app itself that fails ends it with _exit: no signal. So that is written down here; 0 is the end of the app as it should be.
extern "C" __attribute__((noreturn)) void _exit(int c) {
  if (c && boxMine() && box->on && !box->sig) { box->sig = B_CHECK; boxWhere(); boxWalk(0); }
  for (;;) syscall(SYS_exit_group, c);
}

static std::string boxText(const std::string &p) {
  std::string s;
  if (FILE *f = fopen(p.c_str(), "rb")) { char q[4096]; for (size_t n; (n = fread(q, 1, sizeof q, f)) > 0;) s.append(q, n); fclose(f); }
  return s;
}
static void boxAdd(const std::string &p, const std::string &s, const char *how) { if (FILE *f = fopen(p.c_str(), how)) { fwrite(s.data(), 1, s.size(), f); fclose(f); } }
static std::string boxWhen(double t) { time_t s = (time_t)t; tm q = {}; localtime_r(&s, &q); char b[40]; strftime(b, 40, "%Y-%m-%d %H:%M:%S", &q); return b; }
static const char *sigName(int s) {
  switch (s) {
    case SIGSEGV: return "SIGSEGV, memory that is not there";
    case SIGBUS: return "SIGBUS, memory that is not there";
    case SIGABRT: return "SIGABRT, the app stopped itself";
    case SIGTRAP: return "SIGTRAP, a check failed";
    case SIGILL: return "SIGILL, a check failed";
    case SIGFPE: return "SIGFPE, a sum that can not be done";
    case B_CHECK: return "a check failed, the app stopped itself";
  }
  return "signal";
}
static void boxMem() {
  if (!box) return;
  box->beat = boxNow();
  if (FILE *f = fopen("/proc/meminfo", "r")) {
    char b[200];
    long k;
    while (fgets(b, sizeof b, f)) if (sscanf(b, "MemAvailable: %ld", &k) == 1) { box->left = (float)k / 1024; break; }
    fclose(f);
  }
  long a, r;
  if (FILE *f = fopen("/proc/self/statm", "r")) { if (fscanf(f, "%ld %ld", &a, &r) == 2) box->used = (float)r * (float)sysconf(_SC_PAGESIZE) / 1048576; fclose(f); }
}
/// The places as file and distance into it, which `llvm-addr2line -e drawslop` understands.
static std::string boxPlaces(const BlackBox &w, const std::string &maps) {
  std::string r;
  for (int k = 0; k < w.n && k < 48; k++) {
    const unsigned long long p = w.pc[k];
    char b[200];
    snprintf(b, sizeof b, " %llx", p);
    if (p >= w.base && p < w.end) snprintf(b, sizeof b, " drawslop+%llx", p - (unsigned long long)w.base);
    else for (size_t i = 0; i < maps.size();) {
      size_t e = maps.find('\n', i);
      if (e == std::string::npos) e = maps.size();
      const std::string l = maps.substr(i, e - i);
      i = e + 1;
      unsigned long long x, y, o;
      int at = 0;
      if (sscanf(l.c_str(), "%llx-%llx %*s %llx %*s %*s %n", &x, &y, &o, &at) < 3 || p < x || p >= y) continue;
      const char *f = at && (size_t)at < l.size() ? l.c_str() + at : "?";
      if (const char *q = strrchr(f, '/')) f = q + 1;
      snprintf(b, sizeof b, " %.60s+%llx", f, p - x + o);
      break;
    }
    r += b;
  }
  return r;
}
/// What the runtime said, from where it says what went wrong.
static std::string boxSaid(std::string s) {
  size_t k = s.find("blood trap");
  if (k == std::string::npos) k = s.find("blood crash");
  s = k != std::string::npos ? s.substr(k) : s.size() > 700 ? s.substr(s.size() - 700) : s;
  if (s.size() > 700) s.resize(700);
  for (auto &c : s) if (c == '\r' || c == '\n') c = ' ';
  return s;
}
/// Writes down how the last one ended.
static void boxTell(BlackBox &w, const std::string &words) {
  if (!w.sig && !w.on) return;
  w.doing[199] = 0;
  w.ver[39] = 0;
  const double end = w.beat > 0 ? w.beat : w.from;
  const std::string why = w.sig ? sigName(w.sig) : w.left > 0 && w.left < 700 ? "no error: closed from outside, most likely for want of memory" : "no error: closed from outside, or the computer stopped";
  char b[900];
  snprintf(b, sizeof b, "%s, version %s for Linux: closed unexpectedly after %.0f s: ", boxWhen(end).c_str(), w.ver, std::max(0., end - w.from));
  std::string s = b + why;
  snprintf(b, sizeof b, "\n  %s\n  %.0f MB in use, %.0f MB left on the computer\n", w.doing[0] ? w.doing : "starting", w.used, w.left);
  s += b;
  const std::string said = w.sig ? boxSaid(words) : "";
  if (!said.empty()) s += "  said: " + said + "\n";
  if (w.sig && w.n > 0) { snprintf(b, 60, "  at %llx, in the program at", (unsigned long long)w.at); s += b + boxPlaces(w, boxText(boxMaps)) + "\n"; }
  const std::string c = boxDir + "/crashes.txt", old = boxText(c);
  if (old.size() > 24576) boxAdd(c, old.substr(old.size() - 16384), "wb");
  boxAdd(c, s, "ab");
  boxAdd(boxDir + "/crashed.txt", "1", "wb");
  logf("%s", s.c_str());
}
extern "C" void __blood_rt_trap(char, int64_t); // for the test below: a check of the runtime that fails
/// `dir`: where the drawings are. Only for the one copy of the app that works in there.
static void boxStart(std::string dir) {
  while (dir.size() > 1 && dir.back() == '/') dir.pop_back();
  if (box || dir.empty()) return;
  boxDir = dir;
  snprintf(boxMaps, sizeof boxMaps, "%s/blackbox.maps", dir.c_str());
  const std::string p = dir + "/blackbox", said = p + ".txt";
  const int f = open(p.c_str(), O_RDWR | O_CREAT | O_CLOEXEC, 0600);
  if (f < 0) return;
  static BlackBox was;
  const bool had = read(f, &was, sizeof was) == (ssize_t)sizeof was && was.magic == BOX;
  // Room for it first: on a full disk the memory below would be there, but the first word written into it would end the app, at every start.
  const int full = posix_fallocate(f, 0, 4096);
  if (full == ENOSPC || full == EDQUOT || (full && ftruncate(f, 4096))) { close(f); return; }
  if (had) boxTell(was, boxText(said));
  unlink(boxMaps);
  void *m = mmap(nullptr, sizeof(BlackBox), PROT_READ | PROT_WRITE, MAP_SHARED, f, 0);
  close(f);
  if (m == MAP_FAILED) return;
  memset(m, 0, sizeof(BlackBox));
  auto *b = (BlackBox *)m;
  b->magic = BOX;
  b->pid = getpid();
  b->from = boxNow();
  dl_iterate_phdr([](dl_phdr_info *i, size_t, void *o) {
    auto *b = (BlackBox *)o;
    const uint64_t me = (uint64_t)&boxNow;
    for (int k = 0; k < i->dlpi_phnum; k++) {
      const auto &h = i->dlpi_phdr[k];
      const uint64_t a = i->dlpi_addr + h.p_vaddr;
      if (h.p_type == PT_LOAD && me >= a && me < a + h.p_memsz) { b->base = i->dlpi_addr; b->end = a + h.p_memsz; return 1; }
    }
    return 0;
  }, b);
  snprintf(b->ver, sizeof b->ver, "%s", updOwn().empty() ? "built from source" : updOwn().c_str());
  box = b;
  boxMem();
  // The runtime says on the error output which check failed, in which function, at which line. Started from the desktop nobody reads that: it goes in a file here.
  struct stat q = {};
  if (!isatty(2) && !(fstat(2, &q) == 0 && S_ISREG(q.st_mode))) {
    const int e = open(said.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_APPEND | O_CLOEXEC, 0600);
    if (e >= 0) { dup2(e, 2); close(e); }
  } else unlink(said.c_str());
  void *once[2];
  backtrace(once, 2); // brings in what it needs now: later may be too late
  static char spare[65536]; // for a stack that is full
  stack_t st = {};
  st.ss_sp = spare;
  st.ss_size = sizeof spare;
  sigaltstack(&st, nullptr);
  struct sigaction a = {};
  a.sa_sigaction = crashed;
  a.sa_flags = SA_SIGINFO | SA_ONSTACK;
  for (int s : BOX_SIGS) sigaction(s, &a, nullptr);
  for (int s : {SIGTERM, SIGHUP, SIGINT}) signal(s, boxAsked);
  on_exit([](int c, void *) { if (!boxMine() || box->sig) return; if (c && box->on) { box->sig = B_CHECK; boxWhere(); boxWalk(0); } else box->on = 0; }, nullptr);
  box->on = 1;
  std::thread([] { for (;;) { sleep(1); if (box->on && !box->sig) boxMem(); } }).detach();
  // For a test: DS_CRASH=segv, abort, check or gone (without an error, as when memory runs out), after five seconds.
  if (const char *z = getenv("DS_CRASH")) {
    const std::string w = z;
    std::thread([w] {
      sleep(5);
      if (w == "segv") *(volatile int *)16 = 1;
      if (w == "abort") abort();
      if (w == "check") __blood_rt_trap(4, 0);
      if (w == "asked") kill(getpid(), SIGTERM);
      if (w == "gone") kill(getpid(), SIGKILL);
    }).detach();
  }
}
/// Ends on purpose, with words of its own.
static void boxOff() { if (box) box->on = 0; }
/// What somebody is doing, in a few words; told when it changes.
API void ds_doing(const uint8_t *p, size_t n) {
  if (!box) return;
  n = std::min(n, sizeof box->doing - 1);
  memcpy(box->doing, p, n);
  box->doing[n] = 0;
}
