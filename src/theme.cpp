// Temalar: siyah, beyaz, takim rengi, sivi cam. Yazi ve vurgu rengi zemine gore secilir ki her takimda okunsun.
#include "ui.h"

// Kulubun ana rengi ve ikinci rengi. Listede olmayan takimin rengi logosundan cikarilir.
static const struct { int id; DWORD main, second; } CLUBS[] = {
    { 432, 0xA90432, 0xFDB912 }, { 436, 0x122A6B, 0xFFED00 }, { 1895, 0x0C0C0C, 0xFFFFFF }, { 997, 0x7A1230, 0x7CC8F2 }, { 7914, 0xF26522, 0x0E2240 }, { 789, 0xFFC72C, 0xB5121B }, { 11429, 0xC8102E, 0xFFFFFF }, { 7648, 0x00843D, 0xFFFFFF }, { 9078, 0xF07D00, 0x00843D }, { 7656, 0x00803C, 0x7CC8F2 }, { 996, 0xC8102E, 0x101010 },
    { 6870, 0x1B2A5C, 0xFFFFFF }, { 995, 0x007A3D, 0x101010 }, { 20070, 0xC8102E, 0x101010 }, { 20729, 0x5B2C83, 0xFFD100 }, { 19267, 0x1456A6, 0xFFFFFF }, { 132335, 0x00803C, 0xFFFFFF }, { 132334, 0xC8102E, 0x101010 },
    { 86, 0xF4F4F6, 0x9A7400 }, { 83, 0xA50044, 0xEDBB00 }, { 1068, 0xCB3524, 0xFFFFFF }, { 359, 0xDB0007, 0xFFFFFF }, { 382, 0x6CABDD, 0x1C2C5B }, { 364, 0xC8102E, 0xF6EB61 }, { 360, 0xDA291C, 0xFBE122 }, { 363, 0x034694, 0xF0C24B }, { 367, 0x132257, 0xFFFFFF }, { 132, 0xDC052D, 0xFFFFFF }, { 124, 0xFDE100, 0x101010 }, { 160, 0x004170, 0xFFFFFF },
    { 111, 0x0C0C0C, 0xFFFFFF }, { 110, 0x0068A8, 0xFFFFFF }, { 103, 0xC8102E, 0xFFFFFF }, { 114, 0x12A0D7, 0xFFFFFF }, { 104, 0x8E1F2F, 0xF0BC42 } };
const wchar_t* const THEME_NAMES[THEME_COUNT] = { L"Siyah", L"Beyaz", L"Takım rengi", L"Sıvı Cam" };
static Palette team = { 0x000000, 0xFFFFFF, 0xFFC93C };

static float lin(DWORD c, int s) { float v = float(c >> s & 255) / 255; return v <= .04045f ? v / 12.92f : std::pow((v + .055f) / 1.055f, 2.4f); }
static float light(DWORD c) { return .2126f * lin(c, 16) + .7152f * lin(c, 8) + .0722f * lin(c, 0); }
float contrast(DWORD a, DWORD b) { float x = light(a), y = light(b); if (x < y) std::swap(x, y); return (x + .05f) / (y + .05f); }
static DWORD darker(DWORD c, float f) { return DWORD(float(c >> 16 & 255) * f) << 16 | DWORD(float(c >> 8 & 255) * f) << 8 | DWORD(float(c & 255) * f); }
static Palette make(DWORD main, DWORD second) {
    Palette p; p.ground = main; p.ink = light(main) > .33f ? 0x111114 : 0xFFFFFF; // acik zeminde siyah yazi
    if (p.ink == 0xFFFFFF) for (int i = 0; i < 12 && contrast(p.ground, p.ink) < 5.6f; ++i) p.ground = darker(p.ground, .94f); // soluk yazilar da okunsun diye biraz koyulur
    p.accent = contrast(second, p.ground) >= 3 ? second : contrast(0xFFC93C, p.ground) >= 3 ? 0xFFC93C : p.ink; return p;
}
void teamPalette() {
    for (auto& c : CLUBS) if (c.id == cfg.team) { team = make(c.main, c.second); return; }
    team = { 0x000000, 0xFFFFFF, 0xFFC93C }; wstring f = cfg.team ? logoFile(teamLogo(cfg.team)) : L""; if (f.empty() || GetFileAttributesW(f.c_str()) == INVALID_FILE_ATTRIBUTES) return;
    Bitmap src(f.c_str()), b(ART_PX, ART_PX, PixelFormat32bppARGB); if (src.GetLastStatus() != Ok) return;
    { Graphics q(&b); q.Clear(Color(0, 0, 0, 0)); q.SetInterpolationMode(InterpolationModeHighQualityBicubic); q.DrawImage(&src, Rect(0, 0, ART_PX, ART_PX)); }
    if (DWORD c = mainColor(&b)) team = make(c, 0xFFFFFF);
}
Palette palette() { return cfg.theme == THEME_TEAM ? team : cfg.theme == THEME_WHITE ? Palette{ 0xF5F5F7, 0x111114, 0xB05F00 } : cfg.theme == THEME_GLASS ? Palette{ 0x1C1C1E, 0xFFFFFF, 0xFFD54A } : Palette{ 0x000000, 0xFFFFFF, 0xFFC93C }; }
