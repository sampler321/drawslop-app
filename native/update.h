// A newer version, from inside the app: asks the website which one is the newest, brings it in when that is wanted, and puts it in place while the app is closed. For Windows, Linux and
// the Mac; an iPad and an Android tablet let only their own shop put in apps, so there it leads to that.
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
#elif defined(__aarch64__)
#define UPD_LINE "linux-aarch64"
#else
#define UPD_LINE "linux-x86_64"
#endif
// 0 nothing yet, 1 asking, 2 known, 3 coming in, 4 it is there, 5 no answer, 6 it did not come in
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
  int was = updState; if (was == 1 || was == 3 || was == 4) return;
  updState = 1;
  std::thread([] {
    std::string text; UpdLine l; const std::string k = updKind();
    const bool ok = updGet(updList(), "", &text) && (k.empty() ? updRead(text, UPD_LINE, l) || updRead(text, "any", l) : updRead(text, k, l)); // one that can't replace itself still only hears of what there is for its own system
    { std::lock_guard<std::mutex> g(updLock); if (ok) updNew = l; }
    updState = ok ? 2 : 5;
  }).detach();
}
static void updLoad() {
  if (updState != 2 && updState != 6) return;
  UpdLine l; { std::lock_guard<std::mutex> g(updLock); l = updNew; }
  if (l.version.empty()) return;
  if (updKind().empty()) { updPage(UPD_PAGE); return; }
#ifdef UPD_SHOP
  updShop(l.url); return;
#endif
  updPart = 0; updState = 3;
  std::thread([l] {
    const size_t s = l.url.rfind('/'); const std::string file = updRoom() + "/" + l.version + "-" + l.url.substr(s + 1);
    const bool ok = updGet(l.url, file, nullptr) && updSum(file) == l.sum;
    if (!ok) remove(file.c_str());
    { std::lock_guard<std::mutex> g(updLock); updNew.file = file; }
    updState = ok ? 4 : 6;
  }).detach();
}
/// what: 0 asks for the newest version, 1 only tells how it goes: "own version|newest|state|percent", 2 brings it in, 3 puts it in place and starts the app again, 4 opens the page to report a problem.
extern "C" int64_t ds_update(uint32_t what, uint8_t *o, size_t n) {
  // A test only asks when it is about this.
  if (what == 0 && !(getenv("DS_SCRIPT") && !getenv("DS_UPDATE"))) updAsk();
  if (what == 2) updLoad();
  if (what == 3 && updState == 4) { std::string f; { std::lock_guard<std::mutex> g(updLock); f = updNew.file; } if (updStart(f)) updClose(); else updState = 6; }
#if defined(_WIN32)
#define UPD_SYSTEM "Windows"
#elif defined(DRAWSLOP_MAC)
#define UPD_SYSTEM "Mac"
#elif defined(__APPLE__)
#define UPD_SYSTEM "iPad"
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
