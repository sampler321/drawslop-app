// The Linux side of the app: Wayland or X11 window with EGL/GLES 3.2, events, fonts, images, and files.
#pragma once
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <unistd.h>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include "card.h"
#include "power.h"
#include "wl_shim.h"
#include "fonts.h"
#include "crash.h"
#include "images.h"
#include "files.h"

#ifndef EGL_PLATFORM_WAYLAND_KHR
#define EGL_PLATFORM_WAYLAND_KHR 0x31D8
#endif
#ifndef EGL_PLATFORM_X11_KHR
#define EGL_PLATFORM_X11_KHR 0x31D5
#endif
#ifndef EGL_PLATFORM_SURFACELESS_MESA
#define EGL_PLATFORM_SURFACELESS_MESA 0x31DD
#endif
#ifndef EGL_OPENGL_ES3_BIT
#define EGL_OPENGL_ES3_BIT 0x00000040
#endif
#ifndef EGL_CONTEXT_MAJOR_VERSION
#define EGL_CONTEXT_MAJOR_VERSION 0x3098
#endif
#ifndef EGL_CONTEXT_MINOR_VERSION
#define EGL_CONTEXT_MINOR_VERSION 0x30FB
#endif

static EGLSurface eP = EGL_NO_SURFACE;
static bool headless = false;
static bool fixed = false;
static std::vector<DsEv> downs;

static void post(const DsEv& e) { Q.push_back(e); }

static int64_t told(const DsEv* o, int64_t k) {
 for (int64_t i = 0; i < k; i++) {
  const DsEv& e = o[i];
  penSeen(e);
  if (e.kind != 1 && e.kind != 2 && e.kind != 3 && e.kind != 11) continue;
  auto d = std::find_if(downs.begin(), downs.end(), [&](const DsEv& x) {
   return x.id == e.id && x.dev == e.dev;
  });
  if (e.kind == 1 && d == downs.end()) downs.push_back(e);
  else if (e.kind == 2 && d != downs.end()) *d = e;
  else if ((e.kind == 3 || e.kind == 11) && d != downs.end()) downs.erase(d);
 }
 return k;
}

static void lostAgain(); // see update.h
static void lost(const char* why) {
 if (glGone) return;
 glGone = true;
 const bool ends = closing; // closed by hand already: then it stays closed
 closing = true;
 logf("graphics lost (%s), %s", why, ends ? "closing already" : "starting again");
 if (!ends && (!script || getenv("DS_LOST"))) lostAgain();
 for (DsEv e : downs) { e.kind = 11; e.flags |= 256; e.t = nowms(); post(e); }
 push(9, 0, 0, 0, 0, 0, 0);
 if (script) { fclose(script); script = 0; }
}

static void lostCheck(bool ok) {
 if (ok) return;
 EGLint e = eglGetError();
 if (e == EGL_CONTEXT_LOST) lost("context lost");
 else if (e == EGL_BAD_CONTEXT || e == EGL_BAD_DISPLAY || e == EGL_NOT_INITIALIZED) lost("driver failed");
 else { static int n; if (++n < 20) logf("egl error: 0x%x", e); }
}

static void lost() { lost("device lost"); }

static EGLDisplay getPlatformDisplay(EGLenum platform, void* native) {
#ifdef EGL_VERSION_1_5
 EGLDisplay d = eglGetPlatformDisplay(platform, native, nullptr);
 if (d != EGL_NO_DISPLAY) return d;
#endif
 auto fn = (PFNEGLGETPLATFORMDISPLAYEXTPROC)eglGetProcAddress("eglGetPlatformDisplayEXT");
 if (fn) {
  EGLDisplay d = fn(platform, native, nullptr);
  if (d != EGL_NO_DISPLAY) return d;
 }
 return EGL_NO_DISPLAY;
}

static void syncResize() {
 if (headless || fixed) return;
 uint32_t nw = 0, nh = 0; float ns = 0;
 if (dslx_wl_take_resized(&nw, &nh, &ns)) {
  if (ns > 0 && ns != dpi) rescale(ns);
  nw = std::max<uint32_t>(nw, 64);
  nh = std::max<uint32_t>(nh, 64);
  if (nw != cw || nh != ch) {
   cw = nw; ch = nh; sized = true;
   dslx_wl_resize_egl(cw, ch);
  }
 }
}

/// Why the app can not start, in a small window: started from a menu nobody sees what it writes, and it seemed that nothing happened at all.
static void tellWhy(const char* text) {
 if (script && !getenv("DS_TELL")) return;
 std::string no;
 const std::string t = text;
 const std::vector<std::vector<std::string>> ways = {
  {"zenity", "--error", "--no-markup", "--title=Drawslop", "--width=420", "--text=" + t}, {"kdialog", "--title", "Drawslop", "--error", t}, {"notify-send", "Drawslop", t}, {"xmessage", "-center", t} };
 for (const auto& w : ways) if (linuxRunCapture(w, no) == 0) return;
}
static bool deskSeen; // there is a desktop, so it was the graphics

static bool openWindow() {
 {
  uint8_t dir[1024];
  const int64_t dn = ds_datadir(dir, sizeof dir);
  if (dn > 0) home.assign((const char*)dir, (size_t)dn);
 }
 if (getenv("DS_SCRIPT") && !getenv("DS_DATA")) { logf("a test (DS_SCRIPT) needs a folder of its own: DS_DATA"); _exit(2); } // it would draw in the drawings of the user
 if (const char* f = getenv("DS_SCRIPT")) {
  script = fopen(f, "r");
  if (!script) script = fopen((home + "/" + f).c_str(), "r");
  if (!script) logf("DS_SCRIPT could not be opened: %s", f);
 }
 if (const char* l = getenv("DS_LOST")) if (const int n = atoi(l); n > 1) usleep((useconds_t)(n - 1) * 2000000); // started again by one that lost its graphics
 if (!script && !firstOne()) _exit(0);
 if (!script || getenv("DS_CRASH")) boxStart(home); // a test leaves no notes, unless it is about them
 if (const char* z = getenv("DS_SIZE")) {
  if (sscanf(z, "%ux%ux%f", &cw, &ch, &dpi) == 3) fixed = true;
 }

 if (!script) cardAsk();
 const bool x = getenv("DS_X11") && *getenv("DS_X11") == '1', seen = !script || getenv("WAYLAND_DISPLAY") != nullptr || x;
 if (seen && dslx_wl_open(cw, ch)) {
  deskSeen = true;
  if (!fixed) {
   uint32_t pw = 0, ph = 0; float sc = 0;
   dslx_wl_dims(&pw, &ph, &sc);
   if (pw >= 64 && ph >= 64) { cw = pw; ch = ph; }
   if (sc > 0) dpi = sc;
  }
  void* const d = dslx_x_on() ? dslx_x_display() : (void*)dslx_wl_display();
  eD = getPlatformDisplay(dslx_x_on() ? EGL_PLATFORM_X11_KHR : EGL_PLATFORM_WAYLAND_KHR, d);
  if (eD == EGL_NO_DISPLAY) eD = eglGetDisplay((EGLNativeDisplayType)d);
 } else {
  if (!script) { logf("could not open a window: neither Wayland nor X11 answers"); return false; }
  headless = true;
  eD = getPlatformDisplay(EGL_PLATFORM_SURFACELESS_MESA, EGL_DEFAULT_DISPLAY);
  if (eD == EGL_NO_DISPLAY) eD = eglGetDisplay(EGL_DEFAULT_DISPLAY);
 }

 if (eD == EGL_NO_DISPLAY || !eglInitialize(eD, nullptr, nullptr)) {
  logf("eglInitialize failed: 0x%x", eglGetError());
  return false;
 }
 if (!eglBindAPI(EGL_OPENGL_ES_API)) {
  logf("eglBindAPI(GLES) failed: 0x%x", eglGetError());
  return false;
 }

 EGLint n = 0;
 if (!headless && dslx_x_on()) {
  // On X11 the window is there already, and only what looks like it fits: most with see-through dots don't.
  const EGLint a[] = { EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT, EGL_SURFACE_TYPE, EGL_WINDOW_BIT, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_NONE };
  std::vector<EGLConfig> v(512);
  if (!eglChooseConfig(eD, a, v.data(), (EGLint)v.size(), &n)) n = 0;
  bool got = false;
  for (EGLint i = 0; i < n && !got; i++) {
   EGLint id = 0, many = 0;
   eglGetConfigAttrib(eD, v[(size_t)i], EGL_NATIVE_VISUAL_ID, &id);
   eglGetConfigAttrib(eD, v[(size_t)i], EGL_SAMPLES, &many);
   if ((unsigned long)id == dslx_x_visual() && !many) { eF = v[(size_t)i]; got = true; }
  }
  if (!got) { logf("no EGL config for this X11 screen (%d looked at)", n); return false; }
 } else if (!headless) {
  const EGLint a[] = {
   EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
   EGL_SURFACE_TYPE, EGL_WINDOW_BIT | EGL_PBUFFER_BIT,
   EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8,
   EGL_NONE
  };
  if (!eglChooseConfig(eD, a, &eF, 1, &n) || !n) {
   const EGLint a2[] = {
    EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
    EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
    EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8,
    EGL_NONE
   };
   if (!eglChooseConfig(eD, a2, &eF, 1, &n) || !n) {
    logf("eglChooseConfig failed: 0x%x", eglGetError());
    return false;
   }
  }
 } else {
  const EGLint a[] = {
   EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
   EGL_SURFACE_TYPE, EGL_PBUFFER_BIT,
   EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8,
   EGL_NONE
  };
  if (!eglChooseConfig(eD, a, &eF, 1, &n) || !n) {
   const EGLint a2[] = {
    EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
    EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8,
    EGL_NONE
   };
   if (!eglChooseConfig(eD, a2, &eF, 1, &n) || !n) {
    logf("eglChooseConfig (headless) failed: 0x%x", eglGetError());
    return false;
   }
  }
 }

 const EGLint k[] = { EGL_CONTEXT_MAJOR_VERSION, 3, EGL_CONTEXT_MINOR_VERSION, 2, checking() ? 0x31B0 : EGL_NONE, EGL_TRUE, EGL_NONE }; // 0x31B0: the driver says all it has to say, see checks.h
 eC = eglCreateContext(eD, eF, EGL_NO_CONTEXT, k);
 if (eC == EGL_NO_CONTEXT) {
  logf("OpenGL ES 3.2 context creation failed: 0x%x", eglGetError());
  return false;
 }

 const EGLint pb[] = { EGL_WIDTH, 16, EGL_HEIGHT, 16, EGL_NONE };
 eP = eglCreatePbufferSurface(eD, eF, pb);
 if (!headless) {
  eS = eglCreateWindowSurface(eD, eF, dslx_x_on() ? (EGLNativeWindowType)dslx_x_window() : (EGLNativeWindowType)dslx_wl_egl_window(), nullptr);
  if (eS == EGL_NO_SURFACE) {
   logf("eglCreateWindowSurface failed: 0x%x", eglGetError());
   return false;
  }
  if (!eglMakeCurrent(eD, eS, eS, eC)) {
   logf("eglMakeCurrent (window) failed: 0x%x", eglGetError());
   return false;
  }
  eglSwapInterval(eD, dslx_x_on() ? 1 : 0); // X11 has nothing else to keep time with, and does not wait for a window that can't be seen. Wayland: inStep() keeps time with the screen: waiting in here would never end while the window can't be seen, and nothing would be saved
 } else {
  EGLSurface surf = (eP != EGL_NO_SURFACE) ? eP : EGL_NO_SURFACE;
  if (!eglMakeCurrent(eD, surf, surf, eC)) {
   logf("eglMakeCurrent (headless) failed: 0x%x", eglGetError());
   return false;
  }
 }

 checks.begin();
 dualSrc = has("GL_EXT_blend_func_extended");
 fetchKind = has("GL_EXT_shader_framebuffer_fetch") ? 1 : has("GL_ARM_shader_framebuffer_fetch") ? 2 : 0;
 if (const char* f = getenv("DS_SCRIPT")) {
  if (strstr(f, "halves")) { dualSrc = false; fetchKind = 0; }
 }
 if (fetchKind == 2) glEnable(0x8F65);
 logf("graphics %s, %s; mixing %s%s",
  glGetString(GL_RENDERER), glGetString(GL_VERSION),
  dualSrc ? "blend" : fetchKind ? "fetch" : "in two halves",
  headless ? " (headless)" : "");

 // Asked for the fast card, and got none at all: then the desktop's own is far better.
 if (const char* w = getenv("DRAWSLOP_GPU"); w && !strcmp(w, "asked")) if (const char* g = (const char*)glGetString(GL_RENDERER); g && (strstr(g, "llvmpipe") || strstr(g, "softpipe"))) { logf("that is no graphics card"); return false; }

 D = new ID3D11Device;
 C = new ID3D11DeviceContext;
 if (!headless) {
  S = new IDXGISwapChain2;
  S->D = D;
  S->ResizeBuffers(0, cw, ch, 0, 0);
 }
 static bool exitHook = false;
 if (!exitHook) { exitHook = true; atexit([] { fileStop(); }); }
 tw = th = 0;
 return true;
}

static void noGraphics() {
 logf("no graphics");
 boxOff();
 const char* l = getenv("DS_LOST");
 const bool again = l && atoi(l) > 0;
 if (again) lostAgain(); // gone just now: a driver that starts anew can take a moment
 if (!headless) dslx_wl_close();
 if (!again && deskSeen && (!script || getenv("DS_TELL"))) {
  // A card that is too old, or a driver that is broken: the processor can do it as well, slower. Once.
  const bool other = cardBack();
  if (other || !getenv("DS_SOFT")) {
   if (!other) { setenv("DS_SOFT", "1", 1); setenv("LIBGL_ALWAYS_SOFTWARE", "1", 1); }
   unsetenv("MESA_GLES_VERSION_OVERRIDE");
   std::string raw;
   if (FILE* f = fopen("/proc/self/cmdline", "rb")) { char b[4096]; for (size_t r; (r = fread(b, 1, sizeof b, f)) > 0;) raw.append(b, r); fclose(f); }
   std::vector<char*> v;
   for (size_t i = 0; i < raw.size(); i += strlen(&raw[i]) + 1) v.push_back(&raw[i]);
   v.push_back(nullptr);
   logf(other ? "the fast graphics card can not do it: once more, on the desktop's own" : "the graphics card can not do it: once more, with the processor");
   execv("/proc/self/exe", v.data());
  }
  tellWhy("Drawslop can not start: it needs a graphics driver with OpenGL ES 3.2, and there is none here.\n\nUpdate your system or its graphics driver (Mesa), and try again.");
 }
 _exit(1);
}

static double inFrame();
/// How long the screen the window is on shows one picture, in ms.
static double screenMs() {
 const int m = headless ? 0 : dslx_wl_mhz();
 static int said = -1;
 if (m != said) { said = m; logf("screen %.1f Hz%s", m / 1e3, m ? "" : " (not known, taken for 60)"); }
 return m >= 24000 ? 1e6 / m : 1000. / 60;
}

/// In step with the screen, as android/beat.h: after a picture was handed over the app waits for the next one to be due before it asks where the pen is.
/// A window that can't be seen is never due: then it goes on after 60 ms.
static void inStep() {
 const double t = tick();
 static GLsync was;
 if (!glGone) {
  GLsync now = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
  if (was) { glClientWaitSync(was, GL_SYNC_FLUSH_COMMANDS_BIT, 60000000); glDeleteSync(was); }
  was = now;
 }
 screenMs(); // says so in the log when it is another one
 dslx_wl_frame_wait(60);
 dslx_wl_frame_ask();
 screenWait += tick() - t;
}

// ---- Test script runner ("kind dev id flags x y p [key [tx ty]]", "wait MS", "snap FILE", "stat NAME", "size W H SCALE", "lost",
// "stall MS": the computer is busy that long, and what was done meanwhile comes in one go)
static double left_;
/* DS_REAL=1: time goes on within a frame too, so work that is spread over frames is spread here as well; as on Windows. */
static double inFrame() {
  static const bool on = getenv("DS_REAL") != 0;
  return on && left_ > 0 ? std::max(0., tick() - left_) : 0;
}
static std::vector<double> cpuT, wayT, gapT;

#include "../android/tiles.h"
static void stat(const char* n) {
 tally->tell(n);
 checks.tell(n);
 pass.on = getenv("DS_PASS") != nullptr; // from the first count on: what each kind of picture takes
 pass.tell(n);
 static const char* N[] = { "app", "until shown", "interval" };
 int i = 0;
 for (auto* v : { &cpuT, &wayT, &gapT }) {
  std::sort(v->begin(), v->end());
  double q = 0; for (double x : *v) q += x;
  size_t k = v->size();
  logf("BENCH %s %s: %zu frames, mean %.2f, 95%% %.2f, worst %.2f ms",
   n, N[i++], k, k ? q / (double)k : 0, k ? (*v)[k * 95 / 100] : 0, k ? v->back() : 0);
  v->clear();
 }
}

static bool scripted(DsEv* o, size_t room, int64_t& got) {
 static double hold, last;
 got = 0;
 QueryPerformanceCounter(&woke);
 if (shown) {
  shown = false;
  double a = tick();
  cpuT.push_back(a - left_ - cpums);
  static int nth;
  if (++nth % 16 == 0) { glFinish(); wayT.push_back(tick() - left_); }
  if (last && a - last < 200) gapT.push_back(a - last);
  last = a;
 }
 if (linuxOutNow.active && !linuxOutNow.how) { usleep(1000); left_ = tick(); return true; } // the clock of a test counts pictures, and a file takes as long as it takes
 if (hold > clock_) usleep(1000); // what works on other threads gets its time as well
 clock_ += 8;
 {
  static bool go = getenv("DS_EARLY") != nullptr, came = false;
  static const double from = tick();
  if (!go) {
   came |= ll.empty();
   bool late = tick() - from > 90000;
   if ((!came || ll.empty() || pending) && !late) { left_ = tick(); return true; }
   go = true;
   logf(late ? "SCRIPT begins although the drawing is NOT OPEN" : "SCRIPT begins, open and painted after %.1f s", (tick() - from) / 1000);
  }
 }
 if (hold > clock_) { left_ = tick(); return true; }
 char b[512], f[400];
 static double jam; // until when it is busy
 for (long at; at = ftell(script), fgets(b, sizeof b, script);) {
  DsEv e = {}; float t; UINT w, h;
  if (sscanf(b, "stall %f", &t) == 1) { jam = clock_ + t; continue; }
  if (clock_ < jam && sscanf(b, "wait %f", &t) == 1) { clock_ += t; if (clock_ < jam || !got) continue; left_ = tick(); return true; }
  if (got && !strchr("0123456789", b[0])) { fseek(script, at, SEEK_SET); left_ = tick(); return true; }
  if (sscanf(b, "wait %f", &t) == 1) { hold = clock_ + t; left_ = tick(); return true; }
  if (!strncmp(b, "tiles", 5)) { tiles(); continue; }
  if (sscanf(b, "way %d", &oldWay) == 1) continue;
  if (sscanf(b, "stat %399s", f) == 1) { stat(f); continue; }
  if (sscanf(b, "snap %399[^\r\n]", f) == 1) {
   ID3D11Texture2D* src = S ? S->t : shotT;
   if (!src || !savePng(std::string(f), src, cw, ch, 0, 0)) logf("snap failed: %s", f);
   continue;
  }
  if (sscanf(b, "size %u %u %f", &w, &h, &t) == 3) {
   rescale(t); cw = w; ch = h; sized = true;
   if (!headless) dslx_wl_resize_egl(cw, ch);
   e.kind = 8; e.x = (float)w; e.y = (float)h; e.t = (uint32_t)clock_;
   o[0] = e; got = 1; left_ = tick(); return true;
  }
  if (!strncmp(b, "lost", 4)) {
   lost();
   got = (int64_t)std::min<size_t>(Q.size(), room);
   if (got) { memcpy(o, Q.data(), (size_t)got * sizeof(DsEv)); Q.erase(Q.begin(), Q.begin() + got); }
   left_ = tick(); return true;
  }
  if (sscanf(b, "%u %u %u %u %f %f %f %u %f %f %f",
   &e.kind, &e.dev, &e.id, &e.flags, &e.x, &e.y, &e.p, &e.key, &e.tx, &e.ty, &e.tw) >= 7) {
   e.t = (uint32_t)clock_ - 6 + 2 * (uint32_t)std::min<int64_t>(got, 3); // four in one go came one after the other: with one time all but the first were passed over, and the line had kinks
   o[got++] = e;
   if (clock_ < jam && (size_t)got < room) { if (e.kind == 2) clock_ += 4; continue; }
   if (e.kind == 2 && got < 4 && (size_t)got < room) continue;
   left_ = tick(); return true;
  }
 }
 if (got) { left_ = tick(); return true; }
 fclose(script); script = 0;
 checks.end();
 logf("SCRIPT done");
 got = -1;
 return true;
}

/// Looked up four times a minute. DS_POWER: another folder than /sys, for tests.
static bool powerLow() {
 static double at = -1e9;
 static bool low = false;
 if (tick() - at > 15000) {
  at = tick();
  const char* d = getenv("DS_POWER");
  const bool was = low;
  low = powerShort(d ? d : "/sys");
  if (low != was) logf(low ? "power is short: nothing is painted ahead" : "power enough to paint ahead");
 }
 return low;
}

/// Pre-link brush shader pairs while idle so the first stroke does not hitch.
static void warm() {
 static size_t at;
 if (glGone || pending || ll.empty() || !downs.empty()) return;
 ID3D11VertexShader* V[] = { vs, vsf, vsd, vsd, vscv, vscv, vscv, vscv, vsm, vsm, vsq, vsq, vsq };
 ID3D11PixelShader*  P[] = { ps, psn, psd[0], psd[1], pscv[0], pscv[1], pscb[0], pscb[1], psm[0], psm[1], psld, pswp, psbn };
 while (at < sizeof V / sizeof *V) {
  if (!Q.empty() || (!headless && dslx_wl_peek() != 0)) return;
  C->pair(V[at], P[at]);
  at++;
 }
 fetchReady();
}

static void drainWayland() {
 if (headless) return;
 DsEv ev;
 while (dslx_wl_pop_event(&ev)) {
  if (ev.kind == 1 || ev.kind == 2 || ev.kind == 3 || ev.kind == 4 || ev.kind == 5 || ev.kind == 13 || ev.kind == 15) {
   touched = nowms();
  }
  if (ev.kind == 8 && !fixed) {
   uint32_t nw = std::max<uint32_t>((uint32_t)ev.x, 64);
   uint32_t nh = std::max<uint32_t>((uint32_t)ev.y, 64);
   if (nw != cw || nh != ch) {
    cw = nw; ch = nh; sized = true;
    dslx_wl_resize_egl(cw, ch);
   }
  }
  if (ev.kind == 9) closing = true;
  Q.push_back(ev);
 }
}

/// Told to end from outside, as when somebody logs off: once, it is like closing the window.
static bool toldToEnd() {
 static bool said;
 if (!boxTold || said) return false;
 said = true;
 logf("told to end: saving and closing");
 if (closing) return false;
 closing = true;
 push(9, 0, 0, 0, 0, 0, 0);
 return true;
}

#include "../android/tight.h"
/// DS_TIGHT=1 with DS_LEFT, for tests: lets go of what only helps the way a tablet does when memory runs out. A PC has no need of that.
API int64_t ds_pump(DsEv* o, size_t n, uint32_t wait) {
 static const bool tight_ = getenv("DS_TIGHT") != nullptr;
 if (tight_ && script) roomLook();
 if (script && toldToEnd()) { o[0] = Q.back(); Q.clear(); return 1; }
 toldToEnd();
 if (script) {
  warm();
  int64_t g = 0;
  if (scripted(o, n, g)) return g > 0 ? told(o, g) : g;
 }
 if (headless) return -1;
 if (shown) { shown = false; inStep(); }
 if (wait) warm();
 syncResize();
 int32_t pk = dslx_wl_peek();
 if (pk < 0) return -1;
 if (Q.empty() && pk == 0) {
  if (dslx_wl_pump(wait) < 0) return -1;
 } else {
  if (dslx_wl_pump(0) < 0) return -1;
 }
 syncResize();
 drainWayland();
 if (dslx_wl_is_closing() && !closing) { closing = true; push(9, 0, 0, 0, 0, 0, 0); }
 if (!dslx_wl_is_open() && Q.empty()) return -1;
 QueryPerformanceCounter(&woke);
 size_t k = std::min(n, Q.size());
 if (k) {
  memcpy(o, Q.data(), k * sizeof(DsEv));
  Q.erase(Q.begin(), Q.begin() + (ptrdiff_t)k);
 }
 return told(o, (int64_t)k);
}

API int64_t ds_peek(DsEv* o, size_t n) {
 if (script || headless) return 0;
 toldToEnd();
 dslx_wl_pump(0);
 syncResize();
 drainWayland();
 if (closing && n && Q.empty()) { push(5, 0, 0, 0, 0, 0, 0); Q.back().key = 27; }
 size_t k = std::min(n, Q.size());
 if (k) {
  memcpy(o, Q.data(), k * sizeof(DsEv));
  Q.erase(Q.begin(), Q.begin() + (ptrdiff_t)k);
 }
 return told(o, (int64_t)k);
}

API float ds_painted(void) { return partPainted; }
API void ds_cursor(uint32_t k) { if (!headless) dslx_wl_set_cursor(k); }
API int32_t ds_fullscreen(void) { return headless ? 0 : dslx_wl_toggle_fullscreen(); }
API void ds_menu(uint32_t, uint32_t, uint32_t) {}
API int64_t ds_key_name(uint32_t k, uint8_t* o, size_t n) {
 const uint32_t c = headless ? 0 : dslx_wl_key_sign(k);
 std::string s;
 if (c > 32 && c < 128) s += (char)c;
 else if (c >= 160 && c < 0x800) { s += (char)(0xC0 | c >> 6); s += (char)(0x80 | (c & 63)); }
 return (int64_t)s.copy((char*)o, n);
}
API void ds_title(const uint8_t* p, size_t n) { if (!headless) dslx_wl_set_title(p, n); }
API void ds_typing(uint32_t on) { if (!headless) dslx_wl_typing(on); }

API int64_t ds_shader(const uint8_t* s, size_t n, uint8_t* e, size_t m) {
 auto bare = [](const std::string& a) {
  std::string r;
  for (char c : a) if ((unsigned char)c > 32) r += c;
  return r;
 };
 std::string a = bare(wide(s, n));
 if (a.find(bare("float n=fbm(p*.02*s.scale+s.seed);")) != std::string::npos || a.empty()) return 0;
 return out("Custom brush shaders are not supported on Linux yet", e, m);
}
#include "update.h"
