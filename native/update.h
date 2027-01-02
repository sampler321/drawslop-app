// A newer version, from inside the app: asks the website which one is the newest, brings it in when that is wanted, and puts it in place while the app is closed. For Windows, Linux and
// the Mac; on Android the system itself puts it in place, see android/update.h. An iPad lets only its own shop put in apps, so there it leads to that.
// All it ever sends is the question for one small list, the same for everybody: https://drawslop.pages.dev/latest.txt, lines of "kind version sum address". What comes in has to have that sum.
// Each system has, before this is included: updOwn() its version, updKind() its line in the list (empty: it can't be done here, the website is shown), updGet() brings an address into
// `text` or a file, updSum() the SHA-256 of a file, updStart() has a file put in place as soon as the app is gone and starts that again, updPage() shows an address, updClose() closes the app, updRoom() a folder; updPart is how much has come in, in percent.
#pragma once
#include <atomic>
#include <mutex>
#include <string>
#include <thread>
#include <cstdlib>
#include <cstring>
#define UPD_LIST "https://drawslop.pages.dev/latest.txt"
#ifndef UPD_PAGE
#define UPD_PAGE "https://drawslop.pages.dev"
#endif
#if defined(_WIN32)
#define UPD_LINE "win"
#elif defined(DRAWSLOP_MAC)
#define UPD_LINE "mac"
#elif defined(__APPLE__)
#define UPD_LINE "ipad"
#elif defined(__ANDROID__)
#define UPD_LINE "android"
#elif defined(__aarch64__)
#define UPD_LINE "linux-aarch64"
#else
#define UPD_LINE "linux-x86_64"
#endif
// What a system may say of its own before this: how it is called while it comes in, what it means that the list has nothing for this system, why something did not come in, whether a file is
// the real one, how bringing in is stopped, and where state 7 leads.
#ifndef UPD_COMING
#define UPD_COMING 3
#define UPD_NONE 5
#define updWhy() 6
#define updRight(file) true
#define updHalt()
#define updHome() updPage(UPD_PAGE)
#endif
// 0 nothing yet, 1 asking, 2 known, 3 coming in, 4 it is there, 5 no answer, 6 it did not come in, 7 only a shop or the website can do it, 8 the system asks the person something, 9 being put in
// place, 10 no room for it, 11 not the real one, 12 stopped when the system asked: it is still there, 13 the system would not put it in, 14 as 3, and it can be stopped, 15 that was done
static std::atomic<int> updState{0};
static std::mutex updLock;
static struct UpdLine { std::string version, sum, url, file; } updNew;
/// The number at the end of a version: 0.1.1783 is 1783.
static long updNumber(const std::string &v) { const size_t d = v.rfind('.'); return d == std::string::npos ? 0 : atol(v.c_str() + d + 1); }
/// The line of this kind in the list. Anything that is not as it should be is none.
static bool updRead(const std::string &list, const std::string &kind, UpdLine &o) {
  for (size_t i = 0; i < list.size();) {
    size_t e = list.find('\n', i); if (e == std::string::npos) e = list.size();
    char k[64], v[64], s[80], u[512];
    if (e - i < 700 && sscanf(list.substr(i, e - i).c_str(), "%63s %63s %79s %511s", k, v, s, u) == 4 && kind == k) {
      const std::string url = u, at = "https://";
      if (updNumber(v) <= 0 || strlen(s) != 64 || strspn(s, "0123456789abcdef") != 64 || (url.compare(0, at.size(), at) && !getenv("DS_UPDATE"))) return false;
      o.version = v; o.sum = s; o.url = url; return true;
    }
    i = e + 1;
  }
  return false;
}
static std::string updList() { if (const char *t = getenv("DS_UPDATE")) if (updTest()) return t; return UPD_LIST; }
static void updAsk() {
  int was = updState; if (was == 1 || was == 3 || was == 4 || (was > 6 && was != 10 && was != 11 && was != 13 && was != 15)) return;
  updState = 1;
  std::thread([] {
    std::string text; UpdLine l; const std::string k = updKind();
    const bool came = updGet(updList(), "", &text), ok = came && (k.empty() ? updRead(text, UPD_LINE, l) || updRead(text, "any", l) : updRead(text, k, l)); // one that can't replace itself still only hears of what there is for its own system
    { std::lock_guard<std::mutex> g(updLock); if (ok) updNew = l; }
    updState = ok ? 2 : came && updRead(text, "any", l) ? UPD_NONE : 5; // a page of a hotel that wants a name first is no list
  }).detach();
}
static void updLoad() {
  const int was = updState;
  if (was == 7) { updHome(); return; }
  if (was != 2 && was != 6 && was != 10 && was != 11 && was != 13 && was != 15) return;
  UpdLine l; { std::lock_guard<std::mutex> g(updLock); l = updNew; }
  if (l.version.empty()) return;
  if (updKind().empty()) { updPage(UPD_PAGE); return; }
#ifdef UPD_SHOP
  updShop(l.url); return;
#endif
  updPart = 0; updState = UPD_COMING;
  std::thread([l] {
    const size_t s = l.url.rfind('/'); const std::string file = updRoom() + "/" + l.version + "-" + l.url.substr(s + 1);
    const int how = !updGet(l.url, file, nullptr) ? updWhy() : updSum(file) == l.sum && updRight(file) ? 4 : 11;
    if (how != 4) remove(file.c_str());
    { std::lock_guard<std::mutex> g(updLock); updNew.file = file; }
    updState = how;
  }).detach();
}
/// what: 0 asks for the newest version, 1 only tells how it goes: "own version|newest|state|percent", 2 brings it in, 3 puts it in place and starts the app again, 4 opens the page to report a problem, 5 stops bringing it in, 6 opens the page to get it from.
extern "C" int64_t ds_update(uint32_t what, uint8_t *o, size_t n) {
  // A test only asks when it is about this.
  if (what == 0 && !(getenv("DS_SCRIPT") && !getenv("DS_UPDATE"))) updAsk();
  if (what == 2) updLoad();
  if (what == 5 && updState == UPD_COMING) updHalt();
  if (what == 6) updPage(UPD_PAGE);
  if (what == 3 && (updState == 4 || updState == 8 || updState == 12)) { std::string f; { std::lock_guard<std::mutex> g(updLock); f = updNew.file; } if (updStart(f)) updClose(); else updState = 13; }
#if defined(_WIN32)
#define UPD_SYSTEM "Windows"
#elif defined(DRAWSLOP_MAC)
#define UPD_SYSTEM "Mac"
#elif defined(__APPLE__)
#define UPD_SYSTEM "iPad"
#elif defined(__ANDROID__)
#define UPD_SYSTEM "Android"
#else
#define UPD_SYSTEM "Linux"
#endif
  // Somebody has something to report: the page for that, with the version already in it. Nothing goes there before they send it.
  if (what == 4) updPage("https://github.com/sampler321/drawslop-app/issues/new?body=" + ("Drawslop%20" + updOwn()) + "%20on%20" UPD_SYSTEM "%0A%0A");
  std::string v; { std::lock_guard<std::mutex> g(updLock); v = updNew.version; }
  const std::string s = updOwn() + "|" + v + "|" + std::to_string((int)updState) + "|" + std::to_string((int)updPart);
  if (s.size() > n) return 0;
  memcpy(o, s.data(), s.size()); return (int64_t)s.size();
}
