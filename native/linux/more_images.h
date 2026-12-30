// Pictures of kinds that come from the web and from phones. GIF is read here. For WebP, TIFF, HEIC and AVIF the libraries of the system are used when they are there, which on
// a desktop they nearly always are; without them such a picture can not be read, and nothing else changes: the app does not need them to start.
#pragma once
#include <dlfcn.h>

/// The first picture of a GIF, on the area that all of them share. What it leaves open is see-through.
static bool linuxDecodeGif(const uint8_t *d, size_t len, std::vector<uint8_t> &out, int &outW, int &outH) {
  if (!d || len < 13 || memcmp(d, "GIF8", 4) || (d[4] != '7' && d[4] != '9') || d[5] != 'a') return false;
  const auto u16 = [&](size_t i) { return (uint32_t)d[i] | (uint32_t)d[i + 1] << 8; };
  const uint32_t W = u16(6), H = u16(8);
  if (!W || !H || W > LINUX_IMG_MAX_DIM || H > LINUX_IMG_MAX_DIM || (uint64_t)W * H > LINUX_IMG_MAX_PIXELS) return false;
  size_t at = 13, colours = 0;
  const uint8_t *pal = nullptr;
  if (d[10] & 128) { colours = (size_t)2 << (d[10] & 7); if (at + colours * 3 > len) return false; pal = d + at; at += colours * 3; }
  int clear = -1; // the number of the colour that is none
  for (;;) {
    if (at >= len) return false;
    const uint8_t k = d[at++];
    if (k == 0x21) { // something said about what follows
      if (at >= len) return false;
      const uint8_t what = d[at++];
      if (what == 0xF9 && at + 5 <= len && d[at] >= 4) clear = d[at + 1] & 1 ? d[at + 4] : -1;
      while (at < len && d[at]) at += (size_t)d[at] + 1;
      if (at++ >= len) return false;
      continue;
    }
    if (k != 0x2C || at + 9 > len) return false;
    break;
  }
  const uint32_t x0 = u16(at), y0 = u16(at + 2), w = u16(at + 4), h = u16(at + 6);
  const uint8_t how = d[at + 8];
  at += 9;
  if (!w || !h || x0 + w > W || y0 + h > H) return false;
  if (how & 128) { colours = (size_t)2 << (how & 7); if (at + colours * 3 > len) return false; pal = d + at; at += colours * 3; }
  if (!pal || at >= len) return false;
  const int bits = d[at++];
  if (bits < 2 || bits > 8) return false;
  out.assign((size_t)W * H * 4, 0);
  const uint32_t CLEAR = 1u << bits, END = CLEAR + 1;
  struct Bit { uint16_t before; uint8_t last, first; uint16_t n; };
  std::vector<Bit> t(4096);
  for (uint32_t i = 0; i < CLEAR; i++) t[i] = {0, (uint8_t)i, (uint8_t)i, 1};
  uint32_t next = END + 1, was = ~0u, hold = 0;
  int size = bits + 1, have = 0;
  size_t left = 0, done = 0;
  const size_t all = (size_t)w * h;
  std::vector<uint8_t> line(4097);
  // The lines come one after the other, or in four rounds.
  static const uint32_t FROM[4] = {0, 4, 2, 1}, STEP[4] = {8, 8, 4, 2};
  uint32_t x = 0, y = 0;
  int round = 0;
  const auto dot = [&](uint8_t c) {
    if ((int)c != clear && c < colours) {
      uint8_t *o = &out[((size_t)(y0 + y) * W + x0 + x) * 4];
      memcpy(o, pal + (size_t)c * 3, 3);
      o[3] = 255;
    }
    if (++x < w) return;
    x = 0;
    if (!(how & 64)) { y++; return; }
    y += STEP[round];
    while (y >= h && round < 3) y = FROM[++round];
  };
  while (done < all) {
    while (have < size) {
      if (!left) { if (at >= len || !(left = d[at++])) { have = -1; break; } }
      if (at >= len) { have = -1; break; }
      hold |= (uint32_t)d[at++] << have;
      have += 8;
      left--;
    }
    if (have < 0) break; // it ends early: what there is is shown
    const uint32_t c = hold & ((1u << size) - 1);
    hold >>= size;
    have -= size;
    if (c == CLEAR) { next = END + 1; size = bits + 1; was = ~0u; continue; }
    if (c == END) break;
    if (was == ~0u) { if (c >= CLEAR) break; dot((uint8_t)c); done++; was = c; continue; }
    if (c > next || (c == next && next >= 4096)) break;
    const uint32_t from = c < next ? c : was;
    size_t n = t[from].n;
    uint32_t q = from;
    for (size_t i = n; i--; q = t[q].before) line[i] = t[q].last;
    if (c == next) line[n++] = t[was].first;
    for (size_t i = 0; i < n && done < all; i++, done++) dot(line[i]);
    if (next < 4096) {
      t[next] = {(uint16_t)was, line[0], t[was].first, (uint16_t)(t[was].n + 1)};
      if (++next == (1u << size) && size < 12) size++;
    }
    was = c;
  }
  outW = (int)W;
  outH = (int)H;
  return done > 0;
}

/// Colour times cover, as everything here has it.
static void linuxCover(std::vector<uint8_t> &px) {
  for (size_t i = 0; i + 3 < px.size(); i += 4) {
    const uint32_t a = px[i + 3];
    if (a < 255) for (int c = 0; c < 3; c++) px[i + c] = (uint8_t)((px[i + c] * a + 127) / 255);
  }
}

static bool linuxFits(int64_t w, int64_t h) { return w > 0 && h > 0 && w <= LINUX_IMG_MAX_DIM && h <= LINUX_IMG_MAX_DIM && (uint64_t)(w * h) <= LINUX_IMG_MAX_PIXELS; }

/// A library of the system by one of its names, or nothing.
static void *linuxLib(std::initializer_list<const char *> names) {
  for (const char *n : names) if (void *l = dlopen(n, RTLD_NOW | RTLD_LOCAL)) return l;
  return nullptr;
}

static bool linuxDecodeWebp(const uint8_t *d, size_t len, std::vector<uint8_t> &out, int &outW, int &outH) {
  if (!d || len < 20 || memcmp(d, "RIFF", 4) || memcmp(d + 8, "WEBP", 4)) return false;
  static void *lib = linuxLib({"libwebp.so.7", "libwebp.so.6", "libwebp.so"});
  if (!lib) { logf("WebP pictures need libwebp"); return false; }
  static const auto info = (int (*)(const uint8_t *, size_t, int *, int *))dlsym(lib, "WebPGetInfo");
  static const auto into = (uint8_t *(*)(const uint8_t *, size_t, uint8_t *, size_t, int))dlsym(lib, "WebPDecodeRGBAInto");
  if (!info || !into) return false;
  // One that moves: its first picture is wrapped up as if it was the only one.
  std::vector<uint8_t> one;
  for (size_t i = 12; i + 8 <= len;) {
    const uint32_t n = (uint32_t)d[i + 4] | (uint32_t)d[i + 5] << 8 | (uint32_t)d[i + 6] << 16 | (uint32_t)d[i + 7] << 24;
    if (n > len - i - 8) break;
    if (!memcmp(d + i, "ICCP", 4)) readProfile(theColours, d + i + 8, n);
    if (!memcmp(d + i, "ANMF", 4) && n > 24) {
      const uint8_t *p = d + i + 24;
      const size_t m = n - 16;
      const auto low = [&](uint32_t v) { for (int k = 0; k < 4; k++) one.push_back((uint8_t)(v >> 8 * k)); };
      const auto word = [&](const char *w) { one.insert(one.end(), w, w + 4); };
      const bool cover = !memcmp(p, "ALPH", 4);
      word("RIFF"); low((uint32_t)(4 + m + (cover ? 18 : 0))); word("WEBP");
      if (cover) { word("VP8X"); low(10); low(16); one.insert(one.end(), d + i + 14, d + i + 20); } // its width and height stand there the same way
      one.insert(one.end(), p, p + m);
      d = one.data();
      len = one.size();
      break;
    }
    i += 8 + (size_t)n + (n & 1);
  }
  int w = 0, h = 0;
  if (!info(d, len, &w, &h) || !linuxFits(w, h)) return false;
  out.assign((size_t)w * h * 4, 0);
  if (!into(d, len, out.data(), out.size(), w * 4)) return false;
  linuxCover(out);
  outW = w;
  outH = h;
  return true;
}

static bool linuxDecodeTiff(const std::string &path, const uint8_t *d, size_t len, std::vector<uint8_t> &out, int &outW, int &outH) {
  if (!d || len < 8 || (memcmp(d, "II*\0", 4) && memcmp(d, "MM\0*", 4))) return false;
  static void *lib = linuxLib({"libtiff.so.6", "libtiff.so.5", "libtiff.so"});
  if (!lib) { logf("TIFF pictures need libtiff"); return false; }
  static const auto open = (void *(*)(const char *, const char *))dlsym(lib, "TIFFOpen");
  static const auto field = (int (*)(void *, uint32_t, ...))dlsym(lib, "TIFFGetField");
  static const auto image = (int (*)(void *, uint32_t, uint32_t, uint32_t *, int, int))dlsym(lib, "TIFFReadRGBAImageOriented");
  static const auto shut = (void (*)(void *))dlsym(lib, "TIFFClose");
  static const auto quiet = (void *(*)(void *))dlsym(lib, "TIFFSetWarningHandler");
  if (!open || !field || !image || !shut) return false;
  if (quiet) quiet(nullptr);
  void *t = open(path.c_str(), "r");
  if (!t) return false;
  uint32_t w = 0, h = 0;
  bool ok = field(t, 256, &w) && field(t, 257, &h) && linuxFits(w, h);
  if (ok) {
    out.assign((size_t)w * h * 4, 0);
    ok = image(t, w, h, (uint32_t *)out.data(), 1, 0) != 0; // from the top left; red is the lowest byte, and colour is times cover already
    outW = (int)w;
    outH = (int)h;
    uint32_t n = 0;
    const uint8_t *icc = nullptr;
    if (ok && field(t, 34675, &n, &icc) && icc) readProfile(theColours, icc, n);
  }
  shut(t);
  return ok;
}

/// HEIC of phones, and AVIF.
static bool linuxDecodeHeif(const uint8_t *d, size_t len, std::vector<uint8_t> &out, int &outW, int &outH) {
  if (!d || len < 16 || memcmp(d + 4, "ftyp", 4)) return false;
  struct Err { int code, sub; const char *words; };
  static void *lib = linuxLib({"libheif.so.1", "libheif.so"});
  if (!lib) { logf("HEIC and AVIF pictures need libheif"); return false; }
  static const auto make = (void *(*)())dlsym(lib, "heif_context_alloc");
  static const auto drop = (void (*)(void *))dlsym(lib, "heif_context_free");
  static const auto read = (Err (*)(void *, const void *, size_t, const void *))dlsym(lib, "heif_context_read_from_memory_without_copy");
  static const auto first = (Err (*)(void *, void **))dlsym(lib, "heif_context_get_primary_image_handle");
  static const auto let = (void (*)(const void *))dlsym(lib, "heif_image_handle_release");
  static const auto wide_ = (int (*)(const void *))dlsym(lib, "heif_image_handle_get_width");
  static const auto high = (int (*)(const void *))dlsym(lib, "heif_image_handle_get_height");
  static const auto decode = (Err (*)(const void *, void **, int, int, const void *))dlsym(lib, "heif_decode_image");
  static const auto iw = (int (*)(const void *, int))dlsym(lib, "heif_image_get_width");
  static const auto ih = (int (*)(const void *, int))dlsym(lib, "heif_image_get_height");
  static const auto plane = (const uint8_t *(*)(const void *, int, int *))dlsym(lib, "heif_image_get_plane_readonly");
  static const auto gone = (void (*)(const void *))dlsym(lib, "heif_image_release");
  // What its colours mean: a profile, or numbers of which 12 is Display P3.
  static const auto kind = (int (*)(const void *))dlsym(lib, "heif_image_handle_get_color_profile_type");
  static const auto large = (size_t (*)(const void *))dlsym(lib, "heif_image_handle_get_raw_color_profile_size");
  static const auto raw = (Err (*)(const void *, void *))dlsym(lib, "heif_image_handle_get_raw_color_profile");
  struct Numbers { uint8_t version; int primaries, transfer; };
  static const auto told = (Err (*)(const void *, Numbers **))dlsym(lib, "heif_image_handle_get_nclx_color_profile");
  static const auto free_ = (void (*)(Numbers *))dlsym(lib, "heif_nclx_color_profile_free");
  if (!make || !drop || !read || !first || !let || !wide_ || !high || !decode || !iw || !ih || !plane || !gone) return false;
  void *c = make(), *h = nullptr, *i = nullptr;
  if (!c) return false;
  bool ok = false;
  Err e = read(c, d, len, nullptr);
  if (!e.code) e = first(c, &h);
  if (!e.code && h && linuxFits(wide_(h), high(h))) e = decode(h, &i, 1, 11, nullptr); // red, green, blue and cover, a byte each
  if (e.code) logf("HEIC or AVIF: %s", e.words ? e.words : "?");
  if (i) {
    const int CH = 10, w = iw(i, CH), hh = ih(i, CH);
    int row = 0;
    const uint8_t *p = plane(i, CH, &row);
    if (p && linuxFits(w, hh) && row >= w * 4) {
      out.resize((size_t)w * hh * 4);
      for (int y = 0; y < hh; y++) memcpy(&out[(size_t)y * w * 4], p + (size_t)y * (size_t)row, (size_t)w * 4);
      linuxCover(out);
      outW = w;
      outH = hh;
      ok = true;
    }
    gone(i);
  }
  if (ok && kind && large && raw && told && free_) {
    const int k = kind(h);
    if (k == ('n' << 24 | 'c' << 16 | 'l' << 8 | 'x')) {
      Numbers *n = nullptr;
      if (!told(h, &n).code && n && n->primaries == 12) p3Colours(theColours);
      if (n) free_(n);
    } else if (const size_t n = k ? large(h) : 0; n && n < (1u << 24)) {
      std::vector<uint8_t> b(n);
      if (!raw(h, b.data()).code) readProfile(theColours, b.data(), n);
    }
  }
  if (h) let(h);
  drop(c);
  return ok;
}
