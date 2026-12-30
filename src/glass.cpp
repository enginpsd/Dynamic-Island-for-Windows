// "Sivi Cam" temasi: adanin arkasindaki ekran goruntusu alinir, bulandirilir, kenarlarda mercek gibi kirilir, ustune isik cizgisi eklenir.
// Hepsi islemcide ve yari cozunurlukte. Goruntu yalniz bellekte islenir; diske yazilmaz, hicbir yere gonderilmez.
#include "ui.h"

// Yari boy arka plan. Ada ile menu ayri tutar: menu acilinca adanin zemini bozulmaz.
struct Back { HDC dc = nullptr; HBITMAP bmp = nullptr; HGDIOBJ old = nullptr; BYTE* raw = nullptr; int w = 0, h = 0; RECT area{}; ULONGLONG taken = 0; std::vector<BYTE> last, rim, soft; }; // soft: tam bulanik, rim: kenarda kirilan yari bulanik
static Back island, menu; static std::vector<BYTE> tmp; static float dim[256]; // dim: parlakliga gore kisma
// Cogu Windows'ta ekrandan alinan goruntuye adanin kendisi de girer (SELF). O zaman cam kendini bulandirmasin diye adanin yeri cevresinden doldurulur.
enum { UNKNOWN, SELF, CLEAR }; static int mode = UNKNOWN, clears, ticks; static bool rough, noHide; static HWND behind; static ULONGLONG switched; // rough: goruntu ada acikken alindi, ortasi tahmin

static void drop(Back& b) { if (b.bmp) { SelectObject(b.dc, b.old); DeleteObject(b.bmp); } if (b.dc) DeleteDC(b.dc); b = Back(); }
void glassFree() { drop(island); drop(menu); std::vector<BYTE>().swap(tmp); mode = UNKNOWN; clears = ticks = 0; rough = false; behind = nullptr; }
int glassMode() { return mode * 10 + (noHide ? 1 : 0); } // durum ekrani icin

static HBITMAP makeDib(HDC d, int w, int h, BYTE** p) { BITMAPINFO bi{}; bi.bmiHeader = { sizeof(BITMAPINFOHEADER), w, -h, 1, 32, BI_RGB, 0, 0, 0, 0, 0 }; return CreateDIBSection(d, &bi, DIB_RGB_COLORS, (void**)p, nullptr, 0); }
// iOS'taki gibi: parlak zemin kisilir, renk canlandirilir: beyaz yazi hep okunur
static inline void tone(float* c) { float l = c[0] * .11f + c[1] * .59f + c[2] * .3f, f = dim[std::min(255, int(l))]; for (int i = 0; i < 3; ++i) c[i] = std::clamp((l + (c[i] - l) * 1.8f) * f + 13, 0.f, 255.f); }
static void boxPass(const BYTE* s, BYTE* d, int n, int lines, int step, int jump, int r) { // bir yonde kayan ortalama
    int k = 2 * r + 1;
    for (int l = 0; l < lines; ++l) { const BYTE* a = s + l * jump; BYTE* b = d + l * jump;
        for (int c = 0; c < 3; ++c) { int sum = r; for (int i = -r; i <= r; ++i) sum += a[std::clamp(i, 0, n - 1) * step + c];
            for (int i = 0; i < n; ++i) { b[i * step + c] = BYTE(sum / k); sum += a[std::min(i + r + 1, n - 1) * step + c] - a[std::max(i - r, 0) * step + c]; } } }
}
// Adanin kapladigi yeri dort kenarindaki renklerle doldurur; yakin kenar daha agir basar.
static void patch(Back& b, const RECT& hole) {
    int x0 = std::max(0, int(hole.left - b.area.left) / 2 - 2), y0 = std::max(0, int(hole.top - b.area.top) / 2 - 2), x1 = std::min(b.w, int(hole.right - b.area.left + 1) / 2 + 2), y1 = std::min(b.h, int(hole.bottom - b.area.top + 1) / 2 + 2); if (x0 >= x1 || y0 >= y1) return;
    auto mean = [&](int l, int t, int r, int d, float* o) { float n = 0; o[0] = o[1] = o[2] = 0; for (int y = std::max(t, 0); y < std::min(d, b.h); ++y) for (int x = std::max(l, 0); x < std::min(r, b.w); ++x, ++n) for (int c = 0; c < 3; ++c) o[c] += b.raw[(y * b.w + x) * 4 + c]; for (int c = 0; c < 3 && n; ++c) o[c] /= n; return n > 0; };
    struct Edge { float c[3]; bool ok; }; std::vector<Edge> L(size_t(y1 - y0)), R(L.size()), T(size_t(x1 - x0)), D(T.size());
    for (int y = y0; y < y1; ++y) { auto &l = L[size_t(y - y0)], &r = R[size_t(y - y0)]; l.ok = mean(x0 - 6, y - 1, x0, y + 2, l.c); r.ok = mean(x1, y - 1, x1 + 6, y + 2, r.c); }
    for (int x = x0; x < x1; ++x) { auto &t = T[size_t(x - x0)], &d = D[size_t(x - x0)]; t.ok = mean(x - 1, y0 - 6, x + 2, y0, t.c); d.ok = mean(x - 1, y1, x + 2, y1 + 6, d.c); }
    for (int y = y0; y < y1; ++y) for (int x = x0; x < x1; ++x) { const Edge* e[4] = { &L[size_t(y - y0)], &R[size_t(y - y0)], &T[size_t(x - x0)], &D[size_t(x - x0)] }; float q[4] = { float(x - x0 + 1), float(x1 - x), float(y - y0 + 1), float(y1 - y) }, v[3] = {}, sum = 0;
        for (int k = 0; k < 4; ++k) if (e[k]->ok) { float m = 1 / q[k]; sum += m; for (int c = 0; c < 3; ++c) v[c] += e[k]->c[c] * m; } BYTE* o = b.raw + (y * b.w + x) * 4; for (int c = 0; c < 3; ++c) o[c] = sum > 0 ? BYTE(v[c] / sum + .5f) : 40; }
}
// true: goruntu degisti
static bool grab(Back& b, const RECT& r, const RECT* hole, float scale) {
    int w = std::max(2, int(r.right - r.left) / 2), h = std::max(2, int(r.bottom - r.top) / 2); if (!b.dc) b.dc = CreateCompatibleDC(nullptr);
    if (w != b.w || h != b.h || !b.bmp) { if (b.bmp) { SelectObject(b.dc, b.old); DeleteObject(b.bmp); } b.bmp = makeDib(b.dc, w, h, &b.raw); if (!b.bmp) { b.w = b.h = 0; return false; } b.old = SelectObject(b.dc, b.bmp); b.w = w; b.h = h; b.last.clear(); }
#ifdef ISLAND_TEST
    static Bitmap* back = getenv("ISLAND_BACK") ? new Bitmap(L"Z:\\home\\claude\\back.png") : nullptr; if (back) { Graphics q(b.dc); q.DrawImage(back, Rect(0, 0, w, h), r.left, r.top, 2 * w, 2 * h, UnitPixel); } else
#endif
    { HDC s = GetDC(nullptr); SetStretchBltMode(b.dc, HALFTONE); SetBrushOrgEx(b.dc, 0, 0, nullptr); StretchBlt(b.dc, 0, 0, w, h, s, r.left, r.top, r.right - r.left, r.bottom - r.top, SRCCOPY); ReleaseDC(nullptr, s); }
    GdiFlush(); b.taken = GetTickCount64(); b.area = r; if (hole) patch(b, *hole);
    size_t n = size_t(w) * h * 4; if (b.last.size() == n && !memcmp(b.last.data(), b.raw, n)) return false;
    b.last.assign(b.raw, b.raw + n); b.soft = b.last; tmp.resize(n); const int small = std::max(1, int(1.6f * scale)), rad = std::max(2, int(9 * scale + .5f)); // uc gecis gauss egrisine cok yakindir; toplam yayilim ekranda ~18 nokta
    boxPass(b.soft.data(), tmp.data(), w, h, 4, w * 4, small); boxPass(tmp.data(), b.soft.data(), h, w, w * 4, 4, small); b.rim = b.soft;
    for (int i = 0; i < 3; ++i) { boxPass(b.soft.data(), tmp.data(), w, h, 4, w * 4, rad); boxPass(tmp.data(), b.soft.data(), h, w, w * 4, 4, rad); }
    if (dim[255] == 0) for (int i = 0; i < 256; ++i) { float l = float(i) / 255; dim[i] = i ? .42f * (1 - std::exp(-1.7f * l)) / l : .7f; }
    for (auto* v : { &b.soft, &b.rim }) for (size_t i = 0; i < n; i += 4) { float c[3] = { float((*v)[i]), float((*v)[i + 1]), float((*v)[i + 2]) }; tone(c); for (int k = 0; k < 3; ++k) (*v)[i + k] = BYTE(c[k] + .5f); }
    return true;
}
// Alinacak alan: adanin en genis hali ve cevresi. Cevre de alinir, cunku bulaniklik disaridaki renkleri iceri tasir.
static RECT around(const RECT& at, float w, float h, float scale) {
    HMONITOR mon = MonitorFromRect(&at, MONITOR_DEFAULTTONEAREST); MONITORINFO mi{ sizeof mi, {}, {}, 0 }; GetMonitorInfoW(mon, &mi); int m = int(44 * scale), mid = int(at.left + at.right) / 2, half = std::max(int(w) + 1, int(at.right - at.left)) / 2 + m;
    RECT r = { (mid - half) & ~1, at.top - m, mid + half, at.top + std::max(LONG(h), at.bottom - at.top) + m }, o; return IntersectRect(&o, &r, &mi.rcMonitor) ? o : at;
}
static RECT wide(const RECT& at, float scale) { return around(at, OPEN_W * scale, std::max(OPEN_H, openHeight(P_YOUTUBE)) * scale, scale); }

// Ekrandaki goruntu adanin son cizimiyle ayni mi? 1: ayni, -1: farkli, 0: belirsiz
static int shows(const RECT& r, const BYTE* bits, int stride) {
    int w = r.right - r.left, h = r.bottom - r.top; BYTE* p = nullptr; HDC d = CreateCompatibleDC(nullptr); HBITMAP b = makeDib(d, w, h, &p); if (!b) { DeleteDC(d); return 0; }
    HGDIOBJ o = SelectObject(d, b); HDC s = GetDC(nullptr); BitBlt(d, 0, 0, w, h, s, r.left, r.top, SRCCOPY); ReleaseDC(nullptr, s); GdiFlush(); int n = 0, same = 0; // yalniz parlak noktalar: yazi ve simgeler
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) { const BYTE *a = bits + y * stride + x * 4, *c = p + (y * w + x) * 4; if (a[3] != 255 || a[1] <= 190) continue; ++n; same += abs(a[0] - c[0]) < 12 && abs(a[1] - c[1]) < 12 && abs(a[2] - c[2]) < 12; }
    SelectObject(d, o); DeleteObject(b); DeleteDC(d); return n < 20 ? 0 : same * 10 > n * 6 ? 1 : same * 10 < n * 3 ? -1 : 0;
}
// Ada acikken arkasini almak: pencere bir an icin yalniz ekran goruntulerinden cikarilir, goze gorunen degismez. Windows 10 2004 ve ustu.
static bool peek(HWND wnd, const RECT& a, const BYTE* bits, int stride, float scale, bool& changed) {
    if (noHide) return false;
    static const bool able = [] { OSVERSIONINFOW v{}; v.dwOSVersionInfoSize = sizeof v; auto f = (LONG(WINAPI*)(OSVERSIONINFOW*))(void*)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion"); return f && !f(&v) && v.dwBuildNumber >= 19041; }();
    if (!able || !SetWindowDisplayAffinity(wnd, 0x11 /* WDA_EXCLUDEFROMCAPTURE */)) { noHide = true; return false; }
    static auto flush = (HRESULT(WINAPI*)())(void*)GetProcAddress(LoadLibraryW(L"dwmapi.dll"), "DwmFlush"); for (int i = 0; i < 3; ++i) if (!flush || FAILED(flush())) Sleep(16);
    int s = shows(a, bits, stride); bool ok = s == -1; if (ok) changed = grab(island, wide(a, scale), nullptr, scale); else if (s == 1) noHide = true;
    SetWindowDisplayAffinity(wnd, 0); return ok;
}
// Ada dururken cagrilir. true: zemin degisti, yeniden cizilmeli
bool glassTick(HWND wnd, const RECT& a, const BYTE* bits, int stride, float scale) {
    if (mode == UNKNOWN || (mode == CLEAR && !(++ticks % 40))) { int s = shows(a, bits, stride); if (s == 1) { mode = SELF; clears = 0; } else if (s == -1 && mode == UNKNOWN && ++clears >= 3) mode = CLEAR; }
    if (mode == CLEAR) return grab(island, wide(a, scale), nullptr, scale);
    HWND f = GetForegroundWindow(); if (float(a.bottom - a.top) < OPEN_H * scale / 2) { rough = false; behind = f; switched = 0; return grab(island, wide(a, scale), &a, scale); }
    if (f && f != wnd && f != behind) { behind = f; switched = GetTickCount64(); } // acikken arkadaki pencere degisti: acilisi bitince bir kez bakilir
    if (mode != SELF || !(rough || (switched && GetTickCount64() - switched > 500))) return false;
    bool changed = false; rough = false; switched = 0; peek(wnd, a, bits, stride, scale, changed); return changed;
}

static inline void sample(const std::vector<BYTE>& v, int capW, int capH, float x, float y, float* o) {
    x = std::clamp(x, 0.f, float(capW - 1)); y = std::clamp(y, 0.f, float(capH - 1)); int x0 = int(x), y0 = int(y), x1 = std::min(x0 + 1, capW - 1), y1 = std::min(y0 + 1, capH - 1); float u = x - float(x0), t = y - float(y0);
    const BYTE *a = &v[(y0 * capW + x0) * 4], *b = &v[(y0 * capW + x1) * 4], *c = &v[(y1 * capW + x0) * 4], *d = &v[(y1 * capW + x1) * 4];
    for (int i = 0; i < 3; ++i) o[i] = (a[i] * (1 - u) + b[i] * u) * (1 - t) + (c[i] * (1 - u) + d[i] * u) * t;
}
// Zemini cizer. wnd: ada penceresi; menu icin bostur, menu acilmadan once ekranda ne varsa onu alir.
void glassDraw(BYTE* bits, int w, int h, int stride, const RECT& at, HWND wnd, float radius, float scale) {
#ifdef ISLAND_TEST
    LARGE_INTEGER t0, t1, fq; QueryPerformanceCounter(&t0);
#endif
    Back& bk = wnd ? island : menu; const RECT& area = bk.area;
    if (!wnd) grab(bk, around(at, 0, 0, scale), nullptr, scale);
    else { bool in = bk.taken && at.left >= area.left && at.top >= area.top && at.right <= area.right && at.bottom <= area.bottom; RECT now; if (!in || (mode == CLEAR && GetTickCount64() - bk.taken > 120)) { GetWindowRect(wnd, &now); rough = mode != CLEAR && float(now.bottom - now.top) >= OPEN_H * scale / 2; grab(bk, wide(at, scale), mode == CLEAR || !IsWindowVisible(wnd) ? nullptr : &now, scale); } }
    const std::vector<BYTE>&soft = bk.soft, &crisp = bk.rim; const int capW = bk.w, capH = bk.h;
    bool see = !soft.empty(); float ox = float(at.left - area.left), oy = float(at.top - area.top), hx = float(w) / 2, hy = float(h) / 2, r = std::min(radius, std::min(hx, hy)), bezel = std::min(r, 18 * scale), push = 26 * scale, rim = 1.3f * scale;
    const float ta = ui.tintA; const int ti = int(ta * 256); const float tc[3] = { ui.tint[2], ui.tint[1], ui.tint[0] }; // kapak rengi cama vurur
    for (int y = 0; y < h; ++y) {
        BYTE* o = bits + y * stride; float py = float(y) + .5f - hy, qy = std::fabs(py) - (hy - r);
        // Icte kirilma yok: hazir goruntu dogrudan iki kat buyutulur
        int in0 = w, in1 = 0, sy = y + int(oy); if (see && float(y) > bezel && float(y) < float(h) - bezel - 1) { in0 = int(std::ceil(bezel)) + 1; in1 = w - in0; }
        const BYTE *ra = nullptr, *rb = nullptr; if (see) { ra = &soft[size_t(std::clamp(sy >> 1, 0, capH - 1)) * capW * 4]; rb = &soft[size_t(std::clamp((sy + 1) >> 1, 0, capH - 1)) * capW * 4]; }
        for (int x = 0; x < w; ++x, o += 4) {
            if (x >= in0 && x < in1) { int gx = x + int(ox), a = std::clamp(gx >> 1, 0, capW - 1) * 4, b = std::clamp((gx + 1) >> 1, 0, capW - 1) * 4; for (int i = 0; i < 3; ++i) { int v = (ra[a + i] + ra[b + i] + rb[a + i] + rb[b + i] + 2) >> 2; o[i] = BYTE((v * (256 - ti) + int(tc[i]) * ti) >> 8); } o[3] = 255; continue; }
            float px = float(x) + .5f - hx, qx = std::fabs(px) - (hx - r), d, nx, ny; // d: kenara uzaklik (icerde pozitif), n: disa bakan yon
            if (qx > 0 && qy > 0) { float l = std::sqrt(qx * qx + qy * qy); d = r - l; nx = qx / l; ny = qy / l; } else if (qx > qy) { d = r - qx; nx = 1; ny = 0; } else { d = r - qy; nx = 0; ny = 1; }
            float cover = std::clamp(d + .5f, 0.f, 1.f); if (cover <= 0) { *(DWORD*)o = 0; continue; }
            if (px < 0) nx = -nx;
            if (py < 0) ny = -ny;
            float t = std::clamp(1 - d / bezel, 0.f, 1.f), c[3], alpha = 1;
            if (see) {
                float k = t * t * t * push, sx = (float(x) - nx * k + ox) / 2, sy = (float(y) - ny * k + oy) / 2; sample(soft, capW, capH, sx, sy, c);
                if (t > .02f) { float e[3]; sample(crisp, capW, capH, sx, sy, e); float m = t * t * .5f; for (int i = 0; i < 3; ++i) c[i] += (e[i] - c[i]) * m; } // kenarda daha net
            } else { c[0] = 34; c[1] = 30; c[2] = 30; alpha = .72f; }
            for (int i = 0; i < 3; ++i) c[i] += (tc[i] - c[i]) * ta;
            float light = -(nx * .55f + ny * .83f), glow = t * t * (.05f + .09f * std::max(light, 0.f)), edge = std::clamp(1 - d / rim, 0.f, 1.f) * (.28f + .6f * light * light), up = std::min(.85f, glow + edge); // isik sol ustten, karsi kenarda yansir
            alpha = std::min(1.f, alpha + up) * cover; for (int i = 0; i < 3; ++i) o[i] = BYTE(std::clamp(c[i] + (255 - c[i]) * up, 0.f, 255.f) * alpha); o[3] = BYTE(255 * alpha + .5f);
        }
    }
#ifdef ISLAND_TEST
    QueryPerformanceCounter(&t1); QueryPerformanceFrequency(&fq); fprintf(stderr, "cam %dx%d %.2f ms\n", w, h, double(t1.QuadPart - t0.QuadPart) * 1000 / double(fq.QuadPart)); fflush(stderr);
#endif
}
