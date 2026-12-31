// Letters beyond the 95 plain ones, on every system: drawn when the app first needs them, in the lower half of the picture of letters.
// Each system has, before this is included: letterOf() draws one, letterIn() puts it in that picture, wherever it is by then.
#pragma once
/// One letter: `w` x `h` dots in `px`, as high as the plain ones of lettering f and on the same line, with two dots of room at its left. False: no font here has it.
static bool letterOf(uint32_t c, int f, std::vector<uint8_t> &px, int &w, int &h, float &adv);
static void letterIn(int x, int y, int w, int h, const uint8_t *px);
struct Letter { uint32_t c; int f; DsGlyph g; };
static std::vector<Letter> letters_;
static int letX = 2, letY = AT + 2, letH = 0;
static float letDpi = 0;
static void lettersGone() { letters_.clear(); letX = 2; letY = AT + 2; letH = 0; }
/// False when there is no room left.
static bool letterPlace(uint32_t c, int f, DsGlyph &g) {
  std::vector<uint8_t> px; int w = 0, h = 0; float adv = 0; g = DsGlyph{};
  if (!letterOf(c, f, px, w, h, adv) || w < 1 || h < 1 || w > (int)AT / 2 || h > (int)AT / 2 || px.size() < (size_t)w * h) { g.adv = adv > 0 ? adv : glyphs[f * 95 + 31].adv; return true; }
  if (letX + w + 2 > (int)AT) { letX = 2; letY += letH + 3; letH = 0; }
  if (letY + h + 2 > (int)ATH) return false;
  letterIn(letX, letY, w, h, px.data());
  g = {(float)letX / AT, (float)letY / ATH, (float)(letX + w) / AT, (float)(letY + h) / ATH, (float)w, (float)h, -2, 0, adv};
  letX += w + 2; letH = std::max(letH, h); return true;
}
/// The picture of letters was made anew: those that were there come back in the same places, unless the lettering has another size now.
static void lettersAgain() {
  auto was = std::move(letters_); lettersGone(); const bool same = letDpi == dpi; letDpi = dpi; if (!same) return;
  for (auto &q : was) if (letterPlace(q.c, q.f, q.g)) letters_.push_back(q);
}
extern "C" int32_t ds_letter(uint32_t c, uint32_t f, DsGlyph *g, size_t n) {
  if (!n) return 1;
  if (f >= (uint32_t)FONTS) { *g = DsGlyph{}; return 1; }
  for (auto &q : letters_) if (q.c == c && q.f == (int)f) { *g = q.g; return 1; }
  Letter q = {c, (int)f, {}}; if (!letterPlace(c, (int)f, q.g)) { lettersGone(); return 0; }
  letters_.push_back(q); *g = q.g; return 1;
}
