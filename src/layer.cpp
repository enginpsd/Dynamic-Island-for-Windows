// Animasyon kareleri: hazir katmanlar kaydirilip karistirilir. Burada yazi ya da GDI+ yok; yalniz bellek islemi.
#include "ui.h"
#include <emmintrin.h>

// Onceden carpilmis iki resmi ust uste koyar. k: 0..256 saydamlik
static inline void rowOver(DWORD* d, const DWORD* s, int n, int k) {
    const __m128i zero = _mm_setzero_si128(), kk = _mm_set1_epi16(short(k)), full = _mm_set1_epi16(255), half = _mm_set1_epi16(128); int i = 0;
    for (; i + 4 <= n; i += 4) {
        __m128i a = _mm_loadu_si128((const __m128i*)(s + i)); if (_mm_movemask_epi8(_mm_cmpeq_epi32(a, zero)) == 0xFFFF) continue;
        __m128i b = _mm_loadu_si128((const __m128i*)(d + i)), al = _mm_unpacklo_epi8(a, zero), ah = _mm_unpackhi_epi8(a, zero), bl = _mm_unpacklo_epi8(b, zero), bh = _mm_unpackhi_epi8(b, zero);
        if (k < 256) { al = _mm_srli_epi16(_mm_mullo_epi16(al, kk), 8); ah = _mm_srli_epi16(_mm_mullo_epi16(ah, kk), 8); }
        auto mix = [&](__m128i x, __m128i y) { __m128i t = _mm_shufflehi_epi16(_mm_shufflelo_epi16(x, 0xFF), 0xFF); y = _mm_add_epi16(_mm_mullo_epi16(y, _mm_sub_epi16(full, t)), half); y = _mm_srli_epi16(_mm_add_epi16(y, _mm_srli_epi16(y, 8)), 8); return _mm_add_epi16(x, y); };
        _mm_storeu_si128((__m128i*)(d + i), _mm_packus_epi16(mix(al, bl), mix(ah, bh)));
    }
    for (; i < n; ++i) { DWORD a = s[i], b = d[i], o = 0; if (!a) continue; int t = int(a >> 24) * k >> 8; for (int c = 0; c < 32; c += 8) { int x = int(a >> c & 255) * k >> 8, y = int(b >> c & 255) * (255 - t) + 128; o |= DWORD(std::min(255, x + ((y + (y >> 8)) >> 8))) << c; } d[i] = o; }
}
// Katmani (x, y) noktasina koyar. Adanin yuvarlak kenarindan ve verilen dikey seritten disari tasmaz.
void layerOver(BYTE* bits, int w, int h, int stride, const Layer& l, int x, int y, float a, float radius, int inset, int left, int right) {
    int k = int(a * 256 + .5f); if (k <= 0 || !l.w) return;
    int y0 = std::max(inset, y), y1 = std::min(h - inset, y + l.h); radius = std::min(radius, float(std::min(w, h)) / 2);
    for (int j = y0; j < y1; ++j) {
        float e = std::max(radius - (float(j) + .5f), float(j) + .5f - (float(h) - radius)); int in = inset; if (e > 0) in = std::max(in, int(std::ceil(radius - std::sqrt(std::max(0.f, radius * radius - e * e)))) + inset);
        int x0 = std::max({ in, x, left }), x1 = std::min({ w - in, x + l.w, right }); if (x1 > x0) rowOver((DWORD*)(bits + j * stride) + x0, l.px.data() + size_t(j - y) * l.w + (x0 - x), x1 - x0, std::min(k, 256));
    }
}
// Duz renkli zemin ve ince kenar cizgisi. Kose yumusatmasi uzakliktan hesaplanir.
void islandGround(BYTE* bits, int w, int h, int stride, const float* rgb, float radius, float scale) {
    float R = std::min(radius, float(std::min(w, h)) / 2); const bool pale = rgb[0] * .3f + rgb[1] * .59f + rgb[2] * .11f > 150; const float edge = pale ? .16f : .14f, line = pale ? 0.f : 255.f; int n = std::min(int(std::ceil(R + scale)) + 1, (h + 1) / 2);
    auto shade = [&](float s) { // s: dis kenardan iceri uzaklik (piksel)
        float f = std::clamp(s - scale / 2 + .5f, 0.f, 1.f), p = (std::clamp(s + .5f, 0.f, 1.f) - std::clamp(s - scale + .5f, 0.f, 1.f)) * edge; DWORD o = DWORD((f * (1 - p) + p) * 255 + .5f) << 24;
        for (int i = 0; i < 3; ++i) o |= DWORD((rgb[i] * f * (1 - p)) + line * p + .5f) << (16 - 8 * i); return o;
    };
    static std::vector<DWORD> row; row.resize(size_t(w)); int cols = std::min(int(std::ceil(R + scale)) + 1, (w + 1) / 2);
    auto fill = [&](float cy, bool corner) { for (int x = 0; x < cols; ++x) { float cx = float(x) + .5f, s = std::min(cx, cy); if (corner && cx < R && cy < R) s = R - std::sqrt((R - cx) * (R - cx) + (R - cy) * (R - cy)); row[size_t(x)] = row[size_t(w - 1 - x)] = shade(s); } DWORD mid = shade(cy); for (int x = cols; x < w - cols; ++x) row[size_t(x)] = mid; };
    for (int y = 0; y < n; ++y) { fill(float(y) + .5f, true); memcpy(bits + y * stride, row.data(), size_t(w) * 4); memcpy(bits + (h - 1 - y) * stride, row.data(), size_t(w) * 4); }
    if (h > 2 * n) { fill(R + scale * 2 + 2, false); for (int y = n; y < h - n; ++y) memcpy(bits + y * stride, row.data(), size_t(w) * 4); }
}
