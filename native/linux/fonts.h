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

static bool linuxFontMatch(int weight, std::string &outPath, int &outIndex) {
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

static void fonts() {
  SAFE(atlasV);
  std::vector<uint8_t> atlas((size_t)AT * AT, 0);
  memset(glyphs, 0, sizeof(glyphs));

  // Calibrated pixel sizes matching Windows Segoe UI visual metrics.
  const float px[FONTS] = {11.5f, 11.5f, 19.0f, 10.0f};
  const int wt[FONTS] = {400, 600, 650, 500};
  const float scale = dpi > 0.f ? dpi : 1.f;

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
            (float)Y / (float)AT,
            (float)(X + pw) / (float)AT,
            (float)(Y + ph) / (float)AT,
            (float)pw,
            (float)ph,
            -2.f,
            0.f,
            adv,
        };
      } else {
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

  if (D) {
    D3D11_TEXTURE2D_DESC d = {AT, AT, 1, 1, DXGI_FORMAT_R8_UNORM, {1, 0}, D3D11_USAGE_DEFAULT, D3D11_BIND_SHADER_RESOURCE, 0, 0};
    D3D11_SUBRESOURCE_DATA sd = {atlas.data(), AT};
    ID3D11Texture2D *t = nullptr;
    if (SUCCEEDED(D->CreateTexture2D(&d, &sd, &t)) && t) {
      D->CreateShaderResourceView(t, nullptr, &atlasV);
      SAFE(t);
    }
  }
}
