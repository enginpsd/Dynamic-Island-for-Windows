// Kucuk QR kod ureticisi: bayt kipi, M duzeyi hata duzeltme, surum 1-6 (en cok 106 karakter). ISO/IEC 18004.
#include "ui.h"

static BYTE mul(BYTE a, BYTE b) { int r = 0; for (int i = 7; i >= 0; --i) { r = (r << 1) ^ ((r >> 7) * 0x11D); if (b >> i & 1) r ^= a; } return BYTE(r); }
static std::vector<BYTE> parity(const std::vector<BYTE>& d, int n) { // Reed-Solomon kalani
    std::vector<BYTE> g(size_t(n), 0), r(size_t(n), 0); g.back() = 1; BYTE root = 1;
    for (int i = 0; i < n; ++i) { for (int j = 0; j < n; ++j) { g[size_t(j)] = mul(g[size_t(j)], root); if (j + 1 < n) g[size_t(j)] ^= g[size_t(j + 1)]; } root = mul(root, 2); }
    for (BYTE b : d) { BYTE f = b ^ r[0]; r.erase(r.begin()); r.push_back(0); for (int j = 0; j < n; ++j) r[size_t(j)] ^= mul(g[size_t(j)], f); }
    return r;
}
struct Grid {
    int n; std::vector<char> on, fixed; Grid(int n) : n(n), on(size_t(n * n), 0), fixed(size_t(n * n), 0) {}
    char& at(int x, int y) { return on[size_t(y * n + x)]; } void set(int x, int y, bool v) { if (x < 0 || y < 0 || x >= n || y >= n) return; at(x, y) = v; fixed[size_t(y * n + x)] = 1; }
    void finder(int cx, int cy) { for (int dy = -4; dy <= 4; ++dy) for (int dx = -4; dx <= 4; ++dx) { int d = std::max(std::abs(dx), std::abs(dy)); set(cx + dx, cy + dy, d != 2 && d != 4); } }
    void format(int mask) { // M duzeyi = 00
        int rem = mask; for (int i = 0; i < 10; ++i) rem = (rem << 1) ^ ((rem >> 9) * 0x537); int b = (mask << 10 | rem) ^ 0x5412; auto bit = [&](int i) { return (b >> i & 1) != 0; };
        for (int i = 0; i <= 5; ++i) set(8, i, bit(i)); set(8, 7, bit(6)); set(8, 8, bit(7)); set(7, 8, bit(8)); for (int i = 9; i < 15; ++i) set(14 - i, 8, bit(i));
        for (int i = 0; i < 8; ++i) set(n - 1 - i, 8, bit(i)); for (int i = 8; i < 15; ++i) set(8, n - 15 + i, bit(i)); set(8, n - 8, true);
    }
    void flip(int m) { for (int y = 0; y < n; ++y) for (int x = 0; x < n; ++x) { if (fixed[size_t(y * n + x)]) continue; bool f = false; switch (m) { case 0: f = (x + y) % 2 == 0; break; case 1: f = y % 2 == 0; break; case 2: f = x % 3 == 0; break; case 3: f = (x + y) % 3 == 0; break; case 4: f = (x / 3 + y / 2) % 2 == 0; break; case 5: f = x * y % 2 + x * y % 3 == 0; break; case 6: f = (x * y % 2 + x * y % 3) % 2 == 0; break; default: f = ((x + y) % 2 + x * y % 3) % 2 == 0; } if (f) at(x, y) ^= 1; } }
    int cost() { // okunmasi zor desenler puan toplar
        int p = 0, dark = 0; for (int k = 0; k < 2; ++k) for (int a = 0; a < n; ++a) { int run = 0; char last = 2; unsigned h = 0; for (int b = 0; b < n; ++b) { char v = k ? at(a, b) : at(b, a); if (v == last) { if (++run == 5) p += 3; else if (run > 5) ++p; } else { last = v; run = 1; } h = (h << 1 | unsigned(v)) & 0x7FF; if (b >= 10 && (h == 0x5D0 || h == 0x05D)) p += 40; if (!k) dark += v; } }
        for (int y = 0; y + 1 < n; ++y) for (int x = 0; x + 1 < n; ++x) if (at(x, y) == at(x + 1, y) && at(x, y) == at(x, y + 1) && at(x, y) == at(x + 1, y + 1)) p += 3;
        return p + std::abs(dark * 20 - n * n * 10) / (n * n) * 10;
    }
};
// Donus: kenar uzunlugu; 0: metin sigmadi
int qrMake(const std::string& s, std::vector<char>& out) {
    static const struct { int data, ec, blocks; } V[] = { { 16, 10, 1 }, { 28, 16, 1 }, { 44, 26, 1 }, { 64, 18, 2 }, { 86, 24, 2 }, { 108, 16, 4 } };
    int v = 0; while (v < 6 && int(s.size()) > V[v].data - 2) ++v; if (v == 6) return 0; auto& t = V[v]; ++v;
    std::vector<BYTE> d; d.push_back(BYTE(0x40 | s.size() >> 4)); BYTE carry = BYTE(s.size() << 4); for (char c : s) { d.push_back(BYTE(carry | BYTE(c) >> 4)); carry = BYTE(BYTE(c) << 4); } d.push_back(carry); // 4 bit kip, 8 bit uzunluk, veri, 4 bit bitis
    for (BYTE f = 0xEC; int(d.size()) < t.data; f ^= 0xFD) d.push_back(f);
    std::vector<std::vector<BYTE>> a, e; int each = t.data / t.blocks; for (int i = 0; i < t.blocks; ++i) { a.emplace_back(d.begin() + i * each, d.begin() + (i + 1) * each); e.push_back(parity(a.back(), t.ec)); }
    std::vector<BYTE> all; for (int i = 0; i < each; ++i) for (auto& b : a) all.push_back(b[size_t(i)]); for (int i = 0; i < t.ec; ++i) for (auto& b : e) all.push_back(b[size_t(i)]);
    Grid g(17 + 4 * v); int n = g.n; for (int i = 0; i < n; ++i) { g.set(6, i, i % 2 == 0); g.set(i, 6, i % 2 == 0); } g.finder(3, 3); g.finder(n - 4, 3); g.finder(3, n - 4);
    if (v > 1) for (int dy = -2; dy <= 2; ++dy) for (int dx = -2; dx <= 2; ++dx) g.set(n - 7 + dx, n - 7 + dy, std::max(std::abs(dx), std::abs(dy)) != 1); g.format(0);
    size_t i = 0; for (int r = n - 1; r >= 1; r -= 2) { if (r == 6) r = 5; for (int k = 0; k < n; ++k) for (int j = 0; j < 2; ++j) { int x = r - j, y = (r + 1) & 2 ? k : n - 1 - k; if (!g.fixed[size_t(y * n + x)] && i < all.size() * 8) { g.at(x, y) = char(all[i >> 3] >> (7 - (i & 7)) & 1); ++i; } } }
    int best = 0, least = 1 << 30; for (int m = 0; m < 8; ++m) { g.flip(m); g.format(m); int c = g.cost(); if (c < least) { least = c; best = m; } g.flip(m); } g.flip(best); g.format(best);
    out = g.on; return n;
}
