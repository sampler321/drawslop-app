// Which font of Windows has letters that another one lacks: DirectWrite knows, for every script. Only the file is asked for, the app reads it itself.
#pragma once
#include <dwrite_2.h>
/// The words DirectWrite is asked about. It lives as long as the question.
struct WordsFor : IDWriteTextAnalysisSource {
  std::wstring s; wchar_t lang[LOCALE_NAME_MAX_LENGTH] = L"en-us";
  HRESULT STDMETHODCALLTYPE QueryInterface(REFIID r, void **o) override { if (r == __uuidof(IUnknown) || r == __uuidof(IDWriteTextAnalysisSource)) { *o = this; return S_OK; } *o = nullptr; return E_NOINTERFACE; }
  ULONG STDMETHODCALLTYPE AddRef() override { return 2; }
  ULONG STDMETHODCALLTYPE Release() override { return 1; }
  HRESULT STDMETHODCALLTYPE GetTextAtPosition(UINT32 at, const WCHAR **t, UINT32 *n) override { const bool in = at < s.size(); *t = in ? s.data() + at : nullptr; *n = in ? (UINT32)s.size() - at : 0; return S_OK; }
  HRESULT STDMETHODCALLTYPE GetTextBeforePosition(UINT32 at, const WCHAR **t, UINT32 *n) override { const bool in = at > 0 && at <= s.size(); *t = in ? s.data() : nullptr; *n = in ? at : 0; return S_OK; }
  DWRITE_READING_DIRECTION STDMETHODCALLTYPE GetParagraphReadingDirection() override { return DWRITE_READING_DIRECTION_LEFT_TO_RIGHT; }
  HRESULT STDMETHODCALLTYPE GetLocaleName(UINT32 at, UINT32 *n, const WCHAR **l) override { *n = at < s.size() ? (UINT32)s.size() - at : 0; *l = lang; return S_OK; }
  HRESULT STDMETHODCALLTYPE GetNumberSubstitution(UINT32 at, UINT32 *n, IDWriteNumberSubstitution **q) override { *n = at < s.size() ? (UINT32)s.size() - at : 0; *q = nullptr; return S_OK; }
};
API int64_t ds_font_for(const uint8_t *, size_t, uint32_t, uint32_t weight, uint32_t slant, const uint8_t *p, size_t n, uint8_t *o, size_t m) {
  static IDWriteFontFallback *all; static IDWriteFontCollection *fonts; static bool asked;
  if (!asked) {
    asked = true;
    // Taken by hand, so that the app starts also where it is not there.
    HMODULE lib = LoadLibraryExW(L"dwrite.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    auto make = lib ? (HRESULT(WINAPI *)(DWRITE_FACTORY_TYPE, REFIID, IUnknown **))(void *)GetProcAddress(lib, "DWriteCreateFactory") : nullptr;
    IDWriteFactory2 *f = nullptr;
    if (make && SUCCEEDED(make(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory2), (IUnknown **)&f)) && f) {
      if (FAILED(f->GetSystemFontFallback(&all))) all = nullptr;
      if (FAILED(f->GetSystemFontCollection(&fonts, FALSE))) fonts = nullptr;
      SAFE(f);
    }
  }
  WordsFor w; w.s = wide(p, n);
  if (!all || !fonts || w.s.empty()) return 0;
  GetUserDefaultLocaleName(w.lang, LOCALE_NAME_MAX_LENGTH);
  UINT32 len = 0; float scale = 1; IDWriteFont *font = nullptr; IDWriteFontFace *face = nullptr; int64_t r = 0;
  if (SUCCEEDED(all->MapCharacters(&w, 0, (UINT32)w.s.size(), fonts, L"Segoe UI", (DWRITE_FONT_WEIGHT)std::clamp(weight, 1u, 999u), slant ? DWRITE_FONT_STYLE_ITALIC : DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, &len, &font, &scale)) && font && SUCCEEDED(font->CreateFontFace(&face)) && face) {
    UINT32 files = 1; IDWriteFontFile *file = nullptr;
    if (SUCCEEDED(face->GetFiles(&files, &file)) && file) {
      const void *key = nullptr; UINT32 size = 0, chars = 0; IDWriteFontFileLoader *load = nullptr; IDWriteLocalFontFileLoader *local = nullptr;
      if (SUCCEEDED(file->GetReferenceKey(&key, &size)) && SUCCEEDED(file->GetLoader(&load)) && load && SUCCEEDED(load->QueryInterface(__uuidof(IDWriteLocalFontFileLoader), (void **)&local)) && local && SUCCEEDED(local->GetFilePathLengthFromKey(key, size, &chars))) {
        std::wstring path(chars + 1, 0);
        if (SUCCEEDED(local->GetFilePathFromKey(key, size, &path[0], chars + 1))) { path.resize(chars); r = narrow((std::to_wstring(face->GetIndex()) + L"\n" + path).c_str(), o, m); }
      }
      SAFE(local); SAFE(load);
    }
    SAFE(file);
  }
  SAFE(face); SAFE(font);
  return r;
}
