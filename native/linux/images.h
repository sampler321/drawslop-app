// Linux image decode/encode (libpng + libjpeg), EXIF orientation, DPI metadata, and async export.
#pragma once
#include <png.h>
#include <jpeglib.h>
#include <errno.h>
#include <setjmp.h>
#include <unistd.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

static const uint32_t LINUX_IMG_MAX_DIM = 16384;
static const uint64_t LINUX_IMG_MAX_PIXELS = 1ull << 26; // 64M pixels (~256MB RGBA)
#include "../win/colours.h"

// ---- EXIF orientation (JPEG APP1, tag 0x0112) ----

static uint16_t linuxExifU16(const uint8_t *p, bool le) {
  return le ? (uint16_t)(p[0] | ((uint16_t)p[1] << 8))
            : (uint16_t)(((uint16_t)p[0] << 8) | p[1]);
}

static uint32_t linuxExifU32(const uint8_t *p, bool le) {
  return le ? ((uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24))
            : (((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | (uint32_t)p[3]);
}

static int linuxJpegExifOrientation(const uint8_t *data, size_t len) {
  if (!data || len < 4 || data[0] != 0xFF || data[1] != 0xD8) return 1;
  size_t pos = 2;
  while (pos + 4 <= len) {
    while (pos < len && data[pos] == 0xFF) pos++;
    if (pos >= len) break;
    const uint8_t marker = data[pos++];
    if (marker == 0xD9 || marker == 0xDA) break; // EOI or SOS
    if (marker == 0x01 || (marker >= 0xD0 && marker <= 0xD7)) continue;
    if (pos + 2 > len) break;
    const size_t segLen = ((size_t)data[pos] << 8) | (size_t)data[pos + 1];
    if (segLen < 2 || pos + segLen > len) break;
    if (marker == 0xE1 && segLen >= 16) {
      const uint8_t *seg = data + pos + 2;
      const size_t segDataLen = segLen - 2;
      if (segDataLen >= 14 && !memcmp(seg, "Exif\0\0", 6)) {
        const uint8_t *tiff = seg + 6;
        const size_t tiffLen = segDataLen - 6;
        bool le = false;
        if (tiff[0] == 'I' && tiff[1] == 'I') le = true;
        else if (tiff[0] == 'M' && tiff[1] == 'M') le = false;
        else { pos += segLen; continue; }
        if (linuxExifU16(tiff + 2, le) != 42) { pos += segLen; continue; }
        const uint32_t ifdOff = linuxExifU32(tiff + 4, le);
        if (tiffLen >= 2 && ifdOff <= tiffLen - 2) {
          const uint16_t count = linuxExifU16(tiff + ifdOff, le);
          for (uint16_t i = 0; i < count; i++) {
            const size_t entOff = (size_t)ifdOff + 2 + (size_t)i * 12;
            if (entOff + 12 > tiffLen) break;
            const uint16_t tag = linuxExifU16(tiff + entOff, le);
            const uint16_t type = linuxExifU16(tiff + entOff + 2, le);
            const uint32_t cnt = linuxExifU32(tiff + entOff + 4, le);
            if (tag == 0x0112 && type == 3 && cnt == 1) {
              const uint16_t val = linuxExifU16(tiff + entOff + 8, le);
              return (val >= 1 && val <= 8) ? (int)val : 1;
            }
          }
        }
      }
    }
    pos += segLen;
  }
  return 1;
}

static void linuxApplyOrientation(std::vector<uint8_t> &px, int &w, int &h, int orient) {
  if (orient <= 1 || orient > 8 || w <= 0 || h <= 0) return;
  const int nw = (orient >= 5) ? h : w;
  const int nh = (orient >= 5) ? w : h;
  std::vector<uint8_t> dst((size_t)nw * nh * 4);
  for (int y = 0; y < h; y++) {
    for (int x = 0; x < w; x++) {
      int dx = x, dy = y;
      switch (orient) {
        case 2: dx = w - 1 - x; dy = y; break;
        case 3: dx = w - 1 - x; dy = h - 1 - y; break;
        case 4: dx = x;         dy = h - 1 - y; break;
        case 5: dx = y;         dy = x; break;
        case 6: dx = h - 1 - y; dy = x; break;
        case 7: dx = h - 1 - y; dy = w - 1 - x; break;
        case 8: dx = y;         dy = w - 1 - x; break;
        default: break;
      }
      memcpy(&dst[((size_t)dy * nw + dx) * 4], &px[((size_t)y * w + x) * 4], 4);
    }
  }
  px.swap(dst);
  w = nw;
  h = nh;
}

// ---- PNG decode (memory -> premultiplied RGBA) ----

struct LinuxPngMem {
  const uint8_t *data;
  size_t len;
  size_t pos;
};

static void linuxPngReadCb(png_structp png, png_bytep dst, png_size_t n) {
  auto *m = (LinuxPngMem *)png_get_io_ptr(png);
  if (!m || n > m->len - m->pos) png_error(png, "truncated png");
  memcpy(dst, m->data + m->pos, n);
  m->pos += n;
}

static bool linuxDecodePngImpl(
    const uint8_t *data, size_t len, std::vector<uint8_t> &out, std::vector<png_bytep> &rows,
    int &outW, int &outH) {
  png_structp png = png_create_read_struct(PNG_LIBPNG_VER_STRING, nullptr, nullptr, nullptr);
  if (!png) return false;
  png_infop info = png_create_info_struct(png);
  if (!info) { png_destroy_read_struct(&png, nullptr, nullptr); return false; }

  if (setjmp(png_jmpbuf(png))) {
    png_destroy_read_struct(&png, &info, nullptr);
    out.clear();
    return false;
  }

  LinuxPngMem mem = {data, len, 0};
  png_set_read_fn(png, &mem, linuxPngReadCb);
  png_read_info(png, info);

  const png_uint_32 w = png_get_image_width(png, info);
  const png_uint_32 h = png_get_image_height(png, info);
  const int colorType = png_get_color_type(png, info);
  const int bitDepth = png_get_bit_depth(png, info);

  if (!w || !h || w > LINUX_IMG_MAX_DIM || h > LINUX_IMG_MAX_DIM || (uint64_t)w * h > LINUX_IMG_MAX_PIXELS) {
    png_destroy_read_struct(&png, &info, nullptr);
    return false;
  }

  {
    png_charp name = nullptr;
    int how = 0;
    png_bytep icc = nullptr;
    png_uint_32 n = 0;
    if (png_get_iCCP(png, info, &name, &how, &icc, &n)) readProfile(theColours, icc, n);
  }
  if (bitDepth == 16) png_set_strip_16(png);
  if (colorType == PNG_COLOR_TYPE_PALETTE) png_set_palette_to_rgb(png);
  if (colorType == PNG_COLOR_TYPE_GRAY && bitDepth < 8) png_set_expand_gray_1_2_4_to_8(png);
  if (png_get_valid(png, info, PNG_INFO_tRNS)) png_set_tRNS_to_alpha(png);
  if (colorType == PNG_COLOR_TYPE_RGB || colorType == PNG_COLOR_TYPE_GRAY || colorType == PNG_COLOR_TYPE_PALETTE)
    png_set_filler(png, 0xFF, PNG_FILLER_AFTER);
  if (colorType == PNG_COLOR_TYPE_GRAY || colorType == PNG_COLOR_TYPE_GRAY_ALPHA)
    png_set_gray_to_rgb(png);
  png_read_update_info(png, info);

  out.resize((size_t)w * h * 4);
  rows.resize(h);
  for (png_uint_32 y = 0; y < h; y++) rows[y] = out.data() + (size_t)y * w * 4;
  png_read_image(png, rows.data());
  png_read_end(png, nullptr);
  png_destroy_read_struct(&png, &info, nullptr);

  outW = (int)w;
  outH = (int)h;
  return true;
}

static bool linuxDecodePng(const uint8_t *data, size_t len, std::vector<uint8_t> &out, int &outW, int &outH) {
  if (!data || len < 8 || png_sig_cmp(data, 0, 8) != 0) return false;
  std::vector<png_bytep> rows;
  if (!linuxDecodePngImpl(data, len, out, rows, outW, outH)) return false;

  // Premultiply RGB by alpha before any resampling.
  for (size_t i = 0; i < out.size(); i += 4) {
    const uint32_t a = out[i + 3];
    if (a == 0) {
      out[i] = out[i + 1] = out[i + 2] = 0;
    } else if (a < 255) {
      out[i + 0] = (uint8_t)((out[i + 0] * a + 127) / 255);
      out[i + 1] = (uint8_t)((out[i + 1] * a + 127) / 255);
      out[i + 2] = (uint8_t)((out[i + 2] * a + 127) / 255);
    }
  }
  return true;
}

// ---- JPEG decode (memory -> upright premultiplied RGBA) ----

struct LinuxJpegErr {
  jpeg_error_mgr pub;
  jmp_buf jb;
};

static void linuxJpegErrorExit(j_common_ptr cinfo) {
  auto *err = (LinuxJpegErr *)cinfo->err;
  longjmp(err->jb, 1);
}

static void linuxJpegOutputMessage(j_common_ptr) {}

static bool linuxDecodeJpegImpl(
    const uint8_t *data, size_t len, std::vector<uint8_t> &out, std::vector<uint8_t> &rowBuf,
    int &outW, int &outH) {
  jpeg_decompress_struct cinfo = {};
  LinuxJpegErr jerr = {};
  cinfo.err = jpeg_std_error(&jerr.pub);
  jerr.pub.error_exit = linuxJpegErrorExit;
  jerr.pub.output_message = linuxJpegOutputMessage;

  if (setjmp(jerr.jb)) {
    jpeg_destroy_decompress(&cinfo);
    out.clear();
    return false;
  }

  jpeg_create_decompress(&cinfo);
  jpeg_mem_src(&cinfo, data, (unsigned long)len);
  if (jpeg_read_header(&cinfo, TRUE) != JPEG_HEADER_OK) {
    jpeg_destroy_decompress(&cinfo);
    return false;
  }
  // Before anything is made room for: a small file can say that it is enormous.
  if (!cinfo.image_width || !cinfo.image_height || cinfo.image_width > LINUX_IMG_MAX_DIM || cinfo.image_height > LINUX_IMG_MAX_DIM ||
      (uint64_t)cinfo.image_width * cinfo.image_height > LINUX_IMG_MAX_PIXELS) {
    jpeg_destroy_decompress(&cinfo);
    return false;
  }
  // Colours for a press: made red, green and blue the plain way, as on Android, without the profile of the press. Adobe writes the ink turned round.
  const bool inks = cinfo.jpeg_color_space == JCS_CMYK || cinfo.jpeg_color_space == JCS_YCCK, turned = cinfo.saw_Adobe_marker;
  cinfo.out_color_space = inks ? JCS_CMYK : JCS_RGB;
  jpeg_start_decompress(&cinfo);

  const uint32_t w = cinfo.output_width;
  const uint32_t h = cinfo.output_height;
  if (!w || !h || w > LINUX_IMG_MAX_DIM || h > LINUX_IMG_MAX_DIM || (uint64_t)w * h > LINUX_IMG_MAX_PIXELS) {
    jpeg_destroy_decompress(&cinfo);
    return false;
  }

  out.resize((size_t)w * h * 4);
  rowBuf.resize((size_t)w * (inks ? 4 : 3));
  while (cinfo.output_scanline < h) {
    const uint32_t y = cinfo.output_scanline;
    JSAMPROW rowPtr = rowBuf.data();
    jpeg_read_scanlines(&cinfo, &rowPtr, 1);
    uint8_t *dst = out.data() + (size_t)y * w * 4;
    if (inks) {
      for (uint32_t x = 0; x < w; x++) {
        const uint8_t *q = &rowBuf[x * 4];
        const int k = turned ? q[3] : 255 - q[3];
        for (int c = 0; c < 3; c++) dst[x * 4 + c] = (uint8_t)(((turned ? q[c] : 255 - q[c]) * k + 127) / 255);
        dst[x * 4 + 3] = 255;
      }
      continue;
    }
    for (uint32_t x = 0; x < w; x++) {
      dst[x * 4 + 0] = rowBuf[x * 3 + 0];
      dst[x * 4 + 1] = rowBuf[x * 3 + 1];
      dst[x * 4 + 2] = rowBuf[x * 3 + 2];
      dst[x * 4 + 3] = 255;
    }
  }
  jpeg_finish_decompress(&cinfo);
  jpeg_destroy_decompress(&cinfo);

  outW = (int)w;
  outH = (int)h;
  return true;
}

static bool linuxDecodeJpeg(const uint8_t *data, size_t len, std::vector<uint8_t> &out, int &outW, int &outH) {
  if (!data || len < 3 || data[0] != 0xFF || data[1] != 0xD8) return false;
  const int orient = linuxJpegExifOrientation(data, len);
  std::vector<uint8_t> rowBuf;
  int iw = 0, ih = 0;
  if (!linuxDecodeJpegImpl(data, len, out, rowBuf, iw, ih)) return false;
  linuxApplyOrientation(out, iw, ih, orient);
  jpegProfile(theColours, data, len);
  outW = iw;
  outH = ih;
  return true;
}

// ---- BMP decode: what the app writes for its small pictures (24 bits), and the plain kinds others write ----

static bool linuxDecodeBmp(const uint8_t *d, size_t len, std::vector<uint8_t> &out, int &outW, int &outH) {
  if (!d || len < 54 || d[0] != 'B' || d[1] != 'M') return false;
  const auto u16 = [&](size_t i) { return (uint32_t)d[i] | (uint32_t)d[i + 1] << 8; };
  const auto u32 = [&](size_t i) { return u16(i) | u16(i + 2) << 16; };
  const uint64_t at = u32(10), head = u32(14);
  if (head < 40 || 14 + head > len) return false;
  const int64_t w = (int32_t)u32(18), hh = (int32_t)u32(22), h = hh < 0 ? -hh : hh; // from the bottom up, unless the height is below zero
  const uint32_t bits = u16(28), packed = u32(30);
  if (w <= 0 || h <= 0 || w > LINUX_IMG_MAX_DIM || h > LINUX_IMG_MAX_DIM || (uint64_t)(w * h) > LINUX_IMG_MAX_PIXELS) return false;
  if (bits != 1 && bits != 4 && bits != 8 && bits != 24 && bits != 32) return false;
  if (packed != 0 && !((packed == 3 || packed == 6) && bits == 32)) return false;
  int shift[4] = {16, 8, 0, -1}; // red, green, blue, cover
  if (packed) {
    const size_t masks = 54; // right after the 40 bytes, or inside a longer head
    const int n = packed == 6 || head >= 56 ? 4 : 3;
    if (masks + (size_t)n * 4 > len) return false;
    for (int c = 0; c < n; c++) {
      const uint32_t m = u32(masks + (size_t)c * 4);
      int s = 0;
      while (s < 32 && m != (255u << s)) s += 8;
      if (s > 24 && !(c == 3 && !m)) return false;
      shift[c] = m ? s : -1;
    }
  }
  const uint64_t row = ((uint64_t)w * bits + 31) / 32 * 4;
  if (at > len || row * (uint64_t)h > len - at) return false;
  uint64_t colours = 0;
  if (bits <= 8) {
    colours = u32(46) ? u32(46) : 1u << bits;
    if (colours > (1u << bits) || 14 + head + colours * 4 > len) return false;
  }
  const uint8_t *pal = d + 14 + head;
  out.assign((size_t)w * h * 4, 255);
  for (int64_t y = 0; y < h; y++) {
    const uint8_t *s = d + at + row * (uint64_t)(hh < 0 ? y : h - 1 - y);
    uint8_t *o = &out[(size_t)y * w * 4];
    for (int64_t x = 0; x < w; x++, o += 4) {
      if (bits <= 8) {
        const uint32_t i = s[(size_t)x * bits / 8] >> (8 - bits - (x * bits) % 8) & ((1u << bits) - 1);
        if (i < colours) { o[0] = pal[i * 4 + 2]; o[1] = pal[i * 4 + 1]; o[2] = pal[i * 4]; } else o[0] = o[1] = o[2] = 0;
      } else if (bits == 24) {
        o[0] = s[x * 3 + 2]; o[1] = s[x * 3 + 1]; o[2] = s[x * 3];
      } else {
        const uint32_t v = (uint32_t)s[x * 4] | (uint32_t)s[x * 4 + 1] << 8 | (uint32_t)s[x * 4 + 2] << 16 | (uint32_t)s[x * 4 + 3] << 24;
        const uint32_t a = shift[3] < 0 ? 255 : v >> shift[3] & 255;
        for (int c = 0; c < 3; c++) o[c] = (uint8_t)(((v >> shift[c] & 255) * a + 127) / 255);
        o[3] = (uint8_t)a;
      }
    }
  }
  outW = (int)w;
  outH = (int)h;
  return true;
}

// ---- Resampling (area box for downscale, bilinear for upscale) ----

static std::vector<uint8_t> linuxResampleRgba(
    const std::vector<uint8_t> &src, int sw, int sh,
    int fullDw, int fullDh, int cropX, int cropY, int cropW, int cropH) {
  if (sw == fullDw && sh == fullDh && cropX == 0 && cropY == 0 && cropW == fullDw && cropH == fullDh) {
    return src;
  }
  std::vector<uint8_t> dst((size_t)cropW * cropH * 4);
  const float sxScale = (float)sw / (float)fullDw;
  const float syScale = (float)sh / (float)fullDh;
  const bool boxX = sxScale > 1.f;
  const bool boxY = syScale > 1.f;

  for (int dy = 0; dy < cropH; dy++) {
    const int fy = dy + cropY;
    float y0, y1;
    if (boxY) {
      y0 = (float)fy * syScale;
      y1 = (float)(fy + 1) * syScale;
    } else {
      const float cy = ((float)fy + 0.5f) * syScale - 0.5f;
      y0 = cy;
      y1 = cy;
    }
    const int iy0 = std::clamp((int)floorf(y0), 0, sh - 1);
    const int iy1 = boxY ? std::clamp((int)ceilf(y1) - 1, iy0, sh - 1) : std::clamp(iy0 + 1, 0, sh - 1);

    for (int dx = 0; dx < cropW; dx++) {
      const int fx = dx + cropX;
      float x0, x1;
      if (boxX) {
        x0 = (float)fx * sxScale;
        x1 = (float)(fx + 1) * sxScale;
      } else {
        const float cx = ((float)fx + 0.5f) * sxScale - 0.5f;
        x0 = cx;
        x1 = cx;
      }
      const int ix0 = std::clamp((int)floorf(x0), 0, sw - 1);
      const int ix1 = boxX ? std::clamp((int)ceilf(x1) - 1, ix0, sw - 1) : std::clamp(ix0 + 1, 0, sw - 1);

      float acc[4] = {0, 0, 0, 0};
      float wsum = 0.f;

      if (boxX || boxY) {
        const float bx0 = boxX ? x0 : std::clamp(x0, 0.f, (float)(sw - 1));
        const float bx1 = boxX ? x1 : bx0 + 1.f;
        const float by0 = boxY ? y0 : std::clamp(y0, 0.f, (float)(sh - 1));
        const float by1 = boxY ? y1 : by0 + 1.f;
        for (int sy = iy0; sy <= iy1; sy++) {
          const float wy = boxY
              ? std::max(0.f, std::min(by1, (float)(sy + 1)) - std::max(by0, (float)sy))
              : (sy == iy0 ? (1.f - (std::clamp(y0, 0.f, (float)(sh - 1)) - (float)iy0))
                           : (std::clamp(y0, 0.f, (float)(sh - 1)) - (float)iy0));
          if (wy <= 0.f) continue;
          const uint8_t *row = &src[(size_t)sy * sw * 4];
          for (int sx = ix0; sx <= ix1; sx++) {
            const float wx = boxX
                ? std::max(0.f, std::min(bx1, (float)(sx + 1)) - std::max(bx0, (float)sx))
                : (sx == ix0 ? (1.f - (std::clamp(x0, 0.f, (float)(sw - 1)) - (float)ix0))
                             : (std::clamp(x0, 0.f, (float)(sw - 1)) - (float)ix0));
            const float w = wx * wy;
            if (w <= 0.f) continue;
            const uint8_t *p = &row[(size_t)sx * 4];
            acc[0] += p[0] * w;
            acc[1] += p[1] * w;
            acc[2] += p[2] * w;
            acc[3] += p[3] * w;
            wsum += w;
          }
        }
      } else {
        const float fxC = std::clamp(x0, 0.f, (float)(sw - 1));
        const float fyC = std::clamp(y0, 0.f, (float)(sh - 1));
        const float tx = fxC - (float)ix0;
        const float ty = fyC - (float)iy0;
        const uint8_t *p00 = &src[((size_t)iy0 * sw + ix0) * 4];
        const uint8_t *p10 = &src[((size_t)iy0 * sw + ix1) * 4];
        const uint8_t *p01 = &src[((size_t)iy1 * sw + ix0) * 4];
        const uint8_t *p11 = &src[((size_t)iy1 * sw + ix1) * 4];
        const float w00 = (1.f - tx) * (1.f - ty);
        const float w10 = tx * (1.f - ty);
        const float w01 = (1.f - tx) * ty;
        const float w11 = tx * ty;
        for (int c = 0; c < 4; c++) {
          acc[c] = p00[c] * w00 + p10[c] * w10 + p01[c] * w01 + p11[c] * w11;
        }
        wsum = 1.f;
      }

      uint8_t *o = &dst[((size_t)dy * cropW + dx) * 4];
      const float inv = wsum > 0.f ? 1.f / wsum : 0.f;
      for (int c = 0; c < 4; c++) {
        o[c] = (uint8_t)std::clamp((int)lroundf(acc[c] * inv), 0, 255);
      }
    }
  }
  return dst;
}

#include "more_images.h"

/// Decodes a PNG, JPEG, BMP, GIF, WebP, TIFF, HEIC or AVIF file into upright premultiplied RGBA.
/// how 0: longer side <= most; 1: exact most x most; 2: longer side == most; 3: shorter side == most.
static std::vector<uint8_t> linuxDecode(const std::string &path, int most, int how, int &outW, int &outH) {
  outW = outH = 0;
  if (path.empty() || most <= 0) return {};
  FILE *f = fopen(path.c_str(), "rb");
  if (!f) return {};
  if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return {}; }
  const long sz = ftell(f);
  if (sz <= 0 || sz > (128L << 20)) { fclose(f); return {}; }
  rewind(f);
  std::vector<uint8_t> raw((size_t)sz);
  if (fread(raw.data(), 1, raw.size(), f) != raw.size()) { fclose(f); return {}; }
  fclose(f);

  std::vector<uint8_t> px;
  int w = 0, h = 0;
  bool ok = false;
  theColours.on = false;
  if (raw.size() >= 8 && png_sig_cmp(raw.data(), 0, 8) == 0) {
    ok = linuxDecodePng(raw.data(), raw.size(), px, w, h);
  } else if (raw.size() >= 3 && raw[0] == 0xFF && raw[1] == 0xD8) {
    ok = linuxDecodeJpeg(raw.data(), raw.size(), px, w, h);
  } else {
    ok = linuxDecodeBmp(raw.data(), raw.size(), px, w, h) || linuxDecodeGif(raw.data(), raw.size(), px, w, h) || linuxDecodeWebp(raw.data(), raw.size(), px, w, h) ||
         linuxDecodeTiff(path, raw.data(), raw.size(), px, w, h) || linuxDecodeHeif(raw.data(), raw.size(), px, w, h);
  }
  if (!ok || w <= 0 || h <= 0 || px.size() < (size_t)w * h * 4) return {};

  int tw = w, th = h;
  if (how == 1) {
    tw = most;
    th = most;
  } else {
    float k = (how == 3)
        ? (float)most / (float)std::min(w, h)
        : (float)most / (float)std::max(w, h);
    if (how == 0) k = std::min(1.f, k);
    tw = std::max(1, (int)lroundf((float)w * k));
    th = std::max(1, (int)lroundf((float)h * k));
  }

  // Guard extreme aspect ratios when how == 3 (only the center square is used).
  int cropX = 0, cropY = 0, cropW = tw, cropH = th;
  if (how == 3 && std::max(tw, th) > 8 * most) {
    cropW = std::min(tw, most);
    cropH = std::min(th, most);
    cropX = (tw - cropW) / 2;
    cropY = (th - cropH) / 2;
  }

  if ((uint64_t)cropW * cropH > LINUX_IMG_MAX_PIXELS) return {};
  auto out = linuxResampleRgba(px, w, h, tw, th, cropX, cropY, cropW, cropH);
  toSrgb(theColours, out.data(), out.size());
  outW = cropW;
  outH = cropH;
  return out;
}

// ---- PNG & JPEG encode (premultiplied RGBA -> straight PNG/JPEG, atomic rename) ----

static bool linuxWritePngImpl(
    FILE *f, const uint8_t *rgba, UINT w, UINT h, UINT pitch,
    float res, const std::atomic<bool> *no, uint8_t *row) {
  png_structp png = png_create_write_struct(PNG_LIBPNG_VER_STRING, nullptr, nullptr, nullptr);
  if (!png) return false;
  png_infop info = png_create_info_struct(png);
  if (!info) { png_destroy_write_struct(&png, nullptr); return false; }

  if (setjmp(png_jmpbuf(png))) {
    png_destroy_write_struct(&png, &info);
    return false;
  }

  png_init_io(png, f);
  png_set_IHDR(png, info, w, h, 8, PNG_COLOR_TYPE_RGBA, PNG_INTERLACE_NONE,
               PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
  if (res > 0.f) {
    const png_uint_32 ppm = (png_uint_32)std::max(1l, lroundf(res / 0.0254f));
    png_set_pHYs(png, info, ppm, ppm, PNG_RESOLUTION_METER);
  }
  png_write_info(png, info);

  for (UINT y = 0; y < h; y++) {
    if (no && *no) {
      png_destroy_write_struct(&png, &info);
      return false;
    }
    const uint8_t *src = rgba + (size_t)y * pitch;
    for (UINT x = 0; x < w; x++) {
      const uint8_t a = src[x * 4 + 3];
      if (a == 0) {
        row[x * 4 + 0] = row[x * 4 + 1] = row[x * 4 + 2] = 0;
        row[x * 4 + 3] = 0;
      } else if (a == 255) {
        row[x * 4 + 0] = src[x * 4 + 0];
        row[x * 4 + 1] = src[x * 4 + 1];
        row[x * 4 + 2] = src[x * 4 + 2];
        row[x * 4 + 3] = 255;
      } else {
        const float al = a / 255.f;
        row[x * 4 + 0] = (uint8_t)std::min(255.f, src[x * 4 + 0] / al + 0.5f);
        row[x * 4 + 1] = (uint8_t)std::min(255.f, src[x * 4 + 1] / al + 0.5f);
        row[x * 4 + 2] = (uint8_t)std::min(255.f, src[x * 4 + 2] / al + 0.5f);
        row[x * 4 + 3] = a;
      }
    }
    png_write_row(png, row);
  }

  png_write_end(png, nullptr);
  png_destroy_write_struct(&png, &info);
  return true;
}

/// Closes a file that was written, once the disk has it: a computer that loses its power then has the whole picture, or what was there before.
static bool linuxClose(FILE *f, bool good) {
  good = good && fflush(f) == 0 && !ferror(f);
  if (good && fsync(fileno(f)) != 0 && errno != EINVAL && errno != ENOTSUP) good = false; // some places can not promise it
  return fclose(f) == 0 && good;
}

static bool linuxWritePng(
    const std::string &part, const uint8_t *rgba, UINT w, UINT h, UINT pitch,
    float res, const std::atomic<bool> *no) {
  FILE *f = fopen(part.c_str(), "wb");
  if (!f) return false;
  std::vector<uint8_t> row((size_t)w * 4);
  const bool wrote = linuxWritePngImpl(f, rgba, w, h, pitch, res, no, row.data());
  return linuxClose(f, wrote);
}

static bool linuxWriteJpegImpl(
    FILE *f, const uint8_t *rgba, UINT w, UINT h, UINT pitch,
    float res, float quality, const std::atomic<bool> *no, uint8_t *row) {
  jpeg_compress_struct cinfo = {};
  LinuxJpegErr jerr = {};
  cinfo.err = jpeg_std_error(&jerr.pub);
  jerr.pub.error_exit = linuxJpegErrorExit;
  jerr.pub.output_message = linuxJpegOutputMessage;

  if (setjmp(jerr.jb)) {
    jpeg_destroy_compress(&cinfo);
    return false;
  }

  jpeg_create_compress(&cinfo);
  jpeg_stdio_dest(&cinfo, f);
  cinfo.image_width = w;
  cinfo.image_height = h;
  cinfo.input_components = 3;
  cinfo.in_color_space = JCS_RGB;
  jpeg_set_defaults(&cinfo);
  if (res > 0.f) {
    cinfo.density_unit = 1; // dots/inch
    const UINT16 dpi16 = (UINT16)std::clamp((int)lroundf(res), 1, 65535);
    cinfo.X_density = dpi16;
    cinfo.Y_density = dpi16;
  }
  const int q = std::clamp((int)lroundf(quality * 100.f), 1, 100);
  jpeg_set_quality(&cinfo, q, TRUE);
  jpeg_start_compress(&cinfo, TRUE);

  for (UINT y = 0; y < h; y++) {
    if (no && *no) {
      jpeg_destroy_compress(&cinfo);
      return false;
    }
    const uint8_t *src = rgba + (size_t)y * pitch;
    for (UINT x = 0; x < w; x++) {
      const uint8_t a = src[x * 4 + 3];
      if (a == 0) {
        row[x * 3 + 0] = row[x * 3 + 1] = row[x * 3 + 2] = 0;
      } else if (a == 255) {
        row[x * 3 + 0] = src[x * 4 + 0];
        row[x * 3 + 1] = src[x * 4 + 1];
        row[x * 3 + 2] = src[x * 4 + 2];
      } else {
        const float al = a / 255.f;
        row[x * 3 + 0] = (uint8_t)std::min(255.f, src[x * 4 + 0] / al + 0.5f);
        row[x * 3 + 1] = (uint8_t)std::min(255.f, src[x * 4 + 1] / al + 0.5f);
        row[x * 3 + 2] = (uint8_t)std::min(255.f, src[x * 4 + 2] / al + 0.5f);
      }
    }
    JSAMPROW rp = row;
    jpeg_write_scanlines(&cinfo, &rp, 1);
  }

  jpeg_finish_compress(&cinfo);
  jpeg_destroy_compress(&cinfo);
  return true;
}

static bool linuxWriteJpeg(
    const std::string &part, const uint8_t *rgba, UINT w, UINT h, UINT pitch,
    float res, float quality, const std::atomic<bool> *no) {
  FILE *f = fopen(part.c_str(), "wb");
  if (!f) return false;
  std::vector<uint8_t> row((size_t)w * 3);
  const bool wrote = linuxWriteJpegImpl(f, rgba, w, h, pitch, res, quality, no, row.data());
  return linuxClose(f, wrote);
}

static bool linuxWriteImage(
    const std::string &path, const uint8_t *rgba, UINT w, UINT h, UINT pitch,
    float res, float quality, const std::atomic<bool> *no = nullptr) {
  if (path.empty() || !rgba || !w || !h) return false;
  const std::string part = path + ".new";
  bool ok = (quality > 0.f)
      ? linuxWriteJpeg(part, rgba, w, h, pitch, res, quality, no)
      : linuxWritePng(part, rgba, w, h, pitch, res, no);
  if (ok && no && *no) ok = false;
  if (ok) {
    if (rename(part.c_str(), path.c_str()) != 0) ok = false;
  }
  if (!ok) {
    if (!no || !*no) logf("picture %ux%u not written to %s", w, h, path.c_str());
    unlink(part.c_str());
  }
  return ok;
}

#ifndef NO_GRAPHICS // tests.cpp has none
static bool linuxReadback(ID3D11Texture2D *from, UINT w, UINT h, std::vector<uint8_t> &out) {
  if (!from || !w || !h || !D || !C) return false;
  ID3D11Texture2D *t = nullptr;
  if (from->d.Usage == D3D11_USAGE_STAGING) {
    t = from;
    t->AddRef();
  } else {
    D3D11_TEXTURE2D_DESC d = {w, h, 1, 1, DXGI_FORMAT_R8G8B8A8_UNORM, {1, 0}, D3D11_USAGE_STAGING, 0, D3D11_CPU_ACCESS_READ, 0};
    if (FAILED(D->CreateTexture2D(&d, nullptr, &t)) || !t) return false;
    C->CopyResource(t, from);
  }
  D3D11_MAPPED_SUBRESOURCE mp = {};
  if (FAILED(C->Map(t, 0, D3D11_MAP_READ, 0, &mp)) || !mp.pData) {
    SAFE(t);
    return false;
  }
  out.resize((size_t)w * h * 4);
  for (UINT y = 0; y < h; y++) {
    memcpy(&out[(size_t)y * w * 4], (const uint8_t *)mp.pData + (size_t)y * mp.RowPitch, (size_t)w * 4);
  }
  C->Unmap(t, 0);
  SAFE(t);
  return true;
}

/// Saves a finished picture (premultiplied GPU texture -> straight colour PNG/JPG).
static int savePng(const std::string &path, ID3D11Texture2D *from, UINT w, UINT h, float res, float quality) {
  std::vector<uint8_t> px;
  if (!linuxReadback(from, w, h, px)) return 0;
  return linuxWriteImage(path, px.data(), w, h, w * 4, res, quality) ? 1 : 0;
}

// ---- Async background export (matches win/to_file.h & android/app.h) ----

static struct {
  std::thread t;
  bool active = false;
  std::atomic<int> how{0};   // 0: running, 1: written, 2: failed
  std::atomic<bool> no{false};
} linuxOutNow;

static void fileStop() {
  if (!linuxOutNow.active) return;
  linuxOutNow.no = true;
  if (linuxOutNow.t.joinable()) linuxOutNow.t.join();
  linuxOutNow.active = false;
}

static int32_t fileOut(const std::string &path, ID3D11Texture2D *from, UINT w, UINT h, float res, float quality) {
  fileStop();
  std::vector<uint8_t> px;
  if (!linuxReadback(from, w, h, px)) return 0;
  linuxOutNow.how = 0;
  linuxOutNow.no = false;
  linuxOutNow.active = true;
  static bool once = false;
  if (!once) {
    once = true;
    atexit([] {
      linuxOutNow.no = true;
      if (linuxOutNow.t.joinable()) linuxOutNow.t.join();
    });
  }
  linuxOutNow.t = std::thread([path, px = std::move(px), w, h, res, quality]() {
    const bool ok = linuxWriteImage(path, px.data(), w, h, w * 4, res, quality, &linuxOutNow.no);
    linuxOutNow.how = ok ? 1 : 2;
  });
  return 101;
}

static int32_t fileOn() {
  if (!linuxOutNow.active) return -1;
  const int q = linuxOutNow.how.load();
  if (q == 0) return 101;
  fileStop();
  return q == 1 ? 1 : 0;
}

// ---- Shared host image entry points ----

static int32_t picture(const uint8_t *p, size_t n, float most, ID3D11ShaderResourceView *&v, float *o) {
  SAFE(v);
  if (!n) return 0;
  int w = 0, h = 0;
  auto b = linuxDecode(wide(p, n), (int)most, 0, w, h);
  if (b.empty()) return 0;
  D3D11_TEXTURE2D_DESC d = {(UINT)w, (UINT)h, 0, 1, DXGI_FORMAT_R8G8B8A8_UNORM, {1, 0}, 0, D3D11_BIND_SHADER_RESOURCE, 0, D3D11_RESOURCE_MISC_GENERATE_MIPS};
  ID3D11Texture2D *t = nullptr;
  if (FAILED(D->CreateTexture2D(&d, nullptr, &t)) || !t) return 0;
  C->UpdateSubresource(t, 0, nullptr, b.data(), (UINT)w * 4, 0);
  D->CreateShaderResourceView(t, nullptr, &v);
  SAFE(t);
  if (!v) return 0;
  C->GenerateMips(v);
  o[0] = (float)w;
  o[1] = (float)h;
  return 1;
}

API int32_t ds_texture(const uint8_t *p, size_t n) {
  if (!n) { weave(); return 1; }
  int w = 0, h = 0;
  auto b = linuxDecode(wide(p, n), 1024, 1, w, h);
  if (b.empty()) return 0;
  // Paper texture expects straight colour, not premultiplied (matches Android/iPad).
  for (size_t k = 0; k < b.size(); k += 4) {
    const int a = b[k + 3];
    if (a && a < 255) {
      for (size_t j = 0; j < 3; j++) b[k + j] = (uint8_t)std::min(255, b[k + j] * 255 / a);
    }
  }
  grain(b.data(), 1024);
  return 1;
}

API int32_t ds_grey(const uint8_t *p, size_t n, uint32_t most, uint8_t *o, size_t m, float *z, size_t k) {
  if (k < 2 || most < 8 || most > 4096) return 0;
  int w = 0, h = 0;
  auto b = linuxDecode(wide(p, n), (int)most, 0, w, h);
  if (b.empty() || (size_t)w * h > m) return 0;
  for (size_t i = 0; i < (size_t)w * h; i++) {
    const uint8_t *c = &b[i * 4];
    const uint8_t bgra[4] = {c[2], c[1], c[0], c[3]};
    o[i] = greyOf(bgra);
  }
  z[0] = (float)w;
  z[1] = (float)h;
  return 1;
}

API int32_t ds_image(uint32_t kind, const uint8_t *p, size_t n, uint8_t *o, size_t m) {
  const int z = 512;
  if (m < (size_t)z * z) return 0;
  int w = 0, h = 0;
  auto b = linuxDecode(wide(p, n), z, kind ? 3 : 2, w, h);
  if (b.empty()) return 0;
  const int ox = (w - z) / 2;
  const int oy = (h - z) / 2;
  for (int y = 0; y < z; y++) {
    for (int x = 0; x < z; x++) {
      const int sx = x + ox;
      const int sy = y + oy;
      if (sx >= 0 && sy >= 0 && sx < w && sy < h) {
        const uint8_t *c = &b[((size_t)sy * w + sx) * 4];
        const uint8_t bgra[4] = {c[2], c[1], c[0], c[3]};
        o[(size_t)y * z + x] = greyOf(bgra);
      } else {
        o[(size_t)y * z + x] = 255;
      }
    }
  }
  return 1;
}
#endif
