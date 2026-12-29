// Diller: yazilar kodda Turkce durur, digerleri words.inc tablosundan bulunur. Tabloda olmayan yazi oldugu gibi, eksik ceviri Ingilizce gorunur.
#include "app.h"

static const struct { const wchar_t* tr; const wchar_t* to[8]; } WORDS[] = {
#include "words.inc"
};
static int system_() {
    switch (PRIMARYLANGID(GetUserDefaultUILanguage())) { case LANG_TURKISH: return LNG_TR; case LANG_GERMAN: return LNG_DE; case LANG_FRENCH: return LNG_FR; case LANG_SPANISH: return LNG_ES; case LANG_ITALIAN: return LNG_IT; case LANG_PORTUGUESE: return LNG_PT; case LANG_RUSSIAN: return LNG_RU; case LANG_AZERI: return LNG_AZ; default: return LNG_EN; }
}
int lang() { static const int w = system_(); return cfg.lang ? cfg.lang : w; }
const wchar_t* tr(const wchar_t* s) { int l = lang(); if (l == LNG_TR) return s; for (auto& w : WORDS) if (*w.tr == *s && !wcscmp(w.tr, s)) return w.to[l - LNG_EN] ? w.to[l - LNG_EN] : w.to[0]; return s; }
const wchar_t* langCode() { static const wchar_t* const C[] = { L"en", L"tr", L"en", L"de", L"fr", L"es", L"it", L"pt", L"ru", L"en" }; return C[lang()]; } // sehir arama servisinin bildigi diller
wchar_t thousands() { int l = lang(); return l == LNG_EN ? L',' : l == LNG_FR || l == LNG_RU ? L'\u00a0' : L'.'; }
wchar_t decimal() { return lang() == LNG_EN ? L'.' : L','; }
