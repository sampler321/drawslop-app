// A computer with two graphics cards: the desktop runs on the one that saves power, and so did the app unless it was started from the list of apps (drawslop.desktop asks for the fast one there).
// Started from a terminal, or as the AppImage, it looks for itself. DRAWSLOP_GPU=desktop keeps to the card of the desktop; whoever said something else already (DRI_PRIME, or the
// desktop itself) is left alone. If the fast one can not do it the app starts once more on the other, see noGraphics().
#pragma once
#include <unistd.h>
#include <limits.h>
struct Card { std::string pci, driver; unsigned vendor = 0; bool boot = false; double vram = 0; int rank = 0; };
static std::string cardSays(const std::string& path) {
 char b[64] = "";
 if (FILE* f = fopen(path.c_str(), "r")) { if (!fgets(b, sizeof b, f)) b[0] = 0; fclose(f); }
 return b;
}
static std::string cardLink(const std::string& path) {
 char b[PATH_MAX];
 const ssize_t n = readlink(path.c_str(), b, sizeof b - 1);
 if (n <= 0) return "";
 const std::string s(b, (size_t)n);
 return s.substr(s.find_last_of('/') + 1);
}
/// The cards that can draw, as /sys tells them.
static std::vector<Card> cardsIn(const std::string& sys) {
 std::vector<Card> v;
 for (int i = 128; i < 144; i++) {
  const std::string d = sys + "/class/drm/renderD" + std::to_string(i) + "/device";
  Card c;
  c.pci = cardLink(d);
  unsigned a, bus, e, g;
  if (sscanf(c.pci.c_str(), "%x:%x:%x.%x", &a, &bus, &e, &g) != 4) continue; // not on the bus of a PC
  c.driver = cardLink(d + "/driver");
  c.vendor = (unsigned)strtoul(cardSays(d + "/vendor").c_str(), nullptr, 16);
  c.boot = atoi(cardSays(d + "/boot_vga").c_str()) == 1;
  c.vram = atof(cardSays(d + "/mem_info_vram_total").c_str());
  // 2: a card of its own. 1: part of the processor. 0: one whose free driver leaves it at its slowest.
  c.rank = c.driver == "nvidia" ? 2 : c.driver == "nouveau" || c.driver.empty() ? 0 : c.vendor == 0x1002 ? c.vram >= 3.5e9 ? 2 : 1 : c.vendor == 0x8086 ? bus ? 2 : 1 : 0;
  v.push_back(c);
 }
 return v;
}
/// Which of them to ask for; -1: the desktop's own is as good, or nobody knows which that is.
static int cardBest(const std::vector<Card>& v) {
 int boot = -1, best = -1;
 for (size_t i = 0; i < v.size(); i++) if (v[i].boot) boot = boot < 0 ? (int)i : -2;
 if (boot < 0) return -1;
 for (size_t i = 0; i < v.size(); i++) if (v[i].rank > v[(size_t)boot].rank && (best < 0 || v[i].rank > v[(size_t)best].rank)) best = (int)i;
 return best;
}
static const char* const CARD_WORDS[] = { "DRI_PRIME", "__NV_PRIME_RENDER_OFFLOAD", "__GLX_VENDOR_LIBRARY_NAME" };
/// Before anything of the graphics is loaded.
static void cardAsk(const std::string& sys = "/sys") {
 const char* w = getenv("DRAWSLOP_GPU");
 if (w && !strcmp(w, "desktop")) return;
 for (const char* k : CARD_WORDS) if (getenv(k)) return;
 if (getenv("LIBGL_ALWAYS_SOFTWARE") || getenv("__EGL_VENDOR_LIBRARY_FILENAMES")) return;
 const auto v = cardsIn(sys);
 const int i = cardBest(v);
 if (v.size() > 1) for (auto& c : v) logf("graphics card %s, driver %s%s%s", c.pci.c_str(), c.driver.c_str(), c.boot ? ", the desktop's" : "", i >= 0 && &c == &v[(size_t)i] ? ", asked for" : "");
 if (i < 0) return;
 if (v[(size_t)i].driver == "nvidia") { setenv("__NV_PRIME_RENDER_OFFLOAD", "1", 1); setenv("__GLX_VENDOR_LIBRARY_NAME", "nvidia", 1); }
 else {
  std::string p = "pci-" + v[(size_t)i].pci;
  for (char& c : p) if (c == ':' || c == '.') c = '_';
  setenv("DRI_PRIME", p.c_str(), 1);
 }
 setenv("DRAWSLOP_GPU", "asked", 1);
}
/// The card that was asked for can not do it. True: the next try is with the desktop's own.
static bool cardBack() {
 const char* w = getenv("DRAWSLOP_GPU");
 if (!w || strcmp(w, "asked")) return false;
 for (const char* k : CARD_WORDS) unsetenv(k);
 setenv("DRAWSLOP_GPU", "desktop", 1);
 return true;
}
