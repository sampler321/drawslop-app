// Linux font atlas: Fontconfig + FreeType rasterization into the shared R8 glyph atlas.
#pragma once
#include <fontconfig/fontconfig.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>

// Calibrated pixel sizes matching Windows Segoe UI visual metrics.
static const float LETTER_PX[FONTS] = {11.5f, 11.5f, 19.0f, 10.0f};
static const int LETTER_WT[FONTS] = {400, 600, 650, 500};
static void lettersAgain();

/// The font for text of this weight, or, with a letter, the one that has that letter.
static bool linuxFontMatch(int weight, std::string &outPath, int &outIndex, uint32_t letter = 0) {
  outPath.clear();
  outIndex = 0;
  if (!FcInit()) return false;
  FcPattern *pat = FcNameParse((const FcChar8 *)"sans-serif");
  if (!pat) return false;
  int fcWeight = FC_WEIGHT_REGULAR;
  if (weight >= 650) fcWeight = FC_WEIGHT_BOLD;
  else if (weight >= 600) fcWeight = FC_WEIGHT_SEMIBOLD;
  else if (weight >= 500) fcWeight = FC_WEIGHT_MEDIUM;
  FcPatternAddInteger(pat, FC_WEIGHT, fcWeight);
  FcCharSet *has = letter ? FcCharSetCreate() : nullptr;
  if (has) { FcCharSetAddChar(has, letter); FcPatternAddCharSet(pat, FC_CHARSET, has); FcCharSetDestroy(has); }
  FcConfigSubstitute(nullptr, pat, FcMatchPattern);
  FcDefaultSubstitute(pat);
  FcResult res = FcResultNoMatch;
  FcPattern *match = FcFontMatch(nullptr, pat, &res);
  FcPatternDestroy(pat);
  if (!match) return false;
  FcChar8 *file = nullptr;
  int idx = 0;
  bool ok = (FcPatternGetString(match, FC_FILE, 0, &file) == FcResultMatch && file != nullptr);
  if (ok) {
    outPath = (const char *)file;
    if (FcPatternGetInteger(match, FC_INDEX, 0, &idx) == FcResultMatch && idx >= 0) outIndex = idx;
  }
  FcPatternDestroy(match);
  return ok;
}

/// All plain letters have to fit in the upper half of their picture. At 400 %, or with a font with tall lines, they do not: then they are made a little smaller, where the last ones were missing.
static float letterFit = 1;
static bool fontsAt() {
  std::vector<uint8_t> atlas((size_t)AT * ATH, 0);
  memset(glyphs, 0, sizeof(glyphs));

  const float *px = LETTER_PX;
  const int *wt = LETTER_WT;
  const float scale = (dpi > 0.f ? dpi : 1.f) * letterFit;
  bool all = true;

  FT_Library ft = nullptr;
  const bool hasFt = (FT_Init_FreeType(&ft) == 0 && ft != nullptr);

  int X = 2, Y = 2;
  for (int f = 0; f < FONTS; f++) {
    const float z = px[f] * scale;
    const int fallbackH = std::max(1, (int)ceilf(z * 1.33f));
    const int fallbackBase = std::max(1, (int)lroundf(z * 1.079f));

    FT_Face face = nullptr;
    if (hasFt) {
      std::string path;
      int idx = 0;
      if (linuxFontMatch(wt[f], path, idx)) {
        if (FT_New_Face(ft, path.c_str(), (FT_Long)idx, &face) != 0) face = nullptr;
      }
      if (face) {
        const FT_UInt pixH = (FT_UInt)std::max(1l, lroundf(z));
        FT_Set_Pixel_Sizes(face, 0, pixH);
      }
    }

    int ph = fallbackH;
    int base = fallbackBase;
    if (face && face->size) {
      const int asc = (int)((face->size->metrics.ascender + 63) >> 6);
      const int desc = (int)((-face->size->metrics.descender + 63) >> 6);
      if (asc > 0 && asc + std::max(0, desc) > ph) ph = asc + std::max(0, desc);
      if (asc > 0) base = std::clamp(asc, 1, std::max(1, ph - 1));
    }

    for (int c = 0; c < 95; c++) {
      const FT_ULong ch = (FT_ULong)(32 + c);
      float adv = z * 0.55f;
      bool loaded = false;
      if (face && FT_Load_Char(face, ch, FT_LOAD_RENDER) == 0 && face->glyph) {
        loaded = true;
        adv = (float)face->glyph->advance.x / 64.f;
        if (adv <= 0.f && ch == 32) adv = z * 0.3f;
      }

      const int pw = std::max(4, (int)ceilf(adv) + 4);
      if (X + pw + 2 > (int)AT) {
        X = 2;
        Y += ph + 3;
      }

      if (Y + ph < (int)AT && X + pw <= (int)AT) {
        if (loaded) {
          const FT_GlyphSlot slot = face->glyph;
          const FT_Bitmap &bm = slot->bitmap;
          const int dstX0 = X + 2 + slot->bitmap_left;
          const int dstY0 = Y + base - slot->bitmap_top;
          for (unsigned row = 0; row < bm.rows; row++) {
            const int dy = dstY0 + (int)row;
            if (dy < Y || dy >= Y + ph || dy < 0 || dy >= (int)AT) continue;
            const uint8_t *srcRow = bm.pitch >= 0
                ? bm.buffer + (size_t)row * (size_t)bm.pitch
                : bm.buffer + (size_t)(bm.rows - 1 - row) * (size_t)(-bm.pitch);
            uint8_t *dstRow = &atlas[(size_t)dy * AT];
            for (unsigned col = 0; col < bm.width; col++) {
              const int dx = dstX0 + (int)col;
              if (dx < X || dx >= X + pw || dx < 0 || dx >= (int)AT) continue;
              uint8_t v = 0;
              if (bm.pixel_mode == FT_PIXEL_MODE_GRAY) {
                v = srcRow[col];
              } else if (bm.pixel_mode == FT_PIXEL_MODE_MONO) {
                v = (srcRow[col >> 3] & (0x80u >> (col & 7))) ? 255 : 0;
              }
              if (v > dstRow[dx]) dstRow[dx] = v;
            }
          }
        }
        DsGlyph &g = glyphs[f * 95 + c];
        g = {
            (float)X / (float)AT,
            (float)Y / (float)ATH,
            (float)(X + pw) / (float)AT,
            (float)(Y + ph) / (float)ATH,
            (float)pw,
            (float)ph,
            -2.f,
            0.f,
            adv,
        };
      } else {
        all = false;
        DsGlyph &g = glyphs[f * 95 + c];
        g = {0.f, 0.f, 0.f, 0.f, (float)pw, (float)ph, -2.f, 0.f, adv};
      }
      X += pw + 2;
    }

    if (face) FT_Done_Face(face);
    X = 2;
    Y += ph + 3;
  }

  if (ft) FT_Done_FreeType(ft);
  if (!all && letterFit > .4f) return false;

  SAFE(atlasV);
  if (D) {
    D3D11_TEXTURE2D_DESC d = {AT, ATH, 1, 1, DXGI_FORMAT_R8_UNORM, {1, 0}, D3D11_USAGE_DEFAULT, D3D11_BIND_SHADER_RESOURCE, 0, 0};
    D3D11_SUBRESOURCE_DATA sd = {atlas.data(), AT};
    ID3D11Texture2D *t = nullptr;
    if (SUCCEEDED(D->CreateTexture2D(&d, &sd, &t)) && t) {
      D->CreateShaderResourceView(t, nullptr, &atlasV);
      SAFE(t);
    }
  }
  lettersAgain();
  return true;
}
static void fonts() {
  letterFit = 1;
  while (!fontsAt()) letterFit *= .94f;
  if (letterFit < 1) logf("letters at %.0f %%, to fit", letterFit * 100);
}

/// A letter beyond the plain ones, from whatever font of the system has it. The fonts stay open: names in one script take them all from one or two.
static bool letterOf(uint32_t c, int f, std::vector<uint8_t> &px, int &w, int &h, float &adv) {
  static FT_Library ft;
  static std::vector<std::pair<std::string, FT_Face>> open;
  if (!ft && FT_Init_FreeType(&ft) != 0) { ft = nullptr; return false; }
  const float z = LETTER_PX[f] * (dpi > 0.f ? dpi : 1.f) * letterFit;
  FT_Face main = nullptr, face = nullptr;
  for (int k = 0; k < 2 && !face; k++) {
    std::string path;
    int idx = 0;
    if (!linuxFontMatch(LETTER_WT[f], path, idx, k ? c : 0)) continue;
    const std::string key = path + "#" + std::to_string(idx);
    FT_Face q = nullptr;
    for (auto &o : open) if (o.first == key) q = o.second;
    if (!q) {
      if (FT_New_Face(ft, path.c_str(), (FT_Long)idx, &q) != 0) continue;
      open.push_back({key, q});
    }
    if (FT_Set_Pixel_Sizes(q, 0, (FT_UInt)std::max(1l, lroundf(z))) != 0) continue; // pictures of one size only, as colour fonts have
    if (!main) main = q;
    if (FT_Get_Char_Index(q, c)) face = q;
  }
  if (!main || !face) return false;
  // As high as the plain letters, and on their line.
  int base = std::max(1, (int)lroundf(z * 1.079f));
  h = std::max(1, (int)ceilf(z * 1.33f));
  const int asc = (int)((main->size->metrics.ascender + 63) >> 6), desc = (int)((-main->size->metrics.descender + 63) >> 6);
  if (asc > 0 && asc + std::max(0, desc) > h) h = asc + std::max(0, desc);
  if (asc > 0) base = std::clamp(asc, 1, std::max(1, h - 1));
  if (FT_Load_Char(face, c, FT_LOAD_RENDER) != 0) return false;
  const FT_GlyphSlot slot = face->glyph;
  const FT_Bitmap &bm = slot->bitmap;
  adv = (float)slot->advance.x / 64.f;
  if (bm.pixel_mode != FT_PIXEL_MODE_GRAY && bm.pixel_mode != FT_PIXEL_MODE_MONO) return false;
  w = std::max(4, (int)ceilf(adv) + 4);
  px.assign((size_t)w * h, 0);
  for (int y = 0; y < (int)bm.rows; y++) {
    const int dy = base - slot->bitmap_top + y;
    if (dy < 0 || dy >= h) continue;
    const uint8_t *row = bm.pitch >= 0 ? bm.buffer + (size_t)y * bm.pitch : bm.buffer + (size_t)(bm.rows - 1 - y) * (size_t)(-bm.pitch);
    for (int x = 0; x < (int)bm.width; x++) {
      const int dx = 2 + slot->bitmap_left + x;
      if (dx >= 0 && dx < w) px[(size_t)dy * w + dx] = bm.pixel_mode == FT_PIXEL_MODE_GRAY ? row[x] : (row[x >> 3] & (0x80u >> (x & 7))) ? 255 : 0;
    }
  }
  return true;
}

/// Which font has letters that another one lacks. Fontconfig puts all of them in order, for the language of this computer and the looks asked for; the first that has every letter is taken, or else the one with most.
API int64_t ds_font_for(const uint8_t *, size_t, uint32_t, uint32_t weight, uint32_t slant, const uint8_t *s, size_t k, uint8_t *o, size_t m) {
  if (!FcInit()) return 0;
  FcPattern *pat = FcNameParse((const FcChar8 *)"sans-serif");
  FcCharSet *want = FcCharSetCreate();
  if (!pat || !want) { if (pat) FcPatternDestroy(pat); if (want) FcCharSetDestroy(want); return 0; }
  for (size_t i = 0; i < k;) {
    FcChar32 c = 0;
    const int n = FcUtf8ToUcs4(s + i, &c, (int)(k - i));
    if (n <= 0) break;
    FcCharSetAddChar(want, c);
    i += (size_t)n;
  }
  const FcChar32 all = FcCharSetCount(want);
  FcPatternAddInteger(pat, FC_WEIGHT, FcWeightFromOpenType((int)std::clamp(weight, 1u, 999u)));
  FcPatternAddInteger(pat, FC_SLANT, slant ? FC_SLANT_ITALIC : FC_SLANT_ROMAN);
  FcPatternAddBool(pat, FC_OUTLINE, FcTrue);
  FcPatternAddCharSet(pat, FC_CHARSET, want);
  FcConfigSubstitute(nullptr, pat, FcMatchPattern);
  FcDefaultSubstitute(pat);
  FcResult res = FcResultNoMatch;
  FcFontSet *set = FcFontSort(nullptr, pat, FcFalse, nullptr, &res);
  std::string best;
  FcChar32 most = 0;
  for (int i = 0; set && i < set->nfont && most < all; i++) {
    FcCharSet *has = nullptr;
    FcChar8 *file = nullptr;
    FcBool lines = FcTrue;
    int at = 0;
    if (FcPatternGetCharSet(set->fonts[i], FC_CHARSET, 0, &has) != FcResultMatch || FcPatternGetString(set->fonts[i], FC_FILE, 0, &file) != FcResultMatch || !has || !file) continue;
    if (FcPatternGetBool(set->fonts[i], FC_OUTLINE, 0, &lines) == FcResultMatch && !lines) continue; // pictures of emoji
    const FcChar32 n = FcCharSetIntersectCount(want, has);
    if (n <= most) continue;
    most = n;
    FcPatternGetInteger(set->fonts[i], FC_INDEX, 0, &at);
    best = std::to_string(at & 0xffff) + "\n" + (const char *)file; // above that is which shape of a font with many
  }
  if (set) FcFontSetDestroy(set);
  FcCharSetDestroy(want);
  FcPatternDestroy(pat);
  return most ? out(best, o, m) : 0;
}
