// The colours of a picture that carries a colour profile of its own, made sRGB. A photo of an iPhone or iPad does (Display P3), and came out paler without this. For
// Linux and Windows: Android and the iPad do the same by themselves. Only profiles of three curves and a matrix, which is what cameras, screens and paint programs write;
// one for a press, for grey or with tables only is not for here.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

struct Colours {
  bool on = false, known = false; // there is something to do; a profile was understood
  float curve[3][256], m[9]; // each value as light, and that light to the light of sRGB
};
static thread_local Colours theColours; // of the picture that is being read

static float lightOf(float v) { return v <= .04045f ? v / 12.92f : powf((v + .055f) / 1.055f, 2.4f); }

/// Takes the columns of red, green and blue as they are seen by white paper (D50). False: it is sRGB already, or near enough.
static bool primaries(Colours &o, const float (&c)[3][3]) {
  static const float TO[9] = {3.1338561f, -1.6168667f, -.4906146f, -.9787684f, 1.9161415f, .0334540f, .0719453f, -.2289914f, 1.4052427f};
  bool same = true;
  o.known = false;
  for (int y = 0; y < 3; y++)
    for (int x = 0; x < 3; x++) {
      float s = 0;
      for (int k = 0; k < 3; k++) s += TO[y * 3 + k] * c[x][k];
      if (!std::isfinite(s) || fabsf(s) > 100) return false;
      o.m[y * 3 + x] = s;
      same = same && fabsf(s - (x == y)) < .004f;
    }
  for (int k = 0; k < 3; k++)
    for (int i = 0; i < 256; i++) same = same && fabsf(o.curve[k][i] - lightOf(i / 255.f)) < .003f;
  o.known = true;
  return o.on = !same;
}

/// Looks through an ICC profile. It comes with the picture, so nothing in it is to be trusted.
static bool readProfile(Colours &o, const uint8_t *d, size_t len) {
  o.on = o.known = false;
  if (!d || len < 132 || memcmp(d + 16, "RGB ", 4) || memcmp(d + 20, "XYZ ", 4)) return false;
  const auto u32 = [&](size_t i) { return (uint32_t)d[i] << 24 | (uint32_t)d[i + 1] << 16 | (uint32_t)d[i + 2] << 8 | d[i + 3]; };
  const auto u16 = [&](size_t i) { return (uint32_t)d[i] << 8 | d[i + 1]; };
  const auto part = [&](size_t i) { return (float)(int32_t)u32(i) / 65536.f; };
  const auto find = [&](const char *n, size_t &at, size_t &size) {
    const size_t tags = std::min<size_t>(u32(128), (len - 132) / 12);
    for (size_t i = 0; i < tags; i++) {
      const size_t q = 132 + i * 12;
      if (memcmp(d + q, n, 4)) continue;
      at = u32(q + 4);
      size = u32(q + 8);
      return at <= len && size <= len - at && size >= 12;
    }
    return false;
  };
  static const char *const LIGHT[3] = {"rXYZ", "gXYZ", "bXYZ"}, *const CURVE[3] = {"rTRC", "gTRC", "bTRC"};
  float c[3][3];
  for (int k = 0; k < 3; k++) {
    size_t at, n;
    if (!find(LIGHT[k], at, n) || n < 20 || memcmp(d + at, "XYZ ", 4)) return false;
    for (int i = 0; i < 3; i++) c[k][i] = part(at + 8 + (size_t)i * 4);
    if (!find(CURVE[k], at, n)) return false;
    float *t = o.curve[k];
    if (!memcmp(d + at, "curv", 4)) {
      const size_t many = u32(at + 8);
      if (many > (n - 12) / 2) return false;
      for (int i = 0; i < 256; i++) {
        const float v = i / 255.f;
        if (!many) t[i] = v;
        else if (many == 1) t[i] = powf(v, (float)u16(at + 12) / 256.f);
        else {
          const float p = v * (float)(many - 1);
          const size_t a = std::min((size_t)p, many - 2);
          const float f = p - (float)a, x = (float)u16(at + 12 + a * 2), y = (float)u16(at + 14 + a * 2);
          t[i] = (x + (y - x) * f) / 65535.f;
        }
      }
    } else if (!memcmp(d + at, "para", 4)) {
      static const int MANY[5] = {1, 3, 4, 5, 7};
      const uint32_t kind = u16(at + 8);
      if (kind > 4 || n < 12 + (size_t)MANY[kind] * 4) return false;
      float p[7] = {1, 1, 0, 0, 0, 0, 0}; // g a b c d e f
      for (int i = 0; i < MANY[kind]; i++) p[i] = part(at + 12 + (size_t)i * 4);
      const float g = p[0], a = p[1], b = p[2];
      for (int i = 0; i < 256; i++) {
        const float v = i / 255.f, up = powf(std::max(0.f, a * v + b), g);
        switch (kind) {
          case 0: t[i] = powf(v, g); break;
          case 1: t[i] = a * v + b >= 0 ? up : 0; break;
          case 2: t[i] = a * v + b >= 0 ? up + p[3] : p[3]; break;
          case 3: t[i] = v >= p[4] ? up : p[3] * v; break;
          default: t[i] = v >= p[4] ? up + p[5] : p[3] * v + p[6]; break;
        }
      }
    } else return false;
    for (int i = 0; i < 256; i++) {
      if (!std::isfinite(t[i])) return false;
      t[i] = std::clamp(t[i], 0.f, 1.f);
    }
  }
  return primaries(o, c);
}

/// Display P3 without a profile, told by a number: HEIC and AVIF do that.
static void p3Colours(Colours &o) {
  static const float C[3][3] = {{.51512f, .24120f, -.00105f}, {.29198f, .69225f, .04189f}, {.15710f, .06657f, .78407f}};
  for (auto &t : o.curve) for (int i = 0; i < 256; i++) t[i] = lightOf(i / 255.f);
  primaries(o, C);
}

/// The profile of a JPEG, which may be in pieces.
static void jpegProfile(Colours &o, const uint8_t *d, size_t len) {
  std::vector<std::vector<uint8_t>> v(256);
  size_t at = 2, had = 0, all = 0;
  while (at + 4 <= len && d[at] == 0xFF) {
    const uint8_t k = d[at + 1];
    if (k == 0xFF) { at++; continue; }
    if (k == 0xD9 || k == 0xDA) break;
    if (k == 1 || (k >= 0xD0 && k <= 0xD7)) { at += 2; continue; }
    const size_t n = (size_t)d[at + 2] << 8 | d[at + 3];
    if (n < 2 || at + 2 + n > len) break;
    const uint8_t *p = d + at + 4;
    if (k == 0xE2 && n > 16 && !memcmp(p, "ICC_PROFILE\0", 12)) {
      all = p[13];
      if (v[p[12]].empty()) { v[p[12]].assign(p + 14, p + n - 2); had++; }
    }
    at += 2 + n;
  }
  if (!all || had < all) return;
  std::vector<uint8_t> b;
  for (size_t i = 1; i <= all; i++) b.insert(b.end(), v[i].begin(), v[i].end());
  readProfile(o, b.data(), b.size());
}

/// The same picture in sRGB, colour times cover as everything here has it.
static void toSrgb(const Colours &o, uint8_t *px, size_t len) {
  if (!o.on) return;
  static const std::vector<uint8_t> back = [] { // light to a value; fine enough for the dark ones, where a step of light is most
    std::vector<uint8_t> t(1 << 14);
    for (size_t i = 0; i < t.size(); i++) {
      const float l = (float)i / (float)(t.size() - 1);
      t[i] = (uint8_t)lroundf(255 * (l <= .0031308f ? l * 12.92f : 1.055f * powf(l, 1 / 2.4f) - .055f));
    }
    return t;
  }();
  uint32_t was = 0, now = 0; // the last colour and what became of it: much of a picture is one colour
  for (size_t i = 0; i + 3 < len; i += 4) {
    const uint32_t a = px[i + 3];
    if (!a) continue;
    uint32_t q;
    memcpy(&q, &px[i], 4);
    if (q != was || !i) {
      float l[3];
      for (int k = 0; k < 3; k++) l[k] = o.curve[k][a == 255 ? px[i + k] : std::min(255u, (px[i + k] * 255u + a / 2) / a)];
      uint8_t b[4] = {0, 0, 0, (uint8_t)a};
      for (int k = 0; k < 3; k++) {
        const float s = o.m[k * 3] * l[0] + o.m[k * 3 + 1] * l[1] + o.m[k * 3 + 2] * l[2];
        const uint32_t v = back[(size_t)(std::clamp(s, 0.f, 1.f) * (float)(back.size() - 1) + .5f)];
        b[k] = (uint8_t)(a == 255 ? v : (v * a + 127) / 255);
      }
      was = q;
      memcpy(&now, b, 4);
    }
    memcpy(&px[i], &now, 4);
  }
}
