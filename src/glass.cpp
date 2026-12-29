// "Sivi Cam" temasi: adanin arkasindaki ekran goruntusu alinir, bulandirilir, kenarlarda mercek gibi kirilir, ustune isik cizgisi eklenir.
// Hepsi islemcide ve yari cozunurlukte. Goruntu yalniz bellekte islenir; diske yazilmaz, hicbir yere gonderilmez.
#include "ui.h"

static HDC dc; static HBITMAP bmp; static HGDIOBJ old; static BYTE* raw; static int capW, capH; // yari boy goruntu
static RECT area; static ULONGLONG taken; static std::vector<BYTE> soft, last, tmp; static float dim[256]; static bool blind, probed; // dim: parlakliga gore kisma

void glassFree() { if (bmp) { SelectObject(dc, old); DeleteObject(bmp); bmp = nullptr; } if (dc) { DeleteDC(dc); dc = nullptr; } capW = capH = 0; taken = 0; probed = false; for (auto* v : { &soft, &last, &tmp }) std::vector<BYTE>().swap(*v); }

static HBITMAP makeDib(HDC d, int w, int h, BYTE** p) { BITMAPINFO bi{}; bi.bmiHeader = { sizeof(BITMAPINFOHEADER), w, -h, 1, 32, BI_RGB, 0, 0, 0, 0, 0 }; return CreateDIBSection(d, &bi, DIB_RGB_COLORS, (void**)p, nullptr, 0); }
// Parlak zemin kisilir, renk biraz canlandirilir: beyaz yazi hep okunur
static inline void tone(float* c) { float l = c[0] * .11f + c[1] * .59f + c[2] * .3f, f = dim[std::min(255, int(l))]; for (int i = 0; i < 3; ++i) c[i] = std::clamp((l + (c[i] - l) * 1.35f) * f + 13, 0.f, 255.f); }
static void boxPass(const BYTE* s, BYTE* d, int n, int lines, int step, int jump, int r) { // bir yonde kayan ortalama
    int k = 2 * r + 1;
    for (int l = 0; l < lines; ++l) { const BYTE* a = s + l * jump; BYTE* b = d + l * jump;
        for (int c = 0; c < 3; ++c) { int sum = 0; for (int i = -r; i <= r; ++i) sum += a[std::clamp(i, 0, n - 1) * step + c];
            for (int i = 0; i < n; ++i) { b[i * step + c] = BYTE(sum / k); sum += a[std::min(i + r + 1, n - 1) * step + c] - a[std::max(i - r, 0) * step + c]; } } }
}
// true: goruntu degisti
static bool grab(const RECT& r, float scale) {
    int w = std::max(2, int(r.right - r.left) / 2), h = std::max(2, int(r.bottom - r.top) / 2); if (!dc) dc = CreateCompatibleDC(nullptr);
    if (w != capW || h != capH || !bmp) { if (bmp) { SelectObject(dc, old); DeleteObject(bmp); } bmp = makeDib(dc, w, h, &raw); if (!bmp) return false; old = SelectObject(dc, bmp); capW = w; capH = h; last.clear(); }
#ifdef ISLAND_TEST
    static Bitmap* back = getenv("ISLAND_BACK") ? new Bitmap(L"Z:\\home\\claude\\back.png") : nullptr; if (back) { Graphics q(dc); q.DrawImage(back, Rect(0, 0, w, h), r.left, r.top, 2 * w, 2 * h, UnitPixel); } else
#endif
    { HDC s = GetDC(nullptr); SetStretchBltMode(dc, HALFTONE); SetBrushOrgEx(dc, 0, 0, nullptr); StretchBlt(dc, 0, 0, w, h, s, r.left, r.top, r.right - r.left, r.bottom - r.top, SRCCOPY); ReleaseDC(nullptr, s); } // CAPTUREBLT yok: katmanli pencereler, yani adanin kendisi alinmaz
    GdiFlush(); taken = GetTickCount64(); area = r; size_t n = size_t(w) * h * 4; if (last.size() == n && !memcmp(last.data(), raw, n)) return false;
    last.assign(raw, raw + n); soft = last; tmp.resize(n); int rad = std::max(1, int(3.8f * scale));
    for (int i = 0; i < 3; ++i) { boxPass(soft.data(), tmp.data(), w, h, 4, w * 4, rad); boxPass(tmp.data(), soft.data(), h, w, w * 4, 4, rad); }
    if (dim[255] == 0) for (int i = 0; i < 256; ++i) { float l = float(i) / 255; dim[i] = i ? .42f * (1 - std::exp(-1.7f * l)) / l : .7f; }
    for (size_t i = 0; i < n; i += 4) { float c[3] = { float(soft[i]), float(soft[i + 1]), float(soft[i + 2]) }; tone(c); for (int k = 0; k < 3; ++k) soft[i + k] = BYTE(c[k]); }
    return true;
}
bool glassRefresh(const RECT& r, float scale) { return !blind && grab(r, scale); }

// Bazi sistemlerde yakalanan goruntude ada da cikar; o zaman cam kendini bulandirir. Ekrandakiyle son cizim karsilastirilip anlasilir.
void glassProbe(const RECT& r, const BYTE* bits, int stride) {
    if (probed || blind) return;
    probed = true; int w = r.right - r.left, h = r.bottom - r.top; BYTE* p = nullptr; HDC d = CreateCompatibleDC(nullptr); HBITMAP b = makeDib(d, w, h, &p); if (!b) { DeleteDC(d); return; }
    HGDIOBJ o = SelectObject(d, b); HDC s = GetDC(nullptr); BitBlt(d, 0, 0, w, h, s, r.left, r.top, SRCCOPY); ReleaseDC(nullptr, s); GdiFlush(); int n[2] = {}, same[2] = {};
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) { const BYTE *a = bits + y * stride + x * 4, *c = p + (y * w + x) * 4; if (a[3] != 255) continue; int k = a[1] > 190; ++n[k]; same[k] += abs(a[0] - c[0]) < 9 && abs(a[1] - c[1]) < 9 && abs(a[2] - c[2]) < 9; }
    SelectObject(d, o); DeleteObject(b); DeleteDC(d);
#ifndef ISLAND_TEST
    blind = n[0] > 50 && n[1] > 20 && same[0] * 10 > n[0] * 9 && same[1] * 10 > n[1] * 9;
#endif
}

static inline void sample(const std::vector<BYTE>& v, float x, float y, float* o) {
    x = std::clamp(x, 0.f, float(capW - 1)); y = std::clamp(y, 0.f, float(capH - 1)); int x0 = int(x), y0 = int(y), x1 = std::min(x0 + 1, capW - 1), y1 = std::min(y0 + 1, capH - 1); float u = x - float(x0), t = y - float(y0);
    const BYTE *a = &v[(y0 * capW + x0) * 4], *b = &v[(y0 * capW + x1) * 4], *c = &v[(y1 * capW + x0) * 4], *d = &v[(y1 * capW + x1) * 4];
    for (int i = 0; i < 3; ++i) o[i] = (a[i] * (1 - u) + b[i] * u) * (1 - t) + (c[i] * (1 - u) + d[i] * u) * t;
}
// Adanin zeminini cizer. want: animasyon boyunca gereken en genis alan; goruntu onun icin bir kez alinir.
void glassDraw(BYTE* bits, int w, int h, int stride, const RECT& at, const RECT& want, float radius, float scale) {
#ifdef ISLAND_TEST
    LARGE_INTEGER t0, t1, fq; QueryPerformanceCounter(&t0);
#endif
    if (!blind) { bool inside = taken && at.left >= area.left && at.top >= area.top && at.right <= area.right && at.bottom <= area.bottom; if (!inside || GetTickCount64() - taken > 120) grab(want, scale); }
    bool see = !blind && !soft.empty(); float ox = float(at.left - area.left), oy = float(at.top - area.top), hx = float(w) / 2, hy = float(h) / 2, r = std::min(radius, std::min(hx, hy)), bezel = std::min(r, 18 * scale), push = 26 * scale, rim = 1.3f * scale;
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
                float k = t * t * t * push, sx = (float(x) - nx * k + ox) / 2, sy = (float(y) - ny * k + oy) / 2; sample(soft, sx, sy, c);
                if (t > .02f) { float e[3]; sample(last, sx, sy, e); tone(e); float m = t * .65f; for (int i = 0; i < 3; ++i) c[i] += (e[i] - c[i]) * m; } // kenarda daha net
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
