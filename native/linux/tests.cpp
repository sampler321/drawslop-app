// Tests of the parts of the Linux side that need no window: pictures, names of files, one running copy per folder.
// g++ -std=c++17 -fsanitize=address,undefined -Inative native/linux/tests.cpp $(pkg-config --cflags --libs libpng libjpeg) -o target/linux/tests && target/linux/tests
#include "../ios/msl.h"
#include <cstdarg>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <cassert>
#include <cmath>
#include <map>
#include <string>
#include <time.h>
#include <vector>
typedef unsigned UINT; typedef uint16_t UINT16;
#define API extern "C"
#define NO_GRAPHICS
extern "C" {
#include "host.h"
}
static void logf(const char *f, ...) { va_list a; va_start(a, f); vfprintf(stderr, f, a); va_end(a); fputc('\n', stderr); }
static double tick() { timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }
static std::string wide(const uint8_t *p, size_t n) { return std::string((const char *)p, n); }
static int64_t out(const std::string &s, uint8_t *o, size_t n) { if (s.size() > n) return 0; memcpy(o, s.data(), s.size()); return (int64_t)s.size(); }
static FILE *script; static void *D, *C;
static void dslx_wl_idle() {}
static void dslx_clip_mine() {}
static int32_t dslx_clip_take(const char *, char *, size_t) { return 0; }
static int32_t dslx_clip_give(const char *) { return 0; }
#include "linux/images.h"
#include "linux/files.h"
#include "linux/card.h"
#include "win/aim.h"
#include "linux/power.h"
static int bad;
#define IS(x) do { if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); bad++; } } while (0)

static void put(const std::string &p, const std::string &b) { FILE *f = fopen(p.c_str(), "wb"); fwrite(b.data(), 1, b.size(), f); fclose(f); }
static std::string low(uint32_t v, int n) { std::string s; for (int i = 0; i < n; i++) s += i < 4 ? (char)(v >> 8 * i & 255) : 0; return s; }
static std::string bmp(int w, int h, int bits, const std::string &extra, const std::string &px, uint32_t how = 0, uint32_t colours = 0) {
  return "BM" + low(0, 8) + low(54 + (uint32_t)extra.size(), 4) + low(40, 4) + low((uint32_t)w, 4) + low((uint32_t)h, 4) + low(1, 2) + low((uint32_t)bits, 2) + low(how, 4) + low(0, 12) + low(colours, 4) + low(0, 4) + extra + px;
}
static std::vector<uint8_t> read(const std::string &b, int &w, int &h) { put("t.pic", b); return linuxDecode("t.pic", 4096, 0, w, h); }
static bool dot(const std::vector<uint8_t> &v, int at, int r, int g, int b, int a) { const uint8_t *p = &v[(size_t)at * 4]; return p[0] == r && p[1] == g && p[2] == b && p[3] == a; }

/// A colour profile of three curves and a matrix, as phones write it: Display P3 with the curve of sRGB.
static std::string profile() {
  const auto big = [](uint32_t v) { return std::string{(char)(v >> 24), (char)(v >> 16), (char)(v >> 8), (char)v}; };
  const auto part = [&](double v) { return big((uint32_t)(int32_t)lround(v * 65536)); };
  const std::string zero(4, 0), curve = std::string("para") + zero + std::string("\0\3\0\0", 4) + part(2.4) + part(1 / 1.055) + part(.055 / 1.055) + part(1 / 12.92) + part(.04045);
  const std::string all[4] = {"XYZ " + zero + part(.51512) + part(.2412) + part(-.00105), "XYZ " + zero + part(.29198) + part(.69225) + part(.04189), "XYZ " + zero + part(.1571) + part(.06657) + part(.78407), curve};
  std::string tags, body;
  const char *const NAMES[6] = {"rXYZ", "gXYZ", "bXYZ", "rTRC", "gTRC", "bTRC"};
  const uint32_t at = 132 + 6 * 12;
  for (int i = 0; i < 6; i++) tags += NAMES[i] + big(at + (uint32_t)(i < 3 ? i * 20 : 60)) + big((uint32_t)all[i < 3 ? i : 3].size());
  for (auto &q : all) body += q;
  return std::string(16, 0) + "RGB XYZ " + std::string(104, 0) + big(6) + tags + body;
}

static void colours() {
  int w, h;
  const std::string p3 = profile();
  Colours o;
  IS(readProfile(o, (const uint8_t *)p3.data(), p3.size()) && o.on);
  std::vector<uint8_t> v = {200, 100, 50, 255, 128, 128, 128, 255, 255, 255, 255, 255, 0, 0, 0, 255, 100, 50, 25, 128, 0, 0, 0, 0}; // straight and see-through
  toSrgb(o, v.data(), v.size());
  IS(abs(v[0] - 215) < 2 && abs(v[1] - 93) < 2 && abs(v[2] - 31) < 2 && v[3] == 255); // stronger than its numbers say
  IS(dot(v, 1, 128, 128, 128, 255) && dot(v, 2, 255, 255, 255, 255) && dot(v, 3, 0, 0, 0, 255) && dot(v, 5, 0, 0, 0, 0));
  IS(abs(v[16] - 107) < 2 && v[19] == 128);
  // In a JPEG, in two pieces that stand the wrong way round.
  std::vector<uint8_t> px(32 * 32 * 4, 255);
  for (size_t i = 0; i < px.size(); i += 4) { px[i] = 200; px[i + 1] = 100; px[i + 2] = 50; }
  IS(linuxWriteImage("t.jpg", px.data(), 32, 32, 128, 300, .95f));
  std::string j;
  { FILE *f = fopen("t.jpg", "rb"); char b[4096]; size_t n; while ((n = fread(b, 1, sizeof b, f))) j.append(b, n); fclose(f); }
  const auto piece = [&](int i, const std::string &b) { const size_t n = b.size() + 16; return std::string("\xff\xe2") + (char)(n >> 8) + (char)n + std::string("ICC_PROFILE\0", 12) + (char)i + (char)2 + b; };
  v = read(j.substr(0, 2) + piece(2, p3.substr(100)) + piece(1, p3.substr(0, 100)) + j.substr(2), w, h);
  IS(w == 32 && abs(v[0] - 215) < 4 && abs(v[1] - 93) < 4 && abs(v[2] - 31) < 5);
  v = read(j.substr(0, 2) + piece(1, p3.substr(0, 100)) + j.substr(2), w, h); // half of it is none
  IS(w == 32 && abs(v[0] - 200) < 4 && abs(v[2] - 50) < 5);
  // Damaged ones: any answer is fine, as long as it stays inside its memory.
  uint32_t r = 7;
  for (int i = 0; i < 60000; i++) {
    std::string c = p3;
    for (int k = 0; k < 3; k++) { r = r * 1664525 + 1013904223; c[128 + (r >> 8) % (c.size() - 128)] = (char)(r >> 24); }
    if (i % 5 == 0) c.resize((r >> 4) % c.size());
    c.shrink_to_fit();
    readProfile(o, (const uint8_t *)c.data(), c.size());
  }
}

static void pictures() {
  int w, h;
  // Two by two, 24 bits, from the bottom up: below red green, above blue white. This is what bmp_of() in src/contents.blood writes.
  auto v = read(bmp(2, 2, 24, "", std::string("\0\0\xff\0\xff\0\0\0" "\xff\0\0\xff\xff\xff\0\0", 16)), w, h);
  IS(w == 2 && h == 2 && dot(v, 0, 0, 0, 255, 255) && dot(v, 1, 255, 255, 255, 255) && dot(v, 2, 255, 0, 0, 255) && dot(v, 3, 0, 255, 0, 255));
  v = read(bmp(2, -2, 24, "", std::string("\0\0\xff\0\xff\0\0\0" "\xff\0\0\xff\xff\xff\0\0", 16)), w, h); // from the top down
  IS(w == 2 && h == 2 && dot(v, 0, 255, 0, 0, 255) && dot(v, 2, 0, 0, 255, 255));
  v = read(bmp(3, 1, 1, std::string("\x01\x02\x03\0\xff\xff\xff\0", 8), std::string("\xa0\0\0\0", 4)), w, h); // black and white: 1 0 1
  IS(w == 3 && dot(v, 0, 255, 255, 255, 255) && dot(v, 1, 3, 2, 1, 255) && dot(v, 2, 255, 255, 255, 255));
  v = read(bmp(1, 1, 32, "", std::string("\x0a\x14\x1e\0", 4)), w, h); // the fourth byte says nothing here
  IS(w == 1 && dot(v, 0, 30, 20, 10, 255));
  v = read(bmp(1, 1, 32, low(0xff, 4) + low(0xff00, 4) + low(0xff0000, 4), std::string("\x0a\x14\x1e\0", 4), 3), w, h); // red first
  IS(w == 1 && dot(v, 0, 10, 20, 30, 255));
  // A GIF with its lines in four rounds: colour (x + y) % 4 of red, green, blue and none.
  const std::string gif("\x47\x49\x46\x38\x39\x61\x05\x00\x06\x00\x81\x00\x00\xff\x00\x00\x00\xff\x00\x00\x00\xff\x09\x09\x09\x21\xf9\x04\x01\x00\x00\x03\x00\x2c\x00\x00\x00\x00\x05\x00\x06\x00\x00\x08\x12\x00\x01\x04\x10\x30\x40\x20\x41\x83\x05\x07\x26\x3c\xa8\x10\xa1\xc0\x80\x00\x3b", 65);
  v = read(gif, w, h);
  IS(w == 5 && h == 6);
  if (w == 5 && h == 6)
    for (int y = 0; y < 6; y++)
      for (int x = 0; x < 5; x++) {
        const int c = (x + y) % 4;
        IS(c == 3 ? v[(y * 5 + x) * 4 + 3] == 0 : dot(v, y * 5 + x, c == 0 ? 255 : 0, c == 1 ? 255 : 0, c == 2 ? 255 : 0, 255));
      }
  // The same GIF with three wrong bytes, or cut short: any answer is fine, as long as it stays inside its memory.
  {
    uint32_t r = 7;
    std::vector<uint8_t> o;
    for (int i = 0; i < 60000; i++) {
      std::string c = gif;
      for (int k = 0; k < 3; k++) { r = r * 1664525 + 1013904223; c[(r >> 8) % c.size()] = (char)(r >> 24); }
      c[7] = c[9] = 0;  // not a huge page, that only takes time
      if (i % 5 == 0) c.resize((r >> 4) % c.size());
      linuxDecodeGif((const uint8_t *)c.data(), c.size(), o, w, h);
    }
  }
  // Broken or lying ones are refused.
  IS(read(bmp(2, 2, 24, "", "short"), w, h).empty());
  IS(read(bmp(16000, 16000, 24, "", ""), w, h).empty());
  IS(read(bmp(0, 1, 24, "", "1234"), w, h).empty());
  IS(read(bmp(1, (int)0x80000000, 24, "", "1234"), w, h).empty());
  IS(read(bmp(8, 1, 8, "", "12345678", 0, 256), w, h).empty());
  IS(read(bmp(1, 1, 24, "", "1234").substr(0, 53), w, h).empty());
  { std::string b = bmp(1, 1, 24, "", "1234"); b[10] = b[11] = b[12] = b[13] = '\xff'; IS(read(b, w, h).empty()); }
  { std::string b = bmp(1, 1, 24, "", "1234"); b[14] = b[15] = b[16] = b[17] = '\xff'; IS(read(b, w, h).empty()); }

  // PNG and JPG there and back.
  std::vector<uint8_t> px((size_t)40 * 20 * 4, 255);
  for (int y = 0; y < 20; y++) for (int x = 0; x < 20; x++) px[(size_t)(y * 40 + x) * 4 + 1] = px[(size_t)(y * 40 + x) * 4 + 2] = 0; // the left half red
  IS(linuxWriteImage("t.png", px.data(), 40, 20, 160, 300, 0)); v = linuxDecode("t.png", 4096, 0, w, h); IS(w == 40 && h == 20 && v == px);
  IS(linuxWriteImage("t.jpg", px.data(), 40, 20, 160, 300, .95f)); v = linuxDecode("t.jpg", 4096, 0, w, h); IS(w == 40 && h == 20 && v.size() == px.size() && v[4 * 5] > 240 && v[4 * 5 + 1] < 20 && v[4 * 35 + 1] > 240);
  IS(!linuxWriteImage("no/such/folder/t.png", px.data(), 40, 20, 160, 300, 0));
  // A photo that says which side is up: 6 is a quarter turn. And one whose number points outside the file: that read 4 GB further on.
  // In the inks of a press: orange, dark grey and paper, as Adobe writes it (turned round) and as others do.
  for (int adobe = 0; adobe < 2; adobe++) for (int ycck = 0; ycck < 2; ycck++) {
    const uint8_t ink[3][4] = {{0, 128, 255, 0}, {0, 0, 0, 204}, {0, 0, 0, 0}}; jpeg_compress_struct c = {}; jpeg_error_mgr e; c.err = jpeg_std_error(&e); jpeg_create_compress(&c); unsigned char *to = nullptr; unsigned long size = 0; jpeg_mem_dest(&c, &to, &size);
    c.image_width = 48; c.image_height = 16; c.input_components = 4; c.in_color_space = JCS_CMYK; jpeg_set_defaults(&c); if (ycck) jpeg_set_colorspace(&c, JCS_YCCK); jpeg_set_quality(&c, 98, TRUE); c.write_Adobe_marker = adobe ? TRUE : FALSE; if (ycck && !adobe) { jpeg_destroy_compress(&c); free(to); continue; } // without the marker nobody can tell
    jpeg_start_compress(&c, TRUE); std::vector<uint8_t> row(48 * 4); for (int x = 0; x < 48; x++) for (int k = 0; k < 4; k++) row[x * 4 + k] = adobe ? 255 - ink[x / 16][k] : ink[x / 16][k]; JSAMPROW q = row.data(); while (c.next_scanline < 16) jpeg_write_scanlines(&c, &q, 1); jpeg_finish_compress(&c); jpeg_destroy_compress(&c);
    IS(linuxDecodeJpeg(to, size, v, w, h) && w == 48 && h == 16); auto by = [&](int x, int r, int g, int b) { const uint8_t *z = &v[(48 * 8 + x) * 4]; return abs(z[0] - r) < 6 && abs(z[1] - g) < 6 && abs(z[2] - b) < 6 && z[3] == 255; }; IS(by(8, 255, 127, 0)); IS(by(24, 51, 51, 51)); IS(by(40, 255, 255, 255)); free(to); }
  FILE *f = fopen("t.jpg", "rb"); std::string j(1 << 16, 0); j.resize(fread(&j[0], 1, j.size(), f)); fclose(f);
  auto turned = [&](uint32_t at) { std::string e = std::string("Exif\0\0II*\0", 10) + low(at, 4) + low(1, 2) + low(0x112, 2) + low(3, 2) + low(1, 4) + low(6, 4) + low(0, 4); return j.substr(0, 2) + "\xff\xe1" + (char)((e.size() + 2) >> 8) + (char)((e.size() + 2) & 255) + e + j.substr(2); };
  v = read(turned(8), w, h); IS(w == 20 && h == 40);
  for (uint32_t at : {0xfffffffeu, 0xffffffffu, 0xfffffff0u, 0x7fffffffu, 27u, 1000u}) { v = read(turned(at), w, h); IS(w == 40 && h == 20); }
  // A small file that says it is 65000 by 65000.
  { size_t k = j.find("\xff\xc0"); IS(k != std::string::npos); std::string b = j; b[k + 5] = b[k + 7] = '\xfd'; b[k + 6] = b[k + 8] = '\xe8'; const double t = tick(); IS(read(b, w, h).empty() && tick() - t < 500); }
  // Whatever is cut off or changed in it, it is read or refused, never more. The sanitizers watch.
  const std::string all[] = {turned(8), bmp(5, 5, 4, std::string(64, 'x'), std::string(40, 'y')), bmp(4, 4, 32, low(0xff, 4) + low(0xff00, 4) + low(0xff0000, 4), std::string(64, 'z'), 3)};
  uint32_t r = 1; for (auto &b : all) for (int i = 0; i < 1500; i++) { std::string c = b; for (int k = 0; k < 3; k++) { r = r * 1664525 + 1013904223; c[(r >> 8) % std::min<size_t>(c.size(), 200)] = (char)(r >> 24); } if (i % 5 == 0) c.resize((r >> 4) % c.size()); linuxDecodeBmp((const uint8_t *)c.data(), c.size(), v, w, h); linuxDecodeJpeg((const uint8_t *)c.data(), c.size(), v, w, h); }
}

/// Stands in for zenity: each start takes the next line of `says` (how it ends, and what it prints), and writes down what it was asked.
static void fake(const std::string &says) { put("says", says); put("heard", ""); put("bin/zenity", "#!/bin/sh\necho \"$*\" >> heard\nread -r code what < says\nsed -i 1d says\n[ -n \"$what\" ] && echo \"$what\"\nexit $code\n"); chmod("bin/zenity", 0755); }
static std::string heard() { std::string s(1 << 14, 0); FILE *f = fopen("heard", "rb"); s.resize(fread(&s[0], 1, s.size(), f)); fclose(f); return s; }
static std::string dialog(uint32_t k, const std::string &name) { uint8_t b[1024] = {}; memcpy(b, name.data(), name.size()); const int64_t n = ds_dialog(k, b, sizeof b); return wide(b, n > 0 ? (size_t)n : 0); }
static size_t count(const std::string &s, const std::string &x) { size_t n = 0; for (size_t i = 0; (i = s.find(x, i)) != std::string::npos; i++) n++; return n; }
static void names() {
  mkdir("bin", 0755); char *c = getcwd(nullptr, 0); const std::string at = c; free(c); setenv("PATH", (at + "/bin:" + getenv("PATH")).c_str(), 1);
  put("foo.slop", "a drawing");
  fake("0 " + at + "/new\n"); IS(dialog(0, "x") == at + "/new.slop" && count(heard(), "--question") == 0); // nothing there: not asked
  fake("0 " + at + "/foo.slop\n"); IS(dialog(0, "x") == at + "/foo.slop" && count(heard(), "--question") == 0); // the file window asked already
  fake("0 " + at + "/foo\n0\n"); IS(dialog(0, "x") == at + "/foo.slop" && count(heard(), "--question") == 1); // asked, and replaced
  fake("0 " + at + "/foo\n1\n0 " + at + "/bar\n"); IS(dialog(0, "x") == at + "/bar.slop" && count(heard(), "--file-selection") == 2 && count(heard(), "--filename=" + at + "/foo.slop") == 1); // no: back to the file window
  fake("0 " + at + "/foo\n1\n1\n"); IS(dialog(0, "x").empty()); // no, and then nothing at all
  fake("1\n"); IS(dialog(0, "x").empty());
  fake("0 " + at + "/foo\n"); IS(dialog(1, "") == at + "/foo"); // opening asks nothing
  fake("0 " + at + "\n"); IS(dialog(14, "") == at && count(heard(), "--directory") == 1 && count(heard(), "--file-filter") == 0); fake("1\n"); IS(dialog(14, "").empty()); // a folder
  fake("0 " + at + "/a\n"); IS(dialog(9, "x") == at + "/a.jpg"); fake("0 " + at + "/a.jpeg\n"); IS(dialog(9, "x") == at + "/a.jpeg");
  for (const char *x : {"*.png", "*.jpg", "*.bmp", "*.gif", "*.webp", "*.tif", "*.tiff", "*.heic", "*.avif"}) { fake("1\n"); dialog(5, ""); IS(count(heard(), linuxAnyCase((std::string("|") + x).c_str()).substr(1)) > 0); } // all that can be read is offered
}

/// Mac and iPad make their shaders out of the shared ones when they start. A new one they do not know stays as it is, and then nothing is drawn at all.
static void metal() {
  for (int part = 0; part < 4; part++) { int missing = 0; const std::string s = msl(MSL_PRE, part, "", &missing); IS(missing == 0);
    for (const char *x : {":SV_Target", "\ncbuffer ", "\nTexture2D ", "\nSamplerState "}) IS(s.find(x) == std::string::npos); }
}

static void one() {
  char *c = getcwd(nullptr, 0); const std::string at = c; free(c);
  home = at + "/data"; mkdir("data", 0755); mkdir("data/Drawings", 0755); put("data/Drawings/own.slop", "x"); put("with space.slop", "x");
  symlink("data", "link"); uint8_t b[1024];
  IS(firstOne()); IS(ds_opened(b, sizeof b) == 0);
  // The copies are started as programs of their own: a lock belongs to one that is open, and this one holds it.
  auto second = [&](const std::string &args) { return system(("./self second " + args).c_str()); };
  auto next = [&] { usleep(310000); const int64_t n = ds_opened(b, sizeof b); return wide(b, n > 0 ? (size_t)n : 0); };
  auto told = [&](const std::string &args, const std::vector<std::string> &want) {
    std::thread t([&] { IS(second(args) == 256); }); std::vector<std::string> got; for (int i = 0; i < 6; i++) { auto s = next(); if (!s.empty()) got.push_back(s); } t.join(); IS(got == want); };
  told("\"with space.slop\"", {at + "/with space.slop"});
  told("", {});
  told("link/Drawings/own.slop", {home + "/Drawings/own.slop"}); // its own drawing, by another way
  told("missing.slop says \"with space.slop\" data", {at + "/with space.slop"});
  { const double t = tick(); IS(second("--soon") == 256); IS(tick() - t > 900); } // nobody listens: it gives up, and leaves nothing behind
  IS(next().empty());
}

// ---- what strokes that blend copy of the paint under them, see native/win/since.h and native/win/reach.h
typedef long LONG; struct D3D11_RECT { LONG left, top, right, bottom; }; struct Near { float x0, y0, x1, y1; };
static std::vector<DsVtx> liveV; static std::vector<Near> nears; static int old_;
#include "win/since.h"
#include "win/reach.h"
/// Paints and copies at random places: wherever the copy is not what the picture is, it has to know that.
static void copies() {
  const int W = 64; srand(7); auto any = [] { const LONG a = rand() % W, b = rand() % W, c = 1 + rand() % 20, e = 1 + rand() % 20; return D3D11_RECT{a, b, std::min<LONG>(W, a + c), std::min<LONG>(W, b + e)}; };
  for (int round = 0; round < 40; round++) {
    std::vector<int> now(W * W, 0), copy(W * W, -1); Since s; s.add(any()); IS(s.n == 0); s.begin(1, {0, 0, W, W}); int no = 0, looks = 0, spared = 0;
    for (int i = 0; i < 300; i++) {
      const D3D11_RECT r = any(); D3D11_RECT k;
      if (i % 3) { no++; for (LONG y = r.top; y < r.bottom; y++) for (LONG x = r.left; x < r.right; x++) now[y * W + x] = no; s.add(r); }
      else {
        if (s.lacks(r, k)) { IS(Since::in(k, r)); for (LONG y = k.top; y < k.bottom; y++) for (LONG x = k.left; x < k.right; x++) copy[y * W + x] = now[y * W + x]; s.got(k); }
        for (LONG y = r.top; y < r.bottom; y++) for (LONG x = r.left; x < r.right; x++) if (copy[y * W + x] != now[y * W + x]) { IS(!"the copy is old where a stroke looks"); return; }
        looks++; spared += !s.lacks(r, k);
      }
      IS(s.n <= Since::MOST);
    }
    IS(spared * 10 > looks * 7); // what was just copied is not copied again, but where boxes had to be joined for want of room
  }
}
/// Every dab lies in the boxes, no two of them share a dot, and a long thin stroke is far less than the box around it.
static void reaches() {
  const D3D11_RECT r = {10, 20, 1210, 920}; const float m[6] = {1.5f, 0, 30, 0, 1.5f, 12};
  for (int live = 0; live < 2; live++) for (int k = 0; k < 20; k++) {
    std::vector<DsVtx> v(64 * 8); nears.assign(v.size() / 32, {1e30f, 1e30f, -1e30f, -1e30f});
    for (size_t i = 0; i < v.size(); i++) { DsVtx &q = v[i]; q = DsVtx{}; const float t = (float)i / (float)v.size(); q.x = 20 + 720 * t; q.y = 20 + 540 * (k % 2 ? 1 - t : t) + 20 * sinf(t * (float)k); q.w = (i % 2 ? -1.f : 1.f) * (2 + (float)(k % 5) * 6); q.v = i % 3 ? .4f : 1; const float e = 1.4143f * fabsf(q.w); Near &n = nears[i / 32]; n = {std::min(n.x0, q.x - e), std::min(n.y0, q.y - e), std::max(n.x1, q.x + e), std::max(n.y1, q.y + e)}; }
    DsDraw d = {}; d.kind = 4; d.count = (uint32_t)v.size(); d.src = live; liveV = v; Boxes o; reachOf(m, d, r, o); IS(o.size() > 1); IS(dotsOf(o) < .7 * (double)Since::size(r));
    std::vector<uint8_t> at(1210 * 920, 0); for (auto &b : o) { IS(Since::in(b, r)); for (LONG y = b.top; y < b.bottom; y++) for (LONG x = b.left; x < b.right; x++) { if (at[y * 1210 + x]) { IS(!"two boxes share a dot"); return; } at[y * 1210 + x] = 1; } }
    for (auto &q : v) { const float u = m[0] * q.x + m[2], w = m[4] * q.y + m[5], e = 1.4143f * fabsf(q.w) * 1.5f; for (LONG y = std::max<LONG>(r.top, (LONG)(w - e)); y < std::min<LONG>(r.bottom, (LONG)(w + e) + 1); y++) for (LONG x = std::max<LONG>(r.left, (LONG)(u - e)); x < std::min<LONG>(r.right, (LONG)(u + e) + 1); x++) if (!at[y * 1210 + x]) { IS(!"a dab lies outside of the boxes"); return; } }
    d.count = 100000; reachOf(m, d, r, o); IS(o.size() == 1 && !memcmp(&o[0], &r, sizeof r)); // points that are not there: all of it
  }
}

/// Two graphics cards, told by a /sys of our own.
static void card(const std::string& root, int n, const char* pci, const char* driver, const char* vendor, bool boot, const char* vram = "") {
  const std::string dev = root + "/devices/" + pci, at = root + "/class/drm/renderD" + std::to_string(128 + n);
  IS(!system(("mkdir -p '" + dev + "' '" + root + "/drivers/" + driver + "' '" + at + "' && ln -sfn ../../../devices/" + pci + " '" + at + "/device' && ln -sfn ../../drivers/" + driver + " '" + dev + "/driver'").c_str()));
  put(dev + "/vendor", std::string(vendor) + "\n"); put(dev + "/boot_vga", boot ? "1\n" : "0\n"); if (*vram) put(dev + "/mem_info_vram_total", vram);
}
static void cards() {
  auto asked = [](const char* root) { for (const char* k : CARD_WORDS) unsetenv(k); unsetenv("DRAWSLOP_GPU"); cardAsk(root); const char* a = getenv("DRI_PRIME"); return std::string(a ? a : getenv("__NV_PRIME_RENDER_OFFLOAD") ? "nvidia" : ""); };
  card("c1", 0, "0000:00:02.0", "i915", "0x8086", true); IS(asked("c1") == ""); // one card
  card("c1", 1, "0000:01:00.0", "nvidia", "0x10de", false); IS(asked("c1") == "nvidia"); IS(cardBack() && !getenv("__NV_PRIME_RENDER_OFFLOAD") && !cardBack());
  card("c2", 0, "0000:00:02.0", "i915", "0x8086", true); card("c2", 1, "0000:01:00.0", "nouveau", "0x10de", false); IS(asked("c2") == ""); // its free driver is slower than the processor's own
  card("c3", 0, "0000:c4:00.0", "amdgpu", "0x1002", true, "536870912"); card("c3", 1, "0000:03:00.0", "amdgpu", "0x1002", false, "8573157376"); IS(asked("c3") == "pci-0000_03_00_0");
  card("c4", 0, "0000:03:00.0", "amdgpu", "0x1002", true, "8573157376"); card("c4", 1, "0000:10:00.0", "amdgpu", "0x1002", false, "536870912"); IS(asked("c4") == ""); // the desktop has the fast one
  card("c5", 0, "0000:00:02.0", "i915", "0x8086", false); card("c5", 1, "0000:03:00.0", "xe", "0x8086", false); IS(asked("c5") == ""); // nobody knows which is the desktop's
  for (const char* k : CARD_WORDS) unsetenv(k);
  setenv("DRI_PRIME", "0", 1); cardAsk("c3"); IS(!strcmp(getenv("DRI_PRIME"), "0")); unsetenv("DRI_PRIME"); setenv("DRAWSLOP_GPU", "desktop", 1); cardAsk("c3"); IS(!getenv("DRI_PRIME")); unsetenv("DRAWSLOP_GPU");
  IS(asked("nowhere") == ""); for (const char* k : CARD_WORDS) unsetenv(k); unsetenv("DRAWSLOP_GPU");
}
/// Work and what every picture needs besides fit in whole turns of the screen, at every rate.
static void rates() {
  IS(paintMs(1000. / 60, 2) == 9 && paintMs(1000. / 60, 14) == 9); // as ever on most screens
  for (double hz : { 75., 90., 120., 144., 165., 240. }) for (double idle = .2; idle < 9; idle += .2) {
    const double one = 1000 / hz, w = paintMs(one, idle); double k = 1; while (one * (k - .1) - idle < 3 && k < 4) k++;
    IS(w >= 2.25 && w <= 9 && (k > 3 || w + idle <= one * (k - .1) + 1e-4));
  }
  IS(paintMs(1000. / 144, 1) < 4 && paintMs(1000. / 120, 1) < 5 && paintMs(1000. / 90, 1) <= 6.01);
}
/// A battery that is nearly empty, and a computer that saves power.
static void power() {
  auto bat = [](const char* root, const char* type, const char* left, const char* how, const char* of) { const std::string d = std::string(root) + "/class/power_supply/BAT0"; IS(!system(("mkdir -p " + d).c_str())); put(d + "/type", type); put(d + "/capacity", left); put(d + "/status", how); put(d + "/scope", of); };
  IS(!powerShort("p0")); bat("p1", "Battery\n", "80\n", "Discharging\n", "System\n"); IS(!powerShort("p1")); bat("p1", "Battery\n", "19\n", "Discharging\n", "System\n"); IS(powerShort("p1"));
  bat("p1", "Battery\n", "19\n", "Charging\n", "System\n"); IS(!powerShort("p1")); bat("p1", "Battery\n", "5\n", "Discharging\n", "Device\n"); IS(!powerShort("p1")); // that of a mouse or a pen
  IS(!system("mkdir -p p2/firmware/acpi")); put("p2/firmware/acpi/platform_profile", "low-power\n"); IS(powerShort("p2")); put("p2/firmware/acpi/platform_profile", "balanced\n"); IS(!powerShort("p2"));
}
int main(int n, char **v) {
  if (n > 1 && !strcmp(v[1], "second")) { home = "data"; char *c = getcwd(nullptr, 0); home = std::string(c) + "/data"; free(c); return firstOne(n > 2 && !strcmp(v[2], "--soon") ? 1000 : 10000) ? 0 : 1; }
  char d[] = "/tmp/drawslop-tests-XXXXXX"; const std::string me = linuxReal("/proc/self/exe"); if (!mkdtemp(d) || chdir(d) || symlink(me.c_str(), "self")) return 2;
  metal(); pictures(); colours(); names(); one(); copies(); reaches(); cards(); rates(); power();
  printf(bad ? "%d failed, see %s\n" : "all good\n", bad, d);
  if (!bad) { const std::string rm = std::string("rm -r ") + d; if (system(rm.c_str())) return 2; }
  // Photos of a camera have names in capitals, and zenity takes those for other letters. The name of the filter stays as it is read.
  IS(linuxAnyCase("Images | *.png *.jpg") == "Images | *.[pP][nN][gG] *.[jJ][pP][gG]");
  IS(linuxAnyCase("All files | *") == "All files | *");
  return bad != 0;
}
