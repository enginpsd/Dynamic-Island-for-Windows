// Cizim: GDI+ ile bellekteki kucuk bir resme. Ekran karti baglami acilmaz; RAM'i dusuk tutan asil secim bu.
#include "ui.h"
#include <cmath>
#include <map>
#include <set>
#include <algorithm>

static ULONG_PTR token;
// Yazi tipi programin icinde: Inter (SIL OFL). Buyuk yazilar icin Display kesimi. Inter'de olmayan harflerde Segoe UI kullanilir.
static FontFamily *fRegular, *fSemi, *inter[3]; static bool semiIsBold; static PrivateFontCollection* fonts;
struct Face { FontFamily* f; int style; };
static bool latin(const wstring& s) { for (wchar_t c : s) if (!((c >= 0x20 && c < 0x250) || c == 0x259 || (c >= 0x400 && c < 0x460) || (c >= 0x2010 && c < 0x2028) || c == 0x20AC || c == 0x20BA || c == 0x2212)) return false; return true; }
static Face face(const wstring& s, float size, bool bold) {
    int i = !bold ? 0 : size >= 24 ? 2 : 1; if (inter[i] && latin(s)) return { inter[i], FontStyleRegular };
    return { bold ? fSemi : fRegular, bold && semiIsBold ? FontStyleBold : FontStyleRegular };
}
struct Pic { Bitmap* bmp; bool list; };
static std::map<std::pair<wstring, int>, Pic> pics; static std::set<wstring> misses;
static Graphics* g; static float S, A; // tuval, olcek, saydamlik
std::vector<Hit> hits;

void drawInit() {
    GdiplusStartupInput in; GdiplusStartup(&token, &in, nullptr);
    fRegular = new FontFamily(L"Segoe UI"); if (!fRegular->IsAvailable()) { delete fRegular; fRegular = FontFamily::GenericSansSerif()->Clone(); }
    fSemi = new FontFamily(L"Segoe UI Semibold"); semiIsBold = !fSemi->IsAvailable(); if (semiIsBold) { delete fSemi; fSemi = fRegular->Clone(); }
    static const wchar_t* NAME[] = { L"Island Text", L"Island Semi", L"Island Display" }; fonts = new PrivateFontCollection;
    for (int i = 0; i < 3; ++i) { HRSRC r = FindResourceW(nullptr, MAKEINTRESOURCEW(10 + i), RT_RCDATA); HGLOBAL h = r ? LoadResource(nullptr, r) : nullptr; if (h) fonts->AddMemoryFont(LockResource(h), int(SizeofResource(nullptr, r))); }
    for (int i = 0; i < 3; ++i) { inter[i] = new FontFamily(NAME[i], fonts); if (!inter[i]->IsAvailable()) { delete inter[i]; inter[i] = nullptr; } }
}
static void drop(bool all) { for (auto i = pics.begin(); i != pics.end();) if (all || i->second.list) { delete i->second.bmp; i = pics.erase(i); } else ++i; }
void freeListLogos() { drop(false); }
void dropLogoMisses() { misses.clear(); }
void drawEnd() { drop(true); for (auto*& f : inter) { delete f; f = nullptr; } delete fonts; delete fRegular; delete fSemi; GdiplusShutdown(token); }

static Color col(DWORD rgb, float a = 1) { return Color(BYTE(255 * std::clamp(a * A, 0.f, 1.f)), BYTE(rgb >> 16), BYTE(rgb >> 8), BYTE(rgb)); }
static DWORD INK = 0xFFFFFF; static Palette pal; // temanin yazi rengi; her tuvalde yenilenir
static bool pale() { return pal.pale(); }
static DWORD over() { return pale() ? 0xFFFFFF : 0x111111; } // yazi renginde dolu dugmenin ustu
static float text(wstring s, float x, float y, float w, float h, float size, bool bold, Color c, int align = 0, bool measure = false) {
    Face fc = face(s, size, bold); FontFamily* ff = fc.f; int st = fc.style; Font f(ff, size, st, UnitPixel);
    StringFormat sf(StringFormat::GenericTypographic()); sf.SetFormatFlags(StringFormatFlagsNoWrap | StringFormatFlagsMeasureTrailingSpaces); sf.SetTrimming(StringTrimmingEllipsisCharacter);
    sf.SetAlignment(align == 0 ? StringAlignmentNear : align == 1 ? StringAlignmentCenter : StringAlignmentFar); sf.SetLineAlignment(StringAlignmentCenter);
    auto wide = [&] { RectF r; g->MeasureString(s.c_str(), -1, &f, PointF(0, 0), &sf, &r); return r.Width; };
    if (measure) return wide();
    if (size * .45f * float(s.size()) > w * .7f && wide() > w) { wstring k = s, full = s; (void)full; do { k.pop_back(); while (!k.empty() && k.back() == L' ') k.pop_back(); s = k + L"…"; } while (!k.empty() && wide() > w);
#ifdef ISLAND_TEST
        fprintf(stderr, "SIGMADI %ls\n", full.c_str()); fflush(stderr);
#endif
    } // sigmayan yazi uc noktayla biter
    // Yazi, harflerin dis cizgisinden boyanir: GDI+'in kaba yazi yumusatmasindan daha puruzsuz. Taban cizgisi tam piksele oturur.
    float em = ff->GetEmHeight(st), line = size * ff->GetLineSpacing(st) / em, base = (y + (h - line) / 2 + size * ff->GetCellAscent(st) / em) * S;
    float top = std::floor(base + .5f) / S - size * ff->GetCellAscent(st) / em; sf.SetLineAlignment(StringAlignmentNear); sf.SetFormatFlags(sf.GetFormatFlags() | StringFormatFlagsNoClip);
    GraphicsPath p(FillModeWinding); p.AddString(s.c_str(), -1, ff, st, size, RectF(align == 0 ? x : align == 1 ? x - 6 : x - 12, top, w + 12, line + 2), &sf); /* sigdirma yukarida yapildi, burada pay birakilir */ SolidBrush b(c); g->FillPath(&b, &p); return 0;
}
static void roundPath(GraphicsPath& p, float x, float y, float w, float h, float r) {
    r = std::min(r, std::min(w, h) / 2); float d = 2 * r;
    p.AddArc(x, y, d, d, 180, 90); p.AddArc(x + w - d, y, d, d, 270, 90); p.AddArc(x + w - d, y + h - d, d, d, 0, 90); p.AddArc(x, y + h - d, d, d, 90, 90); p.CloseFigure();
}
static void box(float x, float y, float w, float h, float r, Color c) { GraphicsPath p; roundPath(p, x, y, w, h, r); SolidBrush b(c); g->FillPath(&b, &p); }
static void dot(float cx, float cy, float r, Color c) { SolidBrush b(c); g->FillEllipse(&b, cx - r, cy - r, 2 * r, 2 * r); }

// Resmin saydam olmayan bolumu: kenar bosluklari logoyu kucuk gostermesin.
static Rect inkOf(Bitmap& b, bool& clear) {
    int w = int(b.GetWidth()), h = int(b.GetHeight()), x0 = w, y0 = h, x1 = -1, y1 = -1; Rect all(0, 0, w, h); BitmapData d; clear = false;
    if (b.LockBits(&all, ImageLockModeRead, PixelFormat32bppARGB, &d) != Ok) return all;
    for (int y = 0; y < h; ++y) { const BYTE* r = (const BYTE*)d.Scan0 + y * d.Stride; for (int x = 0; x < w; ++x) if (r[x * 4 + 3] > 16) { x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); y1 = y; } else clear = true; }
    b.UnlockBits(&d); return x1 < 0 ? all : Rect(x0, y0, x1 - x0 + 1, y1 - y0 + 1);
}
// Logo dosyadan bir kez okunur, tam ekrandaki boyuna kucultulup oyle saklanir.
// white: bosluklari kirpar ve saydam zeminli logoyu duz beyaza boyar.
static Bitmap* pic(const wstring& url, int pw, int ph, bool list, bool white = false) {
    if (url.empty()) return nullptr;
    bool dark = white && pale(); auto key = std::make_pair(dark ? url + L"#koyu" : url, pw * 10000 + ph); auto i = pics.find(key); if (i != pics.end()) return i->second.bmp;
    if (misses.count(url)) return nullptr;
    Bitmap* out = nullptr; wstring f = logoFile(url);
    if (GetFileAttributesW(f.c_str()) != INVALID_FILE_ATTRIBUTES) {
        Bitmap src(f.c_str()); Rect r(0, 0, int(src.GetWidth()), int(src.GetHeight()));
        if (src.GetLastStatus() == Ok && r.Width > 0 && r.Height > 0) {
            ColorMatrix m = { { { 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0 }, { 0, 0, 0, 1, 0 }, { 1, 1, 1, 0, 1 } } }; if (dark) for (int i = 0; i < 3; ++i) m.m[4][i] = .07f; /* acik zeminde siyah logo */ ImageAttributes ia; ia.SetWrapMode(WrapModeTileFlipXY); bool clear = false;
            if (white) { r = inkOf(src, clear); if (clear) ia.SetColorMatrix(&m); }
            out = new Bitmap(pw, ph, PixelFormat32bppPARGB); Graphics q(out); q.SetInterpolationMode(InterpolationModeHighQualityBicubic); q.SetPixelOffsetMode(PixelOffsetModeHighQuality);
            float k = std::min(float(pw) / r.Width, float(ph) / r.Height), w = r.Width * k, h = r.Height * k;
            q.DrawImage(&src, RectF((pw - w) / 2, (ph - h) / 2, w, h), REAL(r.X), REAL(r.Y), REAL(r.Width), REAL(r.Height), UnitPixel, &ia);
        }
    }
    if (!out) { misses.insert(url); return nullptr; }
    pics[key] = { out, list }; return out;
}
static void show(Bitmap* b, float x, float y) {
    ColorMatrix m = { { { 1, 0, 0, 0, 0 }, { 0, 1, 0, 0, 0 }, { 0, 0, 1, 0, 0 }, { 0, 0, 0, A, 0 }, { 0, 0, 0, 0, 1 } } }; ImageAttributes ia; ia.SetColorMatrix(&m);
    // Resim zaten ekrandaki boyunda: tam piksele oturtulup bire bir kopyalanir, bulaniklasmaz.
    Matrix t; g->GetTransform(&t); PointF o(x, y); t.TransformPoints(&o); GraphicsState st = g->Save(); g->ResetTransform(); g->SetInterpolationMode(InterpolationModeNearestNeighbor);
    int bw = int(b->GetWidth()), bh = int(b->GetHeight()); g->DrawImage(b, Rect(int(std::floor(o.X + .5f)), int(std::floor(o.Y + .5f)), bw, bh), 0, 0, bw, bh, UnitPixel, &ia); g->Restore(st);
}
static void crest(const wstring& url, const wstring& name, float x, float y, float n, bool list = false) {
    if (Bitmap* b = pic(url, int(n * S + .5f), int(n * S + .5f), list)) show(b, x, y);
    else {
        dot(x + n / 2, y + n / 2, n / 2, col(INK, .2f)); wstring s = name.substr(0, n > 30 ? 3 : 1); CharUpperW(&s[0]);
        text(s, x, y, n, n, n > 30 ? n * .28f : n * .55f, true, col(INK), 1);
    }
}

// ---- metinler ----
static const wchar_t *MON[] = { L"Ocak", L"Şubat", L"Mart", L"Nisan", L"Mayıs", L"Haziran", L"Temmuz", L"Ağustos", L"Eylül", L"Ekim", L"Kasım", L"Aralık" }, *DAYS[] = { L"Pazar", L"Pazartesi", L"Salı", L"Çarşamba", L"Perşembe", L"Cuma", L"Cumartesi" }, *DAYS3[] = { L"Paz", L"Pzt", L"Sal", L"Çar", L"Per", L"Cum", L"Cmt" };
static wstring hm(int64_t t) { SYSTEMTIME l = localTime(t); wchar_t b[8]; swprintf(b, 8, L"%02d:%02d", l.wHour, l.wMinute); return b; }
static wstring mon3(int m) { if (lang() == LNG_FR && (m == 6 || m == 7)) return m == 6 ? L"juin" : L"juil"; return wstring(tr(MON[m - 1])).substr(0, 3); }
static wstring longDate(const SYSTEMTIME& l, bool brief = false) { // her dilin kendi tarih dizilisi; brief: dar yer icin
    wstring d = std::to_wstring(l.wDay), m = brief ? mon3(l.wMonth) : wstring(tr(MON[l.wMonth - 1])), w = tr(DAYS[l.wDayOfWeek]);
    switch (lang()) { case LNG_TR: case LNG_AZ: return d + L" " + m + (lang() == LNG_AZ ? L", " : L" ") + w; case LNG_DE: return w + L", " + d + L". " + m; case LNG_FR: case LNG_IT: return w + L" " + d + L" " + m; case LNG_ES: case LNG_PT: return w + L", " + d + L" de " + m; default: return w + L", " + d + L" " + m; }
}
static wstring percent(int v) { return lang() == LNG_TR ? L"%" + std::to_wstring(v) : std::to_wstring(v) + L"%"; }
static wstring dayText(int64_t t, bool full) {
    int n = dayDiff(t); if (n == 0) return tr(L"Bugün");
    if (n == 1) return tr(L"Yarın");
    SYSTEMTIME l = localTime(t); return full ? longDate(l) : std::to_wstring(l.wDay) + L" " + mon3(l.wMonth);
}
static wstring until(int64_t t) {
    int m = int(std::max<int64_t>(0, (t - nowSec() + 30) / 60)), d = m / 1440, h = m % 1440 / 60; auto n = [](int v) { return std::to_wstring(v); };
    return d ? n(d) + tr(L" gün") + (h ? L" " + n(h) + tr(L" saat") : L"") : h ? n(h) + tr(L" saat ") + n(m % 60) + tr(L" dk") : n(m) + tr(L" dk");
}
static wstring score(const Match& m) { if (m.us < 0 || m.them < 0) return L""; return std::to_wstring(m.home ? m.us : m.them) + L"–" + std::to_wstring(m.home ? m.them : m.us); }
static wstring minuteOf(const Match& m) {
    if (m.half) return tr(L"Devre arası");
    if (m.state != 1) return L"";
    int a = 0, b = 0; size_t q = m.clock.find_first_of(L"0123456789"); if (q == wstring::npos) return L""; a = _wtoi(m.clock.c_str() + q); q = m.clock.find(L'+'); if (q != wstring::npos) b = _wtoi(m.clock.c_str() + q + 1);
    int n = a + b + int(std::clamp<int64_t>((nowSec() - m.loaded) / 60, 0, 10)); static const int CAP[] = { 0, 45, 90, 105, 120 }; int c = m.period > 0 && m.period < 5 ? CAP[m.period] : 0;
    return c && n > c ? std::to_wstring(c) + L"+" + std::to_wstring(n - c) + L"'" : std::to_wstring(n) + L"'";
}
static const Match* current() { return ui.current(); }

// ---- simgeler ----
static void line(float x1, float y1, float x2, float y2, float w, Color c) { Pen p(c, w); p.SetStartCap(LineCapRound); p.SetEndCap(LineCapRound); g->DrawLine(&p, x1, y1, x2, y2); }
static void poly(std::initializer_list<PointF> pts, Color c) { SolidBrush b(c); g->FillPolygon(&b, pts.begin(), int(pts.size())); }
static void sun(float cx, float cy, float r, Color c) { dot(cx, cy, r * .52f, c); for (int i = 0; i < 8; ++i) { float a = float(i) * .785398f, u = std::cos(a), v = std::sin(a); line(cx + u * r * .74f, cy + v * r * .74f, cx + u * r * .95f, cy + v * r * .95f, r * .15f, c); } }
static void moon(float cx, float cy, float r, Color c) { // hilal: buyuk daireden kucugu cikarilir, zemine boya surulmez
    const float R = r * .78f, q = r * .66f, dx = r * .38f, dy = -r * .26f, D = std::sqrt(dx * dx + dy * dy), base = std::atan2(dy, dx), a = std::acos((R * R + D * D - q * q) / (2 * R * D)), b = std::acos((q * q + D * D - R * R) / (2 * q * D)), PI = 3.14159265f; PointF p[50];
    for (int i = 0; i < 28; ++i) { float t = base + a + (2 * PI - 2 * a) * float(i) / 27; p[i] = PointF(cx + R * std::cos(t), cy + R * std::sin(t)); }
    for (int i = 0; i < 22; ++i) { float t = base + PI + b - 2 * b * float(i) / 21; p[28 + i] = PointF(cx + dx + q * std::cos(t), cy + dy + q * std::sin(t)); }
    SolidBrush s(c); g->FillPolygon(&s, p, 50);
}
static void cloud(float x, float y, float w, Color c) { // x, y: sol ust; yukseklik w * .62
    GraphicsPath p(FillModeWinding); p.AddEllipse(x, y + w * .22f, w * .4f, w * .4f); p.AddEllipse(x + w * .2f, y, w * .48f, w * .48f); p.AddEllipse(x + w * .6f, y + w * .22f, w * .4f, w * .4f); p.AddRectangle(RectF(x + w * .2f, y + w * .3f, w * .6f, w * .32f)); SolidBrush b(c); g->FillPath(&b, &p);
}
static void weatherIcon(int code, bool day, float x, float y, float n) {
    bool lt = ::pale(); Color gold = col(lt ? 0xF2A100 : 0xFFC93C), pale = col(lt ? 0x7D8798 : 0xF1E9C8), white = lt ? col(0x8E99A8) : col(0xFFFFFF, .92f), blue = col(lt ? 0x2F86DB : 0x6FB7FF);
    if (code <= 1) { if (day) sun(x + n / 2, y + n / 2, n / 2, gold); else moon(x + n / 2, y + n / 2, n / 2, pale); return; }
    if (code == 2) { if (day) sun(x + n * .66f, y + n * .34f, n * .34f, gold); else moon(x + n * .68f, y + n * .32f, n * .34f, pale); cloud(x, y + n * .32f, n * .84f, white); return; }
    if (code == 3) { cloud(x + n * .02f, y + n * .2f, n * .96f, white); return; }
    if (code <= 48) { cloud(x + n * .1f, y + n * .04f, n * .8f, white); for (int i = 0; i < 2; ++i) line(x + n * (.1f + .1f * i), y + n * (.72f + .18f * i), x + n * (.9f - .1f * i), y + n * (.72f + .18f * i), n * .08f, white); return; }
    cloud(x + n * .06f, y + n * .04f, n * .88f, white);
    if (code >= 95) { poly({ { x + n * .54f, y + n * .5f }, { x + n * .32f, y + n * .8f }, { x + n * .47f, y + n * .8f }, { x + n * .4f, y + n }, { x + n * .68f, y + n * .7f }, { x + n * .52f, y + n * .7f } }, gold); return; }
    bool snow = (code >= 71 && code <= 77) || code == 85 || code == 86;
    for (int i = 0; i < 3; ++i) { float cx = x + n * (.28f + .24f * i); if (snow) dot(cx, y + n * (i == 1 ? .92f : .8f), n * .065f, white); else line(cx + n * .04f, y + n * .74f, cx - n * .04f, y + n * .93f, n * .085f, blue); }
}

// ---- kapali ada: saat, gun, hava ----
static wstring two(int v) { return (v < 10 ? L"0" : L"") + std::to_wstring(v); }
static bool freshWeather() { return ui.weather.ok && nowSec() - ui.weather.at < 3 * 3600; }
static const Match* pillMatch() { const Match* m = cfg.livePill ? current() : nullptr; return m && phaseOf(*m) == 1 ? m : nullptr; }
static wstring liveText(const Match& m) { wstring s = score(m), d = m.half ? wstring(tr(L"DA")) : minuteOf(m); return (s.empty() ? tr(L"Canlı") : s) + (d.empty() ? L"" : L"  " + d); }
struct PillText { wstring time, date, temp; };
static PillText pillText() { SYSTEMTIME l = localTime(nowSec()); return { two(l.wHour) + L":" + two(l.wMinute), wstring(tr(DAYS3[l.wDayOfWeek])) + L" " + std::to_wstring(l.wDay) + L" " + mon3(l.wMonth), freshWeather() ? std::to_wstring(ui.weather.temp) + L"°" : L"" }; }
// Ses dalgasi: yukseklikleri main.cpp calan sese gore hesaplar
static const float WAVE_W = 20;
static Color waveColor() { DWORD c = ui.color; if (!c) return col(INK); float k[3] = { float(c >> 16 & 255), float(c >> 8 & 255), float(c & 255) }, hi = std::max({ k[0], k[1], k[2], 1.f }), f = 255 / hi; DWORD o = 0; for (float v : k) o = o << 8 | DWORD(pale() ? v * f * .62f : std::min(255.f, v * f * .75f + 64)); return col(contrast(o, pal.ground) < 2 ? INK : o); /* zeminle ayni renkse yazi rengi */ }
static RectF waveBox; static float waveH, waveX; // son cizildigi yer: dalga tek basina yenilenebilsin
static void wave(float x, float cy, float h) { waveBox = RectF(std::floor(x) - 1, cy - h / 2 - 1, WAVE_W + 3, h + 2); waveH = h; waveX = x; Color c = waveColor(); for (int i = 0; i < 4; ++i) { float b = std::max(3.f, h * ui.bars[i]); box(x + 5.5f * i, cy - b / 2, 3.2f, b, 1.6f, c); } }
static float width(const wstring& s, float size, bool bold) { return text(s, 0, 0, 0, 0, size, bold, Color(), 0, true); }
float pillWidth(HDC dc) {
    S = A = 1; Graphics q(dc); q.SetPageUnit(UnitPixel); q.SetTextRenderingHint(TextRenderingHintAntiAlias); g = &q; float w;
    if (const Match* m = pillMatch()) w = width(liveText(*m), 13, true) + 74;
    else { PillText t = pillText(); w = 16 + width(t.time, 14, true) + 10 + width(t.date, 13, false) + 16; if (!t.temp.empty()) w += 10 + 18 + 5 + width(t.temp, 13, true); if (ui.waving()) w += 12 + WAVE_W; }
    g = nullptr; return std::ceil(w) + 1;
}
static void pill(float W, float H) {
    if (const Match* m = pillMatch()) {
        float y = (H - 20) / 2; wstring us = teamLogo(cfg.team); crest(m->home ? us : m->logo, m->home ? ui.teamName : m->name, 9, y, 20); crest(m->home ? m->logo : us, m->home ? m->name : ui.teamName, W - 29, y, 20);
        text(liveText(*m), 30, 0, W - 60, H, 13, true, col(pal.accent), 1); return;
    }
    PillText t = pillText(); float a = width(t.time, 14, true), b = width(t.date, 13, false), c = t.temp.empty() ? 0 : width(t.temp, 13, true), x = (W - (a + 10 + b + (c > 0 ? 33 + c : 0) + (ui.waving() ? 12 + WAVE_W : 0))) / 2;
    text(t.time, x, 0, a + 4, H, 14, true, col(INK)); x += a + 10; text(t.date, x, 0, b + 4, H, 13, false, col(INK, .8f)); x += b + 10;
    if (c > 0) { weatherIcon(ui.weather.code, ui.weather.day, x, (H - 18) / 2, 18); text(t.temp, x + 23, 0, c + 4, H, 13, true, col(INK)); }
    if (ui.waving()) wave(x + (c > 0 ? 23 + c + 12 : 2), H / 2, 16);
}
static void artwork(float x, float y, float n, float r) {
    GraphicsPath p; roundPath(p, x, y, n, n, r); if (ui.art && A > .5f) { TextureBrush t(ui.art, WrapModeClamp); t.ScaleTransform(n / ART_PX, n / ART_PX); t.TranslateTransform(x, y, MatrixOrderAppend); g->FillPath(&t, &p); } else { SolidBrush b(col(INK, .14f)); g->FillPath(&b, &p); }
}
static void speaker(float x, float cy, int level, bool mute, Color c) { // 18 genis
    poly({ { x, cy - 3 }, { x + 3.6f, cy - 3 }, { x + 8.4f, cy - 7 }, { x + 8.4f, cy + 7 }, { x + 3.6f, cy + 3 }, { x, cy + 3 } }, c);
    if (mute) { line(x + 11.5f, cy - 3, x + 17.5f, cy + 3, 1.7f, c); line(x + 17.5f, cy - 3, x + 11.5f, cy + 3, 1.7f, c); return; }
    Pen p(c, 1.7f); p.SetStartCap(LineCapRound); p.SetEndCap(LineCapRound); if (level > 0) g->DrawArc(&p, x + 6.5f, cy - 4, 8.f, 8.f, -50, 100); if (level > 50) g->DrawArc(&p, x + 3.5f, cy - 7.5f, 15.f, 15.f, -48, 96);
}
// Haber: ada kapaliyken birkac saniyeligine genisleyip gosterir
static void picture(Bitmap* b, float x, float y, float w, float h, float r) { // resmi yuvarlak koseyle basar
    GraphicsPath p; roundPath(p, x, y, w, h, r); if (b && A > .5f) { TextureBrush t(b, WrapModeClamp); t.ScaleTransform(w / float(b->GetWidth()), h / float(b->GetHeight())); t.TranslateTransform(x, y, MatrixOrderAppend); g->FillPath(&t, &p); } else { SolidBrush k(col(INK, .14f)); g->FillPath(&k, &p); }
}
static void image(Bitmap* b, float x, float y, float n);
static void toast(float W, float H) {
    float cy = H / 2;
    if (ui.toast == TOAST_SHOT) { picture(ui.shot.thumb, 10, cy - SHOT_H / 2, SHOT_W, SHOT_H, 20); float x = 10 + SHOT_W + 12; text(tr(L"Ekran görüntüsü"), x, cy - 20, W - x - 18, 20, 14, true, col(INK)); text(tr(L"Tıkla aç, sürükle paylaş"), x, cy + 1, W - x - 18, 18, 12, false, col(INK, .72f)); return; }
    if (ui.toast >= TOAST_FILE) { // inen dosya ya da yeni surum
        bool up = ui.toast == TOAST_UPDATE; float x = 12 + 40 + 12, ic = cy - 20; if (!up && ui.got.icon) image(ui.got.icon, 12, ic, 40); else { dot(32, cy, 20, col(pal.accent, .22f)); line(32, cy - 8, 32, cy + 3, 2.2f, col(pal.accent)); line(27, cy - 2, 32, cy + 3, 2.2f, col(pal.accent)); line(37, cy - 2, 32, cy + 3, 2.2f, col(pal.accent)); line(24, cy + 9, 40, cy + 9, 2.2f, col(pal.accent)); }
        text(up ? tr(L"Yeni sürüm: ") + ui.newVersion : wstring(tr(L"İndirildi")), x, cy - 20, W - x - 20, 20, 14, true, col(INK)); text(up ? wstring(tr(ui.update == UPD_BUSY ? tr(L"İndiriliyor") : ui.update == UPD_FAILED ? tr(L"Güncellenemedi, sonra tekrar dene") : tr(L"Güncellemek için tıkla"))) : ui.got.name, x, cy + 1, W - x - 20, 18, 12, false, col(INK, .78f)); return;
    }
    if (ui.toast == TOAST_NOTE) {
        const Note& n = ui.mail; const float IC = 40; float x = 12 + IC + 12; if (n.icon) { ImageAttributes at; ColorMatrix m = { { { 1, 0, 0, 0, 0 }, { 0, 1, 0, 0, 0 }, { 0, 0, 1, 0, 0 }, { 0, 0, 0, A, 0 }, { 0, 0, 0, 0, 1 } } }; at.SetColorMatrix(&m); at.SetWrapMode(WrapModeTileFlipXY); g->DrawImage(n.icon, RectF(12, cy - IC / 2, IC, IC), 0, 0, float(n.icon->GetWidth()), float(n.icon->GetHeight()), UnitPixel, &at); }
        else { dot(12 + IC / 2, cy, IC / 2, col(INK, .16f)); text(n.title.substr(0, 1), 12, cy - IC / 2, IC, IC, 17, true, col(INK), 1); }
        text(n.title, x, cy - 20, W - x - 20, 20, 14, true, col(INK)); text(n.body, x, cy + 1, W - x - 20, 18, 12, false, col(INK, .78f)); return;
    }
    if (ui.toast == TOAST_SONG) { float n = 40, tx = 10 + n + 12, w = W - tx - 20 - (ui.waving() ? WAVE_W + 14 : 0); artwork(10, cy - n / 2, n, n / 2); text(ui.media.title, tx, cy - 20, w, 20, 14, true, col(INK)); text(ui.media.artist, tx, cy + 1, w, 18, 12, false, col(INK, .72f)); if (ui.waving()) wave(W - 20 - WAVE_W, cy, 20); return; }
    if (ui.toast == TOAST_VOLUME) { int v = ui.muted ? 0 : ui.volume; speaker(18, cy, v, ui.muted || !v, col(INK)); float x = 48, w = W - x - 62; box(x, cy - 3, w, 6, 3, col(INK, .22f)); if (v > 0) box(x, cy - 3, std::max(6.f, w * float(v) / 100), 6, 3, col(INK)); text(percent(v), W - 60, 0, 42, H, 13, true, col(INK), 2); return; }
    DWORD k = ui.charging ? pale() ? 0x17803B : 0x5EDC7F : ui.battery <= 20 ? pale() ? 0xC62F24 : 0xFF7A70 : INK; if (contrast(k, pal.ground) < 2.6f) k = INK; Color c = col(k); GraphicsPath p; roundPath(p, 18, cy - 6, 24, 12, 3.5f); Pen e(col(INK, .7f), 1.4f); g->DrawPath(&e, &p); box(43.4f, cy - 2.4f, 2, 4.8f, 1, col(INK, .7f)); box(20, cy - 4, std::max(2.f, 20.f * float(ui.battery) / 100), 8, 2, c);
    text(ui.charging ? tr(L"Şarj oluyor") : ui.battery <= 20 ? tr(L"Pil azaldı") : tr(L"Pilden çalışıyor"), 56, 0, W - 116, H, 13, true, col(INK)); text(percent(ui.battery), W - 60, 0, 42, H, 13, true, c, 2);
}

// ---- acik ada ----
static Color soft() { return col(INK, cfg.theme == THEME_GLASS ? .8f : .64f); } static Color acc() { return col(pal.accent); } static Color white() { return col(INK); }
static void hit(float x, float y, float w, float h, int id) { hits.push_back({ RectF(x, y, w, h), id }); }
static void card(float x, float y, float w, float h) { box(x, y, w, h, R_CARD, col(INK, .085f)); if (cfg.theme == THEME_GLASS) { GraphicsPath p; roundPath(p, x + .5f, y + .5f, w - 1, h - 1, R_CARD - .5f); Pen e(col(INK, .13f), 1); g->DrawPath(&e, &p); } }
// Sigana kadar kuculen tek satir: buyuk saat ve skor icin.
static void fitText(const wstring& s, float x, float y, float w, float h, float size, Color c) { float k = width(s, size, true); text(s, x - 4, y, w + 8, h, k > w ? size * w / k : size, true, c, 1); }
// Uzun yazi icin punto: en az 12'ye kadar kuculur
static float fitted(const wstring& s, float room, float size, bool bold) { float k = width(s, size, bold); return k > room ? std::max(12.f, std::floor(size * (room - 1) / k * 2) / 2) : size; }
static void rightText(const wstring& s, float right, float w, float y, float h, float size, bool bold, Color c) { text(s, right - w, y, w, h, size, bold, c, 2); }
static void message(const wchar_t* a, const wchar_t* b, float y, float h) { card(X0, y, CW, h); text(a, T0, y + h / 2 - 22, TW, 22, 15, true, white(), 1); text(b, T0, y + h / 2 + 2, TW, 20, 13, false, soft(), 1); }
static void noData(float y, float h) { if (ui.failed) message(tr(L"Veri alınamadı"), tr(L"Birazdan tekrar denenecek"), y, h); else message(tr(L"Yükleniyor"), tr(L"Birkaç saniye sürebilir"), y, h); }
static void button(const wchar_t* s, float x, float y, float w, float h, int id) { box(x, y, w, h, h / 2, col(INK, .16f)); text(s, x, y, w, h, 13, true, white(), 1); hit(x, y, w, h, id); }
static void badge(const Match& m, float x, float y) { int r = m.us > m.them ? 0 : m.us == m.them ? 1 : 2; static const DWORD C[] = { 0x7BE0A3, 0xD5DAE3, 0xFF9A8F }; dot(x + 9, y + 9, 9, col(C[r])); text(wstring(1, tr(L"GBM")[r]), x, y, 18, 18, 11, true, col(0x1A1A1A), 1); }
// Mac sekmesinin ustu: solda dort alt sayfa, sagda o sayfanin secenegi (basinca digerine gecer) ya da son 5 macin formu.
static wstring leagueLabel(const wstring& slug) { for (int i = 0; i < LEAGUE_COUNT; ++i) if (slug == LEAGUES[i].slug) return tr(LEAGUES[i].name); return slug == cfg.league ? tr(cfg.leagueName) : slug; }
static void matchHeader() {
    if (ui.picking()) { // takim secme: solda baslik, sagda lig secimi
        text(tr(L"Takımını seç"), X0 + 6, Y0, 170, HEAD_H, 16, true, white()); wstring t = leagueLabel(ui.pickLeague); float w = std::ceil(width(t, 12, true)) + 38, x = X1 - w, cx = X1 - 16, cy = Y0 + HEAD_H / 2; box(x, Y0, w, HEAD_H, HEAD_H / 2, col(INK, .16f)); text(t, x + 12, Y0, w - 34, HEAD_H, 12, true, white());
        line(cx - 3.6f, cy - 1.8f, cx, cy + 1.8f, 1.6f, soft()); line(cx, cy + 1.8f, cx + 3.6f, cy - 1.8f, 1.6f, soft()); hit(x, Y0 - 6, w, HEAD_H + 10, HIT_LEAGUE); return;
    }
    static const wchar_t* N[] = { L"Maç", L"Fikstür", L"Puan", L"Goller" }; float w[4], x = X0 + 2, all = 4; for (int i = 0; i < 4; ++i) all += w[i] = std::ceil(width(tr(N[i]), 12, true)) + 16;
    if (all > 212) { float cut = std::min(9.f, std::ceil((all - 212) / 4)); all -= 4 * cut; for (float& k : w) k -= cut; } // uzun dillerde sagdaki forma yer kalsin
    box(X0, Y0, all, HEAD_H, HEAD_H / 2, col(INK, .085f));
    for (int i = 0; i < 4; ++i) { bool on = ui.page == P_MATCH + i; if (on) box(x, Y0 + 2, w[i], HEAD_H - 4, HEAD_H / 2 - 2, col(INK, .2f)); text(tr(N[i]), x, Y0, w[i], HEAD_H, 12, on, on ? white() : soft(), 1); hit(x, Y0 - 6, w[i], HEAD_H + 10, HIT_SUB + i); x += w[i]; }
    if (ui.page == P_MATCH) { int n = int(std::min<size_t>(5, ui.data.past.size())); for (int i = 0; i < n; ++i) badge(ui.data.past[n - 1 - i], X1 - 4 - 18 - 21.f * (n - 1 - i), Y0 + 5); return; }
    bool k = ui.seg[ui.page]; wstring t = ui.page == P_FIXTURE ? k ? tr(L"Sonuçlar") : tr(L"Gelecek") : k ? wstring(tr(L"Şampiyonlar")) : tr(cfg.leagueName);
    float most = X1 - X0 - all - GAP, bw = std::min(most, std::ceil(width(t, 12, true)) + 38), bx = X1 - bw, cx = X1 - 16, cy = Y0 + HEAD_H / 2; box(bx, Y0, bw, HEAD_H, HEAD_H / 2, col(INK, .16f)); text(t, bx + 12, Y0, bw - 34, HEAD_H, 12, true, white());
    line(cx - 3.2f, cy - 2, cx, cy - 5.2f, 1.5f, soft()); line(cx, cy - 5.2f, cx + 3.2f, cy - 2, 1.5f, soft()); line(cx - 3.2f, cy + 2, cx, cy + 5.2f, 1.5f, soft()); line(cx, cy + 5.2f, cx + 3.2f, cy + 2, 1.5f, soft()); hit(bx, Y0 - 6, bw, HEAD_H + 10, HIT_SEG);
}

// Liste karti: satirlar tek yerde cizilir, sutunlar her listede ayni cizgiye gelir.
static const float LIST_H = ROW_H * ROWS + 6, R0 = LIST_Y + 3, LOGO = 24, L0 = X0 + 14, L1 = X1 - 16;
static float rowY(int i) { return R0 + ROW_H * float(i); }
static int listCard(int total) {
    card(X0, LIST_Y, CW, LIST_H); int first = ui.clampScroll(total);
    if (total > ROWS) { float h = ROW_H * ROWS - 20, k = h * ROWS / total; box(X1 - 7, LIST_Y + 13 + (h - k) * first / (total - ROWS), 3, k, 1.5f, col(INK, .3f)); }
    return first;
}
static void rowBack(int i, bool me) { float y = rowY(i); if (me) box(X0 + 4, y + 1, CW - 8 - 6, ROW_H - 2, R_CARD - 4, col(pal.accent, .13f)); else if (i) { SolidBrush b(col(INK, .07f)); g->FillRectangle(&b, L0, y - .5f, L1 - L0, 1.f); } }

static void pageTeams() {
    if (ui.pickTeams.empty()) { if (ui.pickLoaded == ui.pickLeague) { message(tr(L"Takımlar alınamadı"), tr(L"İnterneti kontrol edip buraya tıkla"), LIST_Y, LIST_H); hit(X0, LIST_Y, CW, LIST_H, HIT_RETRY); } else message(tr(L"Takımlar alınıyor"), tr(L"Birkaç saniye sürebilir"), LIST_Y, LIST_H); return; }
    const float D = (CW - 3 * GAP) / 4, HH = (LIST_H - GAP) / 2, IC = 40; int n = int(ui.pickTeams.size()), first = ui.clampScroll((n + APP_COLS - 1) / APP_COLS) * APP_COLS;
    for (int i = 0; i < APP_COLS * APP_ROWS && first + i < n; ++i) {
        const Team& t = ui.pickTeams[first + i]; float x = X0 + (D + GAP) * float(i % APP_COLS), y = LIST_Y + (HH + GAP) * float(i / APP_COLS); bool me = t.id == cfg.team; card(x, y, D, HH); if (me) box(x, y, D, HH, R_CARD, col(pal.accent, .16f));
        crest(t.logo, t.name, x + (D - IC) / 2, y + 14, IC, true); float k = width(t.name, 12, me), room = D - 8; text(t.name, x + 4, y + HH - 30, room, 18, k > room ? std::max(9.f, 11.4f * (room - 2) / k) : 12, me, me ? acc() : white(), 1); hit(x, y, D, HH, HIT_TEAM + i);
    }
}
static void pageMatch() {
    const Match* m = current(); if (!m) { if (ui.data.okFixture) message(tr(L"Planlı maç yok"), tr(L"Yeni fikstür açıklanınca burada"), LIST_Y, LIST_H); else noData(LIST_Y, LIST_H); return; }
    int p = phaseOf(*m); wstring s = score(*m), d = minuteOf(*m), us = teamLogo(cfg.team); bool gol = ui.goalUntil > GetTickCount64();
    wstring state = p == 1 ? (d.empty() ? wstring(tr(L"Canlı")) : tr(L"Canlı · ") + d) : p == 2 ? wstring(tr(L"Maç sonu")) : dayText(m->at, true);
    // Ustte uc sutunlu mac karti, altta iki kucuk kart ya da goller
    const float H1 = 124, COL = 100, CREST = 48, MX = T0 + COL, MW = TW - 2 * COL, Y2 = LIST_Y + H1 + GAP, H2 = LIST_H - H1 - GAP, HALF = (CW - GAP) / 2;
    card(X0, LIST_Y, CW, H1); text(gol ? ui.goalText : state, T0, LIST_Y + 9, TW, 22, gol ? 16 : 14, true, acc(), 1);
    const wstring &hl = m->home ? us : m->logo, &al = m->home ? m->logo : us, &hn = m->home ? ui.teamName : m->name, &an = m->home ? m->name : ui.teamName;
    crest(hl, hn, T0 + (COL - CREST) / 2, LIST_Y + 34, CREST); crest(al, an, T1 - (COL + CREST) / 2, LIST_Y + 34, CREST); text(hn, T0, LIST_Y + 90, COL, 22, 14, true, white(), 1); text(an, T1 - COL, LIST_Y + 90, COL, 22, 14, true, white(), 1);
    // Turnuvanin duz beyaz logosu saatin ya da skorun altinda, orta sutunda durur.
    const float LW = 80, LH = 28; Bitmap* cup = pic(cupLogo(*m), int(LW * S + .5f), int(LH * S + .5f), false, true); if (cup) show(cup, X0 + (CW - LW) / 2, LIST_Y + 82);
    fitText(p == 0 ? (m->tbd ? L"–:–" : hm(m->at)) : !s.empty() ? s : p == 1 ? tr(L"Canlı") : tr(L"Bitti"), MX, LIST_Y + (cup ? 33 : 43), MW, 44, 36, white());
    hit(0, LIST_Y, X1, OPEN_H - LIST_Y, HIT_LINK);
    if (p && !m->goals.empty()) {
        card(X0, Y2, CW, H2); int n = int(std::min<size_t>(2, m->goals.size())); float y = Y2 + (H2 - 20.f * n) / 2;
        for (int i = 0; i < n; ++i) { const Goal& k = m->goals[m->goals.size() - 1 - i]; text(k.min, T0, y + 20.f * i, 44, 20, 13, true, k.us ? acc() : white()); text(k.who, T0 + 44, y + 20.f * i, 160, 20, 13, !i, white()); rightText(k.us ? ui.teamName : m->name, T1, TW - 212, y + 20.f * i, 20, 13, false, soft()); }
        return;
    }
    auto small_ = [&](float x, const wstring& a, const wstring& b) { card(x, Y2, HALF, H2); text(a, x + INSET, Y2 + 12, HALF - 2 * INSET, 18, 12, false, soft()); text(b, x + INSET, Y2 + 31, HALF - 2 * INSET, 21, fitted(b, HALF - 2 * INSET, 15, true), true, white()); };
    wstring place = !m->venue.empty() ? m->venue : m->city; small_(X0, p == 0 ? tr(L"Kalan süre") : tr(L"Durum"), p == 0 ? (m->tbd ? tr(L"Saat belli değil") : until(m->at)) : p == 1 ? tr(L"Oynanıyor") : tr(L"Bitti")); small_(X0 + HALF + GAP, place.empty() ? tr(L"Turnuva") : place, tr(m->cup));
}
// Yazi alani: yazilirken imlec sonda durur, sigmayan bas kisim gizlenir.
static void field(int kind, const wchar_t* hint, const wchar_t* go, float y, float w) {
    bool on = ui.input == kind; float h = BAR_H, gw = go ? std::ceil(width(go, 13, true)) + 24 : 0; box(X0, y, w, h, h / 2, col(INK, on ? .17f : .11f));
    Pen p(col(INK, .7f), 1.7f); g->DrawEllipse(&p, X0 + 14, y + 11, 10.f, 10.f); line(X0 + 22.6f, y + 19.6f, X0 + 26.5f, y + 23.5f, 1.7f, col(INK, .7f));
    float tx = X0 + 36, tw = w - 36 - (go ? gw + 4 + GAP : 16); wstring s = on ? ui.typed : L"";
    while (s.size() > 1 && width(s, 14, false) > tw - 4) s.erase(0, 1);
    if (s.empty()) text(hint, tx + (on ? 4 : 0), y, tw - 4, h, 14, false, on ? col(INK, .5f) : soft()); else text(s, tx, y, tw + 4, h, 14, false, white());
    if (on) { float cx = tx + (s.empty() ? 0 : width(s, 14, false) + 1.5f); line(cx, y + 10, cx, y + h - 10, 1.4f, acc()); }
    hit(X0, y, w, h, kind == IN_CITY ? HIT_CITY : kind == IN_SEARCH ? HIT_SEARCH : HIT_YOUTUBE);
    if (go) { float x = X0 + w - gw - 4; box(x, y + 4, gw, h - 8, h / 2 - 4, on ? acc() : col(INK, .16f)); text(go, x, y + 4, gw, h - 8, 13, true, on ? col(contrast(pal.accent, 0x111111) > 5 ? 0x111111 : 0xFFFFFF) : white(), 1); hit(x, y, gw + 4, h, HIT_GO); }
}
static void pageToday() {
    SYSTEMTIME l = localTime(nowSec()); const Weather& w = ui.weather; bool has = freshWeather(); const float H1 = 124, SUB = Y0 + 82, Y2 = Y0 + H1 + GAP, H2 = CH - H1 - GAP;
    card(X0, Y0, CW, H1); text(two(l.wHour) + L":" + two(l.wMinute), T0 - 2, Y0 + 16, 180, 60, 54, true, white()); wstring date = longDate(l); if (width(date, 14, false) > 178) date = longDate(l, true); text(date, T0, SUB, 184, 22, 14, false, soft());
    float rw = TW - std::min(184.f, width(date, 14, false)) - INSET; // tarihten kalan yer
    if (has) {
        wstring t = std::to_wstring(w.temp) + L"°"; float tw = std::ceil(width(t, 38, true)); text(t, T1 - tw, Y0 + 16, tw + 6, 60, 38, true, white()); weatherIcon(w.code, w.day, T1 - tw - GAP - 40, Y0 + 26, 40);
        wstring c = cfg.city + L" · " + weatherText(w.code); if (width(c, 14, false) > rw) c = weatherText(w.code); // dar kalinca yalniz hava yazar
        rightText(c, T1, rw, SUB, 22, fitted(c, rw, 14, false), false, soft()); hit(200, Y0, X1 - 200, H1, HIT_CITY);
    } else if (cfg.city.empty()) { if (!ui.input) button(tr(L"Şehir seç"), T1 - 96, Y0 + 28, 96, BAR_H, HIT_CITY); }
    else { rightText(cfg.city, T1, rw, Y0 + 35, 22, 15, true, white()); rightText(ui.weatherFails ? tr(L"Hava alınamadı") : tr(L"Alınıyor"), T1, rw, SUB, 22, 14, false, soft()); hit(200, Y0, X1 - 200, H1, HIT_CITY); }
    if (ui.input == IN_CITY) { field(IN_CITY, tr(L"Şehrini yaz"), tr(L"Tamam"), Y2 + 14, CW); text(ui.note.empty() ? tr(L"Enter ile kaydet, Esc ile vazgeç") : ui.note, T0, Y2 + 60, TW, 20, 13, false, soft(), 1); return; }
    if (!has || w.n < 5) { card(X0, Y2, CW, H2); text(ui.note.empty() ? cfg.city.empty() ? wstring(tr(L"Hava durumunu görmek için şehrini seç")) : ui.weatherFails ? tr(L"Tekrar denenecek (hata ") + std::to_wstring(ui.weatherError) + L")" : wstring(tr(L"Hava durumu alınıyor")) : ui.note, T0, Y2, TW, H2, 13, false, soft(), 1); return; }
    const float D = (CW - 3 * GAP) / 4; // dort esit kart
    for (int i = 0; i < 4; ++i) { const auto& q = w.d[i + 1]; float x = X0 + (D + GAP) * i; card(x, Y2, D, H2); text(i ? tr(DAYS3[q.wday]) : tr(L"Yarın"), x, Y2 + 10, D, 18, 13, false, soft(), 1); weatherIcon(q.code, true, x + (D - 28) / 2, Y2 + 34, 28);
        wstring hi = std::to_wstring(q.hi) + L"°", lo = std::to_wstring(q.lo) + L"°"; float a = width(hi, 14, true), c = width(lo, 13, false), sx = x + (D - a - 5 - c) / 2 + 2; text(hi, sx, Y2 + 70, a + 4, 20, 14, true, white()); text(lo, sx + a + 5, Y2 + 70, c + 4, 20, 13, false, soft()); }
}
static wstring clockText(int64_t t) { int s = int(t / 10000000); return s >= 3600 ? std::to_wstring(s / 3600) + L":" + two(s / 60 % 60) + L":" + two(s % 60) : std::to_wstring(s / 60) + L":" + two(s % 60); }
// Sozler: ustte o anki satir (en cok iki sira), altinda gelecekler. Zamansiz sozler tekerlekle kayar.
static void lyricsCard(float y, float h) {
    const Lyrics& l = ui.words; const wchar_t* why = l.state == LYR_WAIT ? tr(L"Sözler aranıyor") : l.state == LYR_QUIET ? tr(L"Bu şarkı enstrümantal") : l.state == LYR_ERROR ? tr(L"Sözlere ulaşılamadı, internet yok olabilir") : l.state == LYR_NONE ? tr(L"Bu şarkının sözleri bulunamadı") : nullptr;
    if (!ui.media.ok) why = tr(L"Şarkı çalınca sözler burada"); if (why) { text(why, T0, y, TW, h, 13, false, soft(), 1); return; }
    if (!l.synced) { const float RH = 19; int first = ui.clampScroll(int(l.lines.size())); float t = y + (h - RH * 5) / 2; for (int i = 0; i < 5 && first + i < int(l.lines.size()); ++i) text(l.lines[first + i].text, T0, t + RH * float(i), TW, RH, 13, false, white()); return; }
    int at = lyricAt(l, mediaPos(ui.media)); float t = y + 13, end = y + h - 8; wstring s = at >= 0 ? l.lines[at].text : L"";
    if (s.empty()) { for (int i = 0; i < 3; ++i) dot(T0 + 4 + 11.f * float(i), t + 11, 3, col(INK, .6f)); t += 26; }
    else { wstring b; if (width(s, 17, true) > TW) { size_t k = s.size(); wstring a = s; while ((k = a.rfind(L' ')) != wstring::npos && k) { a.resize(k); if (width(a, 17, true) <= TW) break; } if (k != wstring::npos && k) { b = s.substr(k + 1); s = a; } } text(s, T0, t, TW, 23, 17, true, white()); t += 23; if (!b.empty()) { text(b, T0, t, TW, 23, 17, true, white()); t += 23; } t += 4; }
    for (int i = at + 1; i < int(l.lines.size()) && t + 20 <= end; ++i) if (!l.lines[i].text.empty()) { text(l.lines[i].text, T0, t, TW, 20, 14, false, soft()); t += 21; }
}
static void pageMusic() {
    const float H1 = 108, ART = H1 - 24, AX = X0 + 12, AY = Y0 + 12, TX = AX + ART + 14, W = T1 - TX, Y2 = Y0 + H1 + GAP, H2 = CH - H1 - GAP, BAR_Y = Y2 + 20, CY = Y2 + 74; const Media& m = ui.media;
    card(X0, Y0, CW, H1); card(X0, Y2, CW, H2); GraphicsPath p; roundPath(p, AX, AY, ART, ART, R_CARD - 10);
    if (m.ok && ui.art) { TextureBrush t(ui.art, WrapModeClamp); t.ScaleTransform(ART / ART_PX, ART / ART_PX); t.TranslateTransform(AX, AY, MatrixOrderAppend); if (A < 1) { SolidBrush b(col(INK, .1f)); g->FillPath(&b, &p); } if (A > .5f) g->FillPath(&t, &p); }
    else { SolidBrush b(col(INK, .1f)); g->FillPath(&b, &p); Color c = col(INK, .7f); float x = AX + ART / 2, y = AY + ART / 2; dot(x - 9, y + 11, 6, c); dot(x + 10, y + 6, 6, c); line(x - 4.4f, y + 11, x - 4.4f, y - 11, 2.6f, c); line(x + 14.6f, y + 6, x + 14.6f, y - 16, 2.6f, c); line(x - 4.4f, y - 11, x + 14.6f, y - 16, 4, c); }
    if (!m.ok) { text(tr(L"Çalan bir şey yok"), TX, AY + 12, W, 24, 16, true, white()); text(tr(L"Spotify'da bir şarkı başlat"), TX, AY + 38, W, 20, 13, false, soft()); }
    else { text(m.title, TX, AY + 6, W, 24, 17, true, white()); text(m.artist, TX, AY + 32, W, 20, 14, false, soft()); dot(TX + 4, AY + 68, 4, m.spotify ? col(0x1ED760) : col(INK, .5f)); text(m.source, TX + 14, AY + 58, W - 92, 20, 13, false, soft()); hit(X0, Y0, CW, H1, HIT_SPOTIFY); }
    { float bx = X1 - 12 - 32, by = Y0 + H1 - 12 - 32; dot(bx + 16, by + 16, 16, col(INK, ui.mixer ? .9f : .14f)); Color k = ui.mixer ? col(over()) : white(); for (int i = 0; i < 3; ++i) { float ly = by + 10.5f + 5.5f * i, kx = bx + (i == 1 ? 12.f : 20.f); line(bx + 9, ly, bx + 23, ly, 1.5f, k); dot(kx, ly, 2.4f, k); } hit(bx, by, 32, 32, HIT_MIXER);
      if (m.ok) { bx -= 40; dot(bx + 16, by + 16, 16, col(INK, ui.lyrics ? .9f : .14f)); k = ui.lyrics ? col(over()) : white(); GraphicsPath b; roundPath(b, bx + 12.6f, by + 8, 6.8f, 11, 3.4f); SolidBrush f(k); g->FillPath(&f, &b); Pen e(k, 1.6f); e.SetStartCap(LineCapRound); e.SetEndCap(LineCapRound); g->DrawArc(&e, bx + 10, by + 10.5f, 12.f, 11.f, 0, 180); line(bx + 16, by + 21.5f, bx + 16, by + 24.5f, 1.6f, k); hit(bx, by, 32, 32, HIT_LYRICS); } }
    if (ui.lyrics && m.ok) { lyricsCard(Y2, H2); return; }
    if (ui.mixer) { // uygulama sesleri
        int first = ui.clampScroll(int(ui.apps.size())); const float RH = 34, y0 = Y2 + (H2 - RH * MIX_ROWS) / 2; if (ui.apps.empty()) text(tr(L"Ses aygıtı bulunamadı"), T0, Y2, TW, H2, 13, false, soft(), 1);
        for (int i = 0; i < MIX_ROWS && first + i < int(ui.apps.size()); ++i) {
            const AppSound& s = ui.apps[first + i]; float y = y0 + RH * i, cy = y + RH / 2, k = float(s.level) / 100; Color c = s.mute ? col(INK, .35f) : white(); text(s.name, T0, y, 96, RH, 13, i + first == 0, s.mute ? soft() : white());
            box(MIX_X, cy - 2, MIX_W, 4, 2, col(INK, .2f)); if (s.level) box(MIX_X, cy - 2, std::max(4.f, MIX_W * k), 4, 2, c); dot(MIX_X + 6 + (MIX_W - 12) * k, cy, 6, c); hit(MIX_X - 8, y, MIX_W + 16, RH, HIT_VOL + i);
            if (s.mute) speaker(T1 - 18, cy, 0, true, soft()); else rightText(percent(s.level), T1, 42, y, RH, 12, false, soft()); hit(T1 - 38, y, 38 + INSET, RH, HIT_MUTE + i);
        }
        if (int(ui.apps.size()) > MIX_ROWS) { float h = H2 - 32, k = h * MIX_ROWS / float(ui.apps.size()); box(X1 - 7, Y2 + 16 + (h - k) * first / float(ui.apps.size() - MIX_ROWS), 3, k, 1.5f, col(INK, .3f)); }
        return;
    }
    if (!m.ok) { button(tr(L"Spotify'ı aç"), X0 + (CW - 136) / 2, Y2 + (H2 - BAR_H) / 2, 136, BAR_H, HIT_SPOTIFY); return; }
    int64_t pos = mediaPos(m); float k = m.end > 0 ? float(double(pos) / double(m.end)) : 0; box(T0, BAR_Y, TW, 4, 2, col(INK, .2f)); if (k > 0) box(T0, BAR_Y, std::max(4.f, TW * k), 4, 2, white());
    if (m.end > 0) { text(clockText(pos), T0, BAR_Y + 10, 64, 18, 12, false, soft()); rightText(clockText(m.end), T1, 64, BAR_Y + 10, 18, 12, false, soft()); if (m.seek) { dot(T0 + 5 + (TW - 10) * k, BAR_Y + 2, 5, white()); hit(T0 - 6, BAR_Y - 8, TW + 12, 20, HIT_SEEK); } }
    float c = X0 + CW / 2; Color on = white(), off = col(INK, .3f);
    dot(c, CY, 22, m.toggle ? on : off); Color ink = col(over()); if (m.playing) { box(c - 7, CY - 8.5f, 5, 17, 1.5f, ink); box(c + 2, CY - 8.5f, 5, 17, 1.5f, ink); } else poly({ { c - 5.5f, CY - 9 }, { c - 5.5f, CY + 9 }, { c + 9.5f, CY } }, ink);
    Color n = m.next ? on : off, r = m.prev ? on : off; float x = c + 64; poly({ { x - 8, CY - 8 }, { x - 8, CY + 8 }, { x + 5, CY } }, n); box(x + 5, CY - 8, 3, 16, 1, n); x = c - 64; poly({ { x + 8, CY - 8 }, { x + 8, CY + 8 }, { x - 5, CY } }, r); box(x - 8, CY - 8, 3, 16, 1, r);
    hit(c - 24, CY - 24, 48, 48, HIT_TOGGLE); hit(c + 40, CY - 24, 48, 48, HIT_NEXT); hit(c - 88, CY - 24, 48, 48, HIT_PREV);
}
static void pageYoutube() { // videolarin kendisi web.cpp'deki pencerede, bu kartin tam ustunde durur
    float fw = CW - BAR_H - GAP, bx = X1 - BAR_H; field(IN_YOUTUBE, tr(L"YouTube'da ara"), ui.input == IN_YOUTUBE ? tr(L"Ara") : !web.home ? tr(L"Ana sayfa") : ui.media.ok ? tr(L"Çalanı ara") : nullptr, Y0, fw);
    box(bx, Y0, BAR_H, BAR_H, BAR_H / 2, col(INK, .11f)); Color c = col(INK, .85f); float x = bx + 12, y = Y0 + 12; line(x + 1, y + 11, x + 11, y + 1, 1.8f, c); line(x + 4, y + 1, x + 11, y + 1, 1.8f, c); line(x + 11, y + 1, x + 11, y + 8, 1.8f, c); hit(bx, Y0, BAR_H, BAR_H, HIT_BROWSER);
    if (web.state == WEB_MISSING) { message(tr(L"YouTube burada açılamadı"), tr(L"Microsoft Edge WebView2 bulunamadı"), WEB_Y, WEB_H); button(tr(L"Tarayıcıda aç"), X0 + (CW - 136) / 2, WEB_Y + WEB_H / 2 + 40, 136, BAR_H, HIT_BROWSER); }
    else message(tr(L"YouTube açılıyor"), tr(L"İlk açılış birkaç saniye sürebilir"), WEB_Y, WEB_H);
}
static void image(Bitmap* b, float x, float y, float n) { // orani koruyarak kareye sigdirir
    ImageAttributes at; ColorMatrix m = { { { 1, 0, 0, 0, 0 }, { 0, 1, 0, 0, 0 }, { 0, 0, 1, 0, 0 }, { 0, 0, 0, A, 0 }, { 0, 0, 0, 0, 1 } } }; at.SetColorMatrix(&m); at.SetWrapMode(WrapModeTileFlipXY); float bw = float(b->GetWidth()), bh = float(b->GetHeight()), k = n / std::max(bw, bh), w = bw * k, h = bh * k; auto snap = [](float v) { return std::floor(v * S + .5f) / S; };
    g->DrawImage(b, RectF(snap(x + (n - w) / 2), snap(y + (n - h) / 2), w, h), 0, 0, bw, bh, UnitPixel, &at);
}
// Yan yana secenekler: solda, yazisi kadar genis
static void segments(std::initializer_list<const wchar_t*> names, int on, int id) {
    float all = 4, x = X0 + 2; for (auto n : names) all += std::ceil(width(n, 12, true)) + 18; box(X0, Y0, all, HEAD_H, HEAD_H / 2, col(INK, .085f)); int i = 0;
    for (auto n : names) { float w = std::ceil(width(n, 12, true)) + 18; if (i == on) box(x, Y0 + 2, w, HEAD_H - 4, HEAD_H / 2 - 2, col(INK, .2f)); text(n, x, Y0, w, HEAD_H, 12, i == on, i == on ? white() : soft(), 1); hit(x, Y0 - 6, w, HEAD_H + 10, id + i); x += w; ++i; }
}
// Uygulamalar: sabitler, sonra en cok kullanilanlar, sonda ekleme dugmesi. Raf: birakilan dosyalar ve son indirilenler.
static void pageApps() {
    const float D = (CW - 3 * GAP) / 4, HH = (LIST_H - GAP) / 2, IC = 40;
    if (ui.drop) { // surukleme surerken iki buyuk hedef
        const float W2 = (CW - GAP) / 2; static const wchar_t* const T[2][2] = { { L"Rafa koy", L"Sonra başka yere sürükle" }, { L"Uygulamalara ekle", L"Tek tıkla aç" } };
        for (int i = 0; i < 2; ++i) { float x = X0 + (W2 + GAP) * float(i), cx = x + W2 / 2, cy = Y0 + 84; bool on = ui.side == i; card(x, Y0, W2, CH); if (on) box(x, Y0, W2, CH, R_CARD, col(pal.accent, .2f)); dot(cx, cy, 24, on ? acc() : col(INK, .14f)); Color k = on ? col(contrast(pal.accent, 0x111111) > 5 ? 0x111111 : 0xFFFFFF) : white();
            if (i) { line(cx - 8, cy, cx + 8, cy, 2.2f, k); line(cx, cy - 8, cx, cy + 8, 2.2f, k); } else { line(cx, cy - 9, cx, cy + 3, 2.2f, k); line(cx - 5, cy - 2, cx, cy + 3, 2.2f, k); line(cx + 5, cy - 2, cx, cy + 3, 2.2f, k); line(cx - 9, cy + 9, cx + 9, cy + 9, 2.2f, k); }
            text(tr(T[i][0]), x + 6, Y0 + 122, W2 - 12, 22, 14, true, white(), 1); text(tr(T[i][1]), x + 6, Y0 + 144, W2 - 12, 20, 12, false, soft(), 1); }
        return;
    }
    segments({ tr(L"Uygulamalar"), tr(L"Raf") }, ui.raf, HIT_ASEG);
    auto tile = [&](int i, const wstring& name, Bitmap* icon, int mark) { float x = X0 + (D + GAP) * float(i % APP_COLS), y = LIST_Y + (HH + GAP) * float(i / APP_COLS), ix = x + (D - IC) / 2, iy = y + 13; card(x, y, D, HH); hit(x, y, D, HH, HIT_APP + i);
        if (icon) image(icon, ix, iy, IC); else { box(ix, iy, IC, IC, 11, col(INK, .16f)); text(name.substr(0, 1), ix, iy, IC, IC, 18, true, white(), 1); }
        text(name, x + 5, y + HH - 31, D - 10, 18, 12, false, white(), 1); if (mark) dot(x + D - 11, y + 11, 2.5f, mark == 1 ? acc() : col(0x4C9DF0)); };
    if (ui.raf) {
        int n = int(ui.shelf.size()), first = ui.clampScroll((n + APP_COLS - 1) / APP_COLS) * APP_COLS; if (!n) { message(tr(L"Raf boş"), tr(L"Dosyayı adanın üstüne sürükleyip bırak"), LIST_Y, LIST_H); return; }
        float w = std::ceil(width(tr(L"Temizle"), 12, true)) + 24; box(X1 - w, Y0, w, HEAD_H, HEAD_H / 2, col(INK, .16f)); text(tr(L"Temizle"), X1 - w, Y0, w, HEAD_H, 12, true, white(), 1); hit(X1 - w, Y0 - 6, w, HEAD_H + 10, HIT_CLEAR);
        for (int i = 0; i < APP_COLS * APP_ROWS && first + i < n; ++i) { const ShelfItem& a = ui.shelf[size_t(first + i)]; tile(i, a.name, a.icon, a.down ? 2 : 0); } return;
    }
    if (!ui.launchOk) { message(tr(L"Uygulamalar alınıyor"), tr(L"Birkaç saniye sürebilir"), LIST_Y, LIST_H); return; }
    int n = int(ui.launch.size()), first = ui.clampScroll(n / APP_COLS + 1) * APP_COLS;
    for (int i = 0; i < APP_COLS * APP_ROWS && first + i <= n; ++i) {
        if (first + i < n) { const AppItem& a = ui.launch[size_t(first + i)]; tile(i, a.name, a.icon, a.pinned); continue; }
        float x = X0 + (D + GAP) * float(i % APP_COLS), y = LIST_Y + (HH + GAP) * float(i / APP_COLS), cx = x + D / 2, cy = y + 13 + IC / 2; card(x, y, D, HH); hit(x, y, D, HH, HIT_APP + i); dot(cx, cy, IC / 2, col(INK, .14f)); line(cx - 7, cy, cx + 7, cy, 2, white()); line(cx, cy - 7, cx, cy + 7, 2, white()); text(tr(L"Ekle"), x + 4, y + HH - 31, D - 8, 18, 12, false, soft(), 1);
    }
}
static void pageSettings() {
    segments({ tr(L"Genel"), tr(L"Sayfalar"), tr(L"Tepkiler"), tr(L"Hakkında") }, ui.setTab, HIT_STAB); auto l = settingsRows(ui.setTab); int first = listCard(int(l.size()));
    for (int i = 0; i < ROWS && first + i < int(l.size()); ++i) {
        const SetRow& s = l[size_t(first + i)]; float y = rowY(i), cy = y + ROW_H / 2, right = L1; rowBack(i, false); if (s.kind != 3) hit(X0, y, CW, ROW_H, HIT_SET + i);
        if (s.kind == 0) { const float w = 38, h = 22; box(right - w, cy - h / 2, w, h, h / 2, s.on ? acc() : col(INK, .22f)); dot(s.on ? right - h / 2 : right - w + h / 2, cy, h / 2 - 2.5f, s.on ? col(contrast(pal.accent, 0xFFFFFF) < 1.3f ? 0x202020 : 0xFFFFFF) : col(0xFFFFFF)); right -= w + 10; }
        else if (s.kind != 3) { line(right - 5, cy - 4.5f, right - .5f, cy, 1.7f, soft()); line(right - .5f, cy, right - 5, cy + 4.5f, 1.7f, soft()); right -= 14; }
        if (!s.value.empty()) { float w = std::min(170.f, std::ceil(width(s.value, 13, false)) + 2); rightText(s.value, right, w, y, ROW_H, 13, false, soft()); right -= w + 8; }
        text(s.text, L0 + 4, y, right - L0 - 4, ROW_H, 14, false, white());
    }
}
static void pageSearch() {
    field(IN_SEARCH, tr(L"Uygulama, hesap ya da döviz"), nullptr, Y0, CW); const float Y = Y0 + BAR_H + GAP, H = CH - BAR_H - GAP, RH = (H - 6) / 5; card(X0, Y, CW, H);
    if (ui.results.empty()) { static const wchar_t* const E[][2] = { { L"spotify", L"uygulamayı açar" }, { L"1250*3", L"hesaplar" }, { L"200 + %15", L"yüzde ekler" }, { L"100 dolar", L"çevirir" } }; float y = Y + (H - 4 * 30) / 2; for (auto& e : E) { text(lang() == LNG_TR ? e[0] : !wcscmp(e[0], L"100 dolar") ? L"100 usd" : !wcscmp(e[0], L"200 + %15") ? L"200 + 15%" : e[0], T0 + 4, y, 120, 30, 14, true, white()); rightText(tr(e[1]), T1 - 4, 170, y, 30, 13, false, soft()); y += 30; } return; }
    for (int i = 0; i < 5 && i < int(ui.results.size()); ++i) {
        const Result& e = ui.results[size_t(i)]; float y = Y + 3 + RH * float(i), cy = y + RH / 2, ix = X0 + 13; if (i == ui.sel) box(X0 + 4, y + 1, CW - 8, RH - 2, R_CARD - 4, col(INK, .13f)); hit(X0, y, CW, RH, HIT_RES + i); Color c = col(INK, .75f);
        if (e.kind == RES_APP) { if (Bitmap* b = searchIcon(e.target)) image(b, ix, cy - 12, 24); else { box(ix, cy - 12, 24, 24, 7, col(INK, .16f)); text(e.title.substr(0, 1), ix, cy - 12, 24, 24, 12, true, white(), 1); } }
        else if (e.kind == RES_YOUTUBE) { Pen p(c, 1.6f); GraphicsPath q; roundPath(q, ix + 4, cy - 6, 16, 12, 3.5f); g->DrawPath(&p, &q); poly({ { ix + 10, cy - 3 }, { ix + 10, cy + 3 }, { ix + 15, cy } }, c); }
        else if (e.kind == RES_WEB) { Pen p(c, 1.6f); g->DrawEllipse(&p, ix + 5, cy - 7.5f, 11.f, 11.f); line(ix + 14.4f, cy + 2, ix + 19, cy + 6.6f, 1.7f, c); }
        else { line(ix + 6, cy - 2.6f, ix + 18, cy - 2.6f, 1.9f, acc()); line(ix + 6, cy + 2.6f, ix + 18, cy + 2.6f, 1.9f, acc()); }
        float right = X1 - 14; if (!e.sub.empty()) { float w = std::min(130.f, std::ceil(width(e.sub, 12, false)) + 2); rightText(e.sub, right, w, y, RH, 12, false, soft()); right -= w + 8; } text(e.title, ix + 34, y, right - ix - 34, RH, 14, e.kind == RES_COPY, white());
    }
}
// Kelimelerden bolerek alt alta yazar; kapladigi yuksekligi verir
static float wrapped(const wstring& s, float x, float y, float w, float size, bool bold, Color c, int most) {
    std::vector<wstring> l; for (size_t a = 0; a < s.size();) { size_t e = s.find(L' ', a); if (e == wstring::npos) e = s.size(); wstring k = s.substr(a, e - a); a = e + 1; if (!l.empty() && (width(l.back() + L" " + k, size, bold) <= w || int(l.size()) == most)) l.back() += L" " + k; else l.push_back(k); }
    const float H = std::ceil(size * 1.36f); for (size_t i = 0; i < l.size(); ++i) text(l[i], x, y + H * float(i), w, H, size, bold, c); return H * float(l.size());
}
// QR kareleri tam piksele oturur, yoksa kamera zor okur. Bitisik kareler birlesir, bosta kalan koseler yuvarlanir; uc kose isareti vurgu rengini alir.
static void qrCode(const std::vector<char>& code, int n, float x, float y, float room, Color ink, Color eye) {
    int k = std::max(1, int(room * S) / (n + 4)), px = int(x * S + (room * S - float(k * n)) / 2 + .5f), py = int(y * S + (room * S - float(k * n)) / 2 + .5f); const float m = float(k) / S, r = m / 2;
    auto on = [&](int i, int j) { return i >= 0 && j >= 0 && i < n && j < n && code[size_t(j * n + i)]; }; auto corner = [&](int i, int j) { return (i < 7 && j < 7) || (i >= n - 7 && j < 7) || (i < 7 && j >= n - 7); };
    SolidBrush b(ink), e(eye); for (int j = 0; j < n; ++j) for (int i = 0; i < n; ++i) { if (!on(i, j) || corner(i, j)) continue; float a = float(px + i * k) / S, c = float(py + j * k) / S; bool l = on(i - 1, j), t = on(i, j - 1), R = on(i + 1, j), d = on(i, j + 1);
        if (l && R) { g->FillRectangle(&b, a, c, m, m); continue; } if (t && d) { g->FillRectangle(&b, a, c, m, m); continue; }
        GraphicsPath p; auto q = [&](bool sharp, float cx, float cy, float ang) { if (sharp) p.AddLine(cx, cy, cx, cy); else p.AddArc(cx - (ang == 270 || ang == 0 ? 2 * r : 0), cy - (ang == 0 || ang == 90 ? 2 * r : 0), 2 * r, 2 * r, ang, 90.f); };
        q(l || t, a, c, 180); q(R || t, a + m, c, 270); q(R || d, a + m, c + m, 0); q(l || d, a, c + m, 90); p.CloseFigure(); g->FillPath(&b, &p); }
    for (int c = 0; c < 3; ++c) { float a = float(px + (c == 1 ? (n - 7) * k : 0)) / S, d = float(py + (c == 2 ? (n - 7) * k : 0)) / S; GraphicsPath p(FillModeAlternate); roundPath(p, a, d, 7 * m, 7 * m, 2.1f * m); GraphicsPath in; roundPath(in, a + m, d + m, 5 * m, 5 * m, 1.3f * m); p.AddPath(&in, FALSE); g->FillPath(&e, &p); GraphicsPath o; roundPath(o, a + 2 * m, d + 2 * m, 3 * m, 3 * m, .9f * m); g->FillPath(&e, &o); }
}
static void pageSend() {
    const Sending& s = ui.send; card(X0, Y0, CW, BAR_H); wstring z = s.state == SEND_GONE ? L"" : sizeText(s.size); float zw = z.empty() ? 0 : std::ceil(width(z, 13, false)) + 2; if (zw > 0) rightText(z, T1, zw, Y0, BAR_H, 13, false, soft()); text(s.name, T0, Y0, TW - zw - (zw > 0 ? 10 : 0), BAR_H, 14, true, white());
    const float Y = Y0 + BAR_H + GAP, H = CH - BAR_H - GAP, Q = H - 16, X = X0 + 8 + Q + 14, W = X1 - 12 - X, cx = X0 + 8 + Q / 2, cy = Y + H / 2; card(X0, Y, CW, H);
    const wchar_t *a, *b; switch (s.state) {
        case SEND_SEEN: a = tr(L"Telefon bağlandı"); b = tr(L"Telefonda İndir'e dokun"); break; case SEND_MOVE: a = tr(L"Gönderiliyor"); b = tr(L"Telefondaki sayfayı kapatma"); break; case SEND_DONE: a = tr(L"Gönderildi"); b = tr(L"Dosya telefonuna indi"); break;
        case SEND_GONE: a = tr(L"Dosya açılamadı"); b = tr(L"Taşınmış ya da silinmiş olabilir"); break; case SEND_NONET: a = tr(L"Ağ bağlantısı yok"); b = tr(L"Bilgisayarı Wi-Fi'ye ya da kabloya bağla"); break;
        default: a = tr(L"Kamerayla okut"); b = GetTickCount64() - s.since >= 15000 ? tr(L"Açılmıyorsa Windows Güvenlik Duvarı'nda izin ver") : tr(L"Telefonun aynı Wi-Fi'de olmalı"); }
    if ((s.state == SEND_WAIT || s.state == SEND_SEEN) && s.side) { hit(X0, Y, H, H, HIT_QR); // tiklayinca klasik siyah beyaza doner: ters renkli kodu okuyamayan eski kameralar icin
        if (cfg.plainQr) { box(X0 + 8, Y + 8, Q, Q, R_CARD - 8, Color(255, 255, 255, 255)); qrCode(s.code, s.side, X0 + 8, Y + 8, Q, Color(255, 0, 0, 0), Color(255, 0, 0, 0)); }
        else { if (cfg.theme == THEME_GLASS) box(X0, Y, H, H, R_CARD, Color(BYTE(90 * A), 0, 0, 0)); qrCode(s.code, s.side, X0, Y, H, white(), contrast(pal.accent, pal.ground) >= 4.5f ? acc() : white()); } }
    else if (s.state == SEND_MOVE) { const float R = 54; Pen p(col(INK, .14f), 9), q(acc(), 9); q.SetStartCap(LineCapRound); q.SetEndCap(LineCapRound); g->DrawEllipse(&p, cx - R, cy - R, 2 * R, 2 * R); if (s.pct > 0) g->DrawArc(&q, cx - R, cy - R, 2 * R, 2 * R, -90.f, 3.6f * float(std::min(s.pct, 100))); text(percent(s.pct), cx - 40, cy - 18, 80, 36, 24, true, white(), 1); }
    else { bool ok = s.state == SEND_DONE; dot(cx, cy, 40, ok ? col(0x34C759) : col(INK, .14f)); Color k = ok ? col(0xFFFFFF) : white(); if (ok) { line(cx - 16, cy + 1, cx - 5, cy + 12, 5, k); line(cx - 5, cy + 12, cx + 16, cy - 11, 5, k); } else { line(cx, cy - 15, cx, cy + 4, 5, k); dot(cx, cy + 15, 3, k); } }
    float h = wrapped(a, X, Y + 16, W, 16, true, white(), 2); wrapped(b, X, Y + 16 + h + 6, W, 13, false, soft(), 5); button(s.state >= SEND_DONE && s.state != SEND_CUT ? tr(L"Tamam") : tr(L"Vazgeç"), X, Y + H - 12 - 32, W, 32, HIT_SENDSTOP);
}
static void pageFixture() {
    bool res = ui.seg[P_FIXTURE]; auto& l = res ? ui.data.past : ui.data.next; if (ui.data.next.empty() && ui.data.past.empty()) { noData(LIST_Y, LIST_H); return; }
    int first = listCard(int(l.size()));
    for (int i = 0; i < ROWS && first + i < int(l.size()); ++i) {
        const Match& m = l[first + i]; float y = rowY(i), nx = L0 + LOGO + 10; rowBack(i, false); crest(m.logo, m.name, L0, y + (ROW_H - LOGO) / 2, LOGO, true);
        text(m.name + (m.venue.empty() && !m.city.empty() ? L" (" + m.city + L")" : m.home ? tr(L" (E)") : tr(L" (D)")), nx, y, L1 - (res ? 140 : 116) - nx, ROW_H, 14, false, white());
        if (res) { rightText(dayText(m.at, false), L1 - 80, 52, y, ROW_H, 13, false, soft()); rightText(score(m), L1 - 30, 44, y, ROW_H, 14, true, white()); badge(m, L1 - 18, y + (ROW_H - 18) / 2); }
        else { rightText(dayText(m.at, false), L1 - 50, 60, y, ROW_H, 14, true, white()); rightText(m.tbd ? L"–" : hm(m.at), L1, 42, y, ROW_H, 13, false, soft()); }
    }
}
static void rankRow(int i, int rank, const wstring& logo, const wstring& team, const wstring& name, float right, bool me) {
    float y = rowY(i), lx = L0 + 28, nx = lx + LOGO + 10; rowBack(i, me); rightText(std::to_wstring(rank), L0 + 20, 22, y, ROW_H, 14, true, me ? acc() : soft()); crest(logo, team, lx, y + (ROW_H - LOGO) / 2, LOGO, true); text(name, nx, y, L1 - right - nx, ROW_H, 14, me, me ? acc() : white());
}
static void pageTable() {
    int k = ui.seg[P_TABLE]; auto& l = ui.data.table[k]; if (l.empty() && !k) { noData(LIST_Y, LIST_H); return; }
    if (l.empty()) { message(tr(L"Tablo alınamadı"), tr(L"Birazdan tekrar denenecek"), LIST_Y, LIST_H); return; }
    int first = listCard(int(l.size()));
    for (int i = 0; i < ROWS && first + i < int(l.size()); ++i) {
        const Team& t = l[first + i]; float y = rowY(i); bool me = t.id == cfg.team; rankRow(i, t.rank, t.logo, t.name, t.name, 120, me); if (t.zone != CLR_INVALID) box(X0 + 8, y + 11, 3, ROW_H - 22, 1.5f, col(t.zone));
        rightText(std::to_wstring(t.gp), L1 - 84, 28, y, ROW_H, 13, false, soft()); rightText((t.gd > 0 ? L"+" : L"") + std::to_wstring(t.gd), L1 - 40, 40, y, ROW_H, 13, false, soft()); rightText(std::to_wstring(t.pts), L1, 32, y, ROW_H, 14, true, me ? acc() : white());
    }
}
static void pageScorers() {
    int k = ui.seg[P_SCORERS]; auto& l = ui.data.scorers[k]; if (l.empty() && !k) { noData(LIST_Y, LIST_H); return; }
    if (l.empty()) { message(tr(L"Liste alınamadı"), tr(L"Birazdan tekrar denenecek"), LIST_Y, LIST_H); return; }
    int first = listCard(int(l.size()));
    for (int i = 0; i < ROWS && first + i < int(l.size()); ++i) {
        const Scorer& s = l[first + i]; float y = rowY(i); bool me = s.team == cfg.team; rankRow(i, s.rank, s.logo, s.teamName, s.name, 104, me);
        if (s.gp) rightText(std::to_wstring(s.gp) + tr(L" maç"), L1 - 40, 56, y, ROW_H, 13, false, soft());
        rightText(std::to_wstring(s.goals), L1, 32, y, ROW_H, 14, true, me ? acc() : white());
    }
}

static void page(int p) {
    if (matchPage(p) && ui.picking()) { pageTeams(); return; }
    switch (p) { case P_TODAY: pageToday(); break; case P_MUSIC: pageMusic(); break; case P_YOUTUBE: pageYoutube(); break; case P_APPS: pageApps(); break; case P_SETTINGS: pageSettings(); break; case P_SEARCH: pageSearch(); break; case P_SEND: pageSend(); break; case P_MATCH: pageMatch(); break; case P_FIXTURE: pageFixture(); break; case P_TABLE: pageTable(); break; default: pageScorers(); }
}
// ---- sag kenar: ekranlar alt alta ----
static void railIcon(int p, float x, float y, Color c) { // 16 x 16
    Pen pen(c, 1.6f); pen.SetLineJoin(LineJoinRound);
    if (p == P_TODAY) { g->DrawEllipse(&pen, x + 1, y + 1, 14.f, 14.f); line(x + 8, y + 4.6f, x + 8, y + 8, 1.6f, c); line(x + 8, y + 8, x + 10.6f, y + 9.6f, 1.6f, c); }
    else if (p == P_MUSIC) { dot(x + 4, y + 13, 2.5f, c); dot(x + 12, y + 11, 2.5f, c); line(x + 5.8f, y + 13, x + 5.8f, y + 3.6f, 1.6f, c); line(x + 13.8f, y + 11, x + 13.8f, y + 1.8f, 1.6f, c); line(x + 5.8f, y + 3.6f, x + 13.8f, y + 1.8f, 2.2f, c); }
    else if (p == P_YOUTUBE) { GraphicsPath r; roundPath(r, x + .8f, y + 2.6f, 14.4f, 10.8f, 3.2f); g->DrawPath(&pen, &r); poly({ { x + 6.4f, y + 5.4f }, { x + 6.4f, y + 10.6f }, { x + 10.8f, y + 8 } }, c); }
    else if (p == P_APPS) for (int i = 0; i < 4; ++i) { GraphicsPath r; roundPath(r, x + 1.4f + 7.4f * float(i % 2), y + 1.4f + 7.4f * float(i / 2), 5.8f, 5.8f, 1.8f); g->DrawPath(&pen, &r); }
    else { g->DrawEllipse(&pen, x + 1, y + 1, 14.f, 14.f); poly({ { x + 8, y + 4.6f }, { x + 11.3f, y + 7 }, { x + 10, y + 10.9f }, { x + 6, y + 10.9f }, { x + 4.7f, y + 7 } }, c); }
}
static void rail() { // kapsul de bir karttir; secili daire kapsulun kivrimiyla ayni merkezde
    float x = X1 + GAP; box(x, Y0, RAIL, CH, RAIL / 2, col(INK, .085f));
    int n = 0, k = 0; for (int i = 0; i < TABS; ++i) n += tabOn(i); const float step = std::min(56.f, (CH - 8) / float(n)), top = Y0 + (CH - step * float(n)) / 2;
    for (int i = 0; i < TABS; ++i) if (tabOn(i)) { float y = top + step * float(k++) + (step - RAIL_ITEM) / 2; bool on = i == (matchPage(ui.page) ? int(P_MATCH) : ui.page); if (on) dot(x + RAIL / 2, y + RAIL_ITEM / 2, RAIL_ITEM / 2, col(INK, .18f)); railIcon(i, x + (RAIL - 16) / 2, y + (RAIL_ITEM - 16) / 2, on ? acc() : col(INK, .6f)); hit(x - 4, y - (step - RAIL_ITEM) / 2, RAIL + P, step, HIT_TAB + i); }
}

// Yalniz dalgayi yeniler; yazilar ve zemin yeniden cizilmez. Cam temasinda zemin duz olmadigi icin kullanilmaz.
bool drawWave(BYTE* bits, int w, int h, int stride, float scale) {
    if (cfg.theme == THEME_GLASS || waveBox.Width <= 0) return false;
    Bitmap surface(w, h, stride, PixelFormat32bppPARGB, bits); Graphics q(&surface); g = &q; S = scale; A = 1; q.SetSmoothingMode(SmoothingModeAntiAlias); q.SetPixelOffsetMode(PixelOffsetModeHalf); q.ScaleTransform(scale, scale);
    SolidBrush b(Color(BYTE(ui.tint[0]), BYTE(ui.tint[1]), BYTE(ui.tint[2]))); q.FillRectangle(&b, waveBox); const RectF r = waveBox; wave(waveX, r.Y + r.Height / 2, waveH); g = nullptr; return true;
}
// GDI+ tuvalinin ortak ayarlari
static void canvas(Graphics& q, float scale) {
    pal = palette(); INK = pal.ink; g = &q; S = scale; A = 1; if (q.SetSmoothingMode(SmoothingMode(5)) != Ok) q.SetSmoothingMode(SmoothingModeAntiAlias); // 5: 8x8 yumusatma
    q.SetPixelOffsetMode(PixelOffsetModeHalf); q.SetTextRenderingHint(TextRenderingHintAntiAlias); q.SetInterpolationMode(InterpolationModeHighQualityBilinear); q.ScaleTransform(scale, scale);
}
static void ground(BYTE* bits, int w, int h, int stride, float scale, const RECT& at, const RECT& want) {
    if (cfg.theme == THEME_GLASS) glassDraw(bits, w, h, stride, at, gWnd, std::min(float(h) / 2, R_OUT * scale), scale); else islandGround(bits, w, h, stride, ui.tint, (R_OUT + .5f) * scale, scale);
}
static int openX(int w, float scale) { return int(std::floor((float(w) - OPEN_W * scale) / 2 + .5f)); }
// Duran ada: dogrudan cizilir
void drawIsland(BYTE* bits, int w, int h, int stride, float scale, float open, const RECT& at, const RECT& want) {
    ground(bits, w, h, stride, scale, at, want); Bitmap surface(w, h, stride, PixelFormat32bppPARGB, bits); Graphics q(&surface); canvas(q, scale);
    float W = w / scale, H = h / scale; waveBox.Width = 0; hits.clear(); GraphicsPath in; roundPath(in, 1, 1, W - 2, H - 2, R_OUT - 1); q.SetClip(&in);
    { float shut = std::clamp(1 - open * 3, 0.f, 1.f); A = shut * (1 - ui.toastA); if (A > 0) pill(W, H); A = shut * ui.toastA; if (A > 0) toast(W, H); }
    A = std::clamp((open - .35f) / .65f, 0.f, 1.f);
    if (A > 0) { q.TranslateTransform(float(openX(w, scale)) / scale, 0); page(ui.page); if (matchPage(ui.page)) matchHeader(); rail(); }
    g = nullptr;
}

// ---- animasyon katmanlari ----
struct Sheet { Layer body, head; int page = -1, scroll = 0; };
static Sheet now_, old_; static Layer rail_, pill_, toast_; static std::vector<Hit> frameHits; static bool stale = true;
void layersStale() { stale = true; }
void layersNext() { if (!stale && now_.page >= 0) std::swap(old_, now_); else old_.page = -1; now_.page = -1; rail_.w = 0; } // yeni gecis: gorunen sayfa yeniden cizilmeden eski sayfa olur
void layersFree() { now_ = Sheet(); old_ = Sheet(); rail_ = pill_ = toast_ = Layer(); stale = true; }
template <class F> static void render(Layer& l, float scale, float w, float h, F draw) {
    l.w = int(std::ceil(w * scale)); l.h = int(std::ceil(h * scale)); l.px.assign(size_t(l.w) * l.h, 0); Bitmap surface(l.w, l.h, l.w * 4, PixelFormat32bppPARGB, (BYTE*)l.px.data()); Graphics q(&surface); canvas(q, scale); draw(q); g = nullptr;
}
static void renderSheet(Sheet& s, int p, int scroll, float scale) {
    int keepP = ui.page, keepS = ui.scroll; ui.page = p; ui.scroll = scroll;
    render(s.body, scale, X1 + 4, openHeight(p), [&](Graphics&) { page(p); }); if (matchPage(p)) render(s.head, scale, X1 + 4, LIST_Y, [&](Graphics&) { matchHeader(); }); else s.head.w = 0;
    s.page = p; ui.page = keepP; ui.scroll = keepS;
}
void layersBuild(float scale, bool open, bool shut) { // eksik katmanlari cizer; animasyonun basinda bir kez is yapar
    if (stale) { stale = false; now_.page = old_.page = -1; rail_.w = pill_.w = toast_.w = 0; }
    if (open || now_.page >= 0) {
        if (ui.slide < 1 && old_.page != ui.from) renderSheet(old_, ui.from, ui.fromScroll, scale);
        if (now_.page != ui.page) { hits.clear(); renderSheet(now_, ui.page, ui.scroll, scale); frameHits = hits; rail_.w = 0; }
        if (!rail_.w) { hits.clear(); render(rail_, scale, RAIL + 2 * P, OPEN_H, [&](Graphics& q) { q.TranslateTransform(-(X1 + GAP - P), 0); rail(); }); frameHits.insert(frameHits.end(), hits.begin(), hits.end()); }
    }
    RectF keep = waveBox; if (!pill_.w && shut) { float w = 0; { HDC d = CreateCompatibleDC(nullptr); w = pillWidth(d); DeleteDC(d); } render(pill_, scale, w, PILL_H, [&](Graphics&) { pill(w, PILL_H); }); }
    if (!toast_.w && ui.toastA > 0) render(toast_, scale, ui.toastW(), ui.toastH(), [&](Graphics&) { toast(ui.toastW(), ui.toastH()); });
    waveBox = keep; hits = frameHits;
}
void drawFrame(BYTE* bits, int w, int h, int stride, float scale, float open, const RECT& at, const RECT& want) {
    ground(bits, w, h, stride, scale, at, want); waveBox.Width = 0; const float R = (R_OUT - 1) * scale; const int in = std::max(1, int(scale + .5f)), ox = openX(w, scale); auto px = [&](float v) { return int(std::floor(v * scale + .5f)); };
    auto put = [&](const Layer& l, int x, int y, float a, bool strip = false) { layerOver(bits, w, h, stride, l, x, y, a, R, in, strip ? ox + px(X0 - 2) : 0, strip ? ox + px(X1 + 2) : w); };
    float shut = std::clamp(1 - open * 3, 0.f, 1.f), a = std::clamp((open - .35f) / .65f, 0.f, 1.f);
    if (shut > 0) { put(pill_, (w - pill_.w) / 2, (h - pill_.h) / 2, shut * (1 - ui.toastA)); if (toast_.w) put(toast_, (w - toast_.w) / 2, (h - toast_.h) / 2, shut * ui.toastA); }
    if (a <= 0 || now_.page < 0) return;
    if (ui.slide < 1 && old_.page >= 0) { // eski ekran yukari (ya da asagi) cikar, yenisi pesinden gelir; mac sekmesinin alt sayfalari yana kayar
        bool in2 = matchPage(ui.page) && matchPage(ui.from); float e = 1 - std::pow(1 - ui.slide, 3.f), D = float(ui.dir) * (in2 ? 60.f : 110.f), b = a * std::clamp(1 - e * 1.7f, 0.f, 1.f), f = -e * D, t = (1 - e) * D;
        int fx = ox + (in2 ? px(f) : 0), fy = in2 ? 0 : px(f), tx = ox + (in2 ? px(t) : 0), ty = in2 ? 0 : px(t);
        put(old_.body, fx, fy, b, in2); if (!in2) put(old_.head, fx, fy, b); put(now_.body, tx, ty, a * e, in2); put(now_.head, ox, in2 ? 0 : ty, in2 ? a : a * e);
    } else { put(now_.body, ox, 0, a); put(now_.head, ox, 0, a); }
    put(rail_, ox + px(X1 + GAP - P), 0, a);
}

// ---- sag tik menusu ----
static const float MP = 6, MH = 32, ML = 9; // kenar payi, satir, cizgi
SizeF menuSize(const std::vector<MenuItem>& items, const wstring& title) {
    HDC d = CreateCompatibleDC(nullptr); SizeF z(196, 2 * MP); { Graphics q(d); q.SetPageUnit(UnitPixel); g = &q; S = A = 1; if (!title.empty()) z.Height += MH;
        for (auto& m : items) { z.Height += m.line ? ML : MH; if (!m.line) z.Width = std::max(z.Width, std::ceil(width(m.text, 14, false) + (m.dot >= 0 ? 24 : 0) + (m.note.empty() ? 0 : width(m.note, 13, false) + 14) + (m.check || !m.sub.empty() ? 26 : 10) + 2 * MP + 28)); } g = nullptr; }
    DeleteDC(d); return z;
}
int menuHit(const std::vector<MenuItem>& items, const wstring& title, float, float y) {
    float t = MP; int n = 0; if (!title.empty()) { if (y >= t && y < t + MH) return 0; t += MH; n = 1; }
    for (auto& m : items) { float h = m.line ? ML : MH; if (y >= t && y < t + h) return m.line ? -1 : n; t += h; ++n; } return -1;
}
void drawMenu(BYTE* bits, int w, int h, float scale, const std::vector<MenuItem>& items, const wstring& title, int hot) {
    Bitmap surface(w, h, w * 4, PixelFormat32bppPARGB, bits); Graphics q(&surface); canvas(q, scale); float W = float(w) / scale, y = MP; int n = 0; const float x = MP + 12, r = W - MP - 12;
    auto back = [&](float t) { if (n == hot) box(MP, t, W - 2 * MP, MH, MENU_R - MP, col(INK, .14f)); };
    if (!title.empty()) { back(y); float cy = y + MH / 2; line(x + 5, cy - 4.5f, x + .5f, cy, 1.7f, soft()); line(x + .5f, cy, x + 5, cy + 4.5f, 1.7f, soft()); text(title, x + 14, y, r - x - 14, MH, 14, true, white()); y += MH; ++n; }
    for (auto& m : items) {
        if (m.line) { SolidBrush b(col(INK, .12f)); g->FillRectangle(&b, x, y + ML / 2 - .5f, r - x, 1.f); y += ML; ++n; continue; }
        back(y); float cy = y + MH / 2, tx = x, end = r; if (m.dot >= 0) { dot(x + 7, cy, 7, col(DWORD(m.dot))); Pen e(col(INK, .35f), 1.2f); g->DrawEllipse(&e, x + .6f, cy - 6.4f, 12.8f, 12.8f); tx += 24; }
        if (!m.sub.empty()) { line(r - 5, cy - 4.5f, r - .5f, cy, 1.7f, soft()); line(r - .5f, cy, r - 5, cy + 4.5f, 1.7f, soft()); end -= 14; }
        else if (m.check) { line(r - 12, cy + .5f, r - 8, cy + 4.5f, 2, acc()); line(r - 8, cy + 4.5f, r, cy - 4.5f, 2, acc()); end -= 20; }
        if (!m.note.empty()) { float k = std::ceil(width(m.note, 13, false)) + 2; rightText(m.note, end, k, y, MH, 13, false, soft()); end -= k + 8; }
        text(m.text, tx, y, end - tx, MH, 14, false, white()); y += MH; ++n;
    }
    g = nullptr;
}
// Uygulama simgesini tam daireye cevirir. Zemini dolu simge daireye kesilir; serbest bicimli olan, soluk bir dairenin icine kucultulerek konur.
Bitmap* roundIcon(Bitmap* icon, int px) {
    if (!icon) return nullptr;
    bool clear; Rect k = inkOf(*icon, clear); int full = 0; const int N = 48; for (int i = 0; i < N; ++i) { float a = 6.2831853f * float(i) / N, x = float(k.X) + float(k.Width) * (.5f + .47f * std::cos(a)), y = float(k.Y) + float(k.Height) * (.5f + .47f * std::sin(a)); Color c; if (icon->GetPixel(std::clamp(int(x), 0, int(icon->GetWidth()) - 1), std::clamp(int(y), 0, int(icon->GetHeight()) - 1), &c) == Ok && c.GetA() > 200) ++full; }
    bool plate = full >= N - 3 && std::abs(k.Width - k.Height) * 8 < k.Width; int big = px * 3; float f = float(big); Bitmap wide(big, big, PixelFormat32bppPARGB); // uc kat buyuk cizilip kucultulur: kenar puruzsuz kalir
    { Graphics q(&wide); q.SetInterpolationMode(InterpolationModeHighQualityBicubic); q.SetPixelOffsetMode(PixelOffsetModeHalf); q.SetSmoothingMode(SmoothingModeAntiAlias); ImageAttributes ia; ia.SetWrapMode(WrapModeTileFlipXY);
      if (plate) { GraphicsPath p; p.AddEllipse(0.f, 0.f, f, f); q.SetClip(&p); float o = f * .015f; q.DrawImage(icon, RectF(-o, -o, f + 2 * o, f + 2 * o), float(k.X), float(k.Y), float(k.Width), float(k.Height), UnitPixel, &ia); }
      else { SolidBrush b(Color(64, 140, 140, 146)); q.FillEllipse(&b, 0.f, 0.f, f, f); float z = f * .6f / float(std::max(k.Width, k.Height)), iw = float(k.Width) * z, ih = float(k.Height) * z; q.DrawImage(icon, RectF((f - iw) / 2, (f - ih) / 2, iw, ih), float(k.X), float(k.Y), float(k.Width), float(k.Height), UnitPixel, &ia); } }
    Bitmap* out = new Bitmap(px, px, PixelFormat32bppPARGB); { Graphics q(out); q.SetInterpolationMode(InterpolationModeHighQualityBicubic); q.SetPixelOffsetMode(PixelOffsetModeHalf); ImageAttributes ia; ia.SetWrapMode(WrapModeClamp, Color(0, 0, 0, 0)); q.DrawImage(&wide, Rect(0, 0, px, px), 0, 0, big, big, UnitPixel, &ia); }
    delete icon; return out;
}
