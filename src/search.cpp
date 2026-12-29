// Arama: uygulamalar, hesap ve doviz. Uygulama listesi yalniz arama acilinca hazirlanir; kur gerektiginde alinir ve alti saat saklanir.
#include "ui.h"
#include "json.h"
#include <shlobj.h>
#include <shobjidl.h>
#include <map>
#include <set>
#include <cwctype>

static std::vector<AppItem> all; static ULONGLONG listAt; static volatile LONG listing, fetching, painting;
static std::map<wstring, Bitmap*> icons; static std::set<wstring> asked; static SRWLOCK lock = SRWLOCK_INIT; static std::vector<wstring> want;
static const wchar_t* CODES[] = { L"TRY", L"USD", L"EUR", L"GBP", L"JPY", L"CHF", L"CAD", L"AUD", L"CNY", L"SEK", L"NOK", L"DKK", L"PLN", L"RON", L"HUF", L"CZK", L"INR", L"KRW", L"BRL", L"ZAR", L"MXN", L"SGD", L"HKD", L"NZD", L"THB", L"ILS", L"ISK", L"IDR", L"MYR", L"PHP" };
struct Rates { std::map<wstring, double> v; wstring date; ULONGLONG at = 0; bool bad = false; }; static Rates rates;

// Turkce harfler sade karsiliklarina iner: "cizim" yazinca "Çizim" bulunur
wstring fold(wstring s) {
    static const wchar_t A[] = L"ıİşŞçÇğĞüÜöÖâÂîÎéÉáÁàÀãÃäÄåÅèÈêÊëËíÍìÌïÏóÓòÒôÔõÕúÚùÙûÛñÑəƏ", B[] = L"iissccgguuooaaiieeaaaaaaaaaaeeeeeeiiiiiioooooooouuuuuunnee"; for (auto& c : s) if (const wchar_t* p = wcschr(A, c)) c = B[p - A]; if (!s.empty()) CharLowerW(&s[0]); return s;
}
static wstring trim(const wstring& s) { size_t a = s.find_first_not_of(L" \t"), b = s.find_last_not_of(L" \t"); return a == wstring::npos ? L"" : s.substr(a, b - a + 1); }

// ---- sayilar ----
static bool number(const wstring& s, size_t& i, double& out) { // 1.250,50 ve 1,250.50 ikisi de olur
    size_t a = i; while (i < s.size() && (iswdigit(s[i]) || ((s[i] == L'.' || s[i] == L',') && i + 1 < s.size() && iswdigit(s[i + 1])))) ++i; if (i == a) return false;
    wstring t = s.substr(a, i - a); size_t dot = t.rfind(L'.'), com = t.rfind(L','); wchar_t dec = 0;
    if (dot != wstring::npos && com != wstring::npos) dec = dot > com ? L'.' : L','; else if (dot != wstring::npos || com != wstring::npos) { wchar_t c = dot != wstring::npos ? L'.' : L','; size_t p = t.find(c); bool many = t.find(c, p + 1) != wstring::npos, three = t.size() - p == 4 && p <= 3 && t[0] != L'0'; dec = many || (three && c == (lang() == LNG_EN ? L',' : L'.')) ? 0 : c; }
    wstring c; for (wchar_t k : t) if (iswdigit(k)) c += k; else if (k == dec) c += L'.'; out = wcstod(c.c_str(), nullptr); return true;
}
static wstring show(double v, int most) {
    wchar_t b[64]; swprintf(b, 64, L"%.*f", most, std::fabs(v)); wstring s = b; size_t p = s.find(L'.'); wstring f = p == wstring::npos ? L"" : s.substr(p + 1); if (p != wstring::npos) s.resize(p); if (most != 2) while (!f.empty() && f.back() == L'0') f.pop_back();
    for (int i = int(s.size()) - 3; i > 0; i -= 3) s.insert(size_t(i), 1, thousands()); return (v < 0 && (s != L"0" || !f.empty()) ? L"-" : L"") + s + (f.empty() ? L"" : wstring(1, decimal()) + f);
}
struct Calc { // + - * / ^ % ve parantez
    wstring s; size_t i = 0; bool ok = true, op = false, pct = false; int depth = 0;
    wchar_t at() const { return i < s.size() ? s[i] : 0; }
    double atom() { pct = false; if (++depth > 40) { ok = false; return 0; } double v = 0; if (at() == L'-') { ++i; v = -atom(); --depth; return v; } if (at() == L'(') { ++i; v = sum(); if (at() == L')') ++i; else ok = false; } else if (!number(s, i, v)) ok = false; pct = false; while (at() == L'%') { ++i; v /= 100; pct = op = true; } --depth; return v; }
    double power() { double v = atom(); if (at() == L'^') { ++i; op = true; v = std::pow(v, power()); pct = false; } return v; }
    double term() { double v = power(); for (;;) { wchar_t c = at(); if (c != L'*' && c != L'/') return v; bool was = pct; (void)was; ++i; op = true; double r = power(); if (c == L'/' && r == 0) { ok = false; return 0; } v = c == L'*' ? v * r : v / r; pct = false; } }
    double sum() { double v = term(); for (;;) { wchar_t c = at(); if (c != L'+' && c != L'-') return v; ++i; op = true; double r = term(); if (pct) r *= v; /* 200 + %15 */ v = c == L'+' ? v + r : v - r; pct = false; } }
};
static bool calculate(const wstring& q, double& out) {
    Calc c; for (size_t i = 0; i < q.size(); ++i) { wchar_t k = q[i]; if (k == L' ' || k == L'=') continue; c.s += k == L'x' || k == L'X' || k == L'×' ? L'*' : k == L'÷' || k == L':' ? L'/' : k == L'−' ? L'-' : k; }
    for (size_t p = 0; (p = c.s.find(L'%', p)) != wstring::npos; ++p) if (p + 1 < c.s.size() && iswdigit(c.s[p + 1])) { size_t e = p + 1; while (e < c.s.size() && (iswdigit(c.s[e]) || c.s[e] == L',' || c.s[e] == L'.')) ++e; bool of = p && (iswdigit(c.s[p - 1]) || c.s[p - 1] == L')'); wstring n = (of ? L"*" : L"") + c.s.substr(p + 1, e - p - 1) + L"%"; c.s = c.s.substr(0, p) + n + c.s.substr(e); p += n.size() - 1; } // %15 -> 15%, 200 %15 -> 200*15%
    if (c.s.empty()) return false; out = c.sum(); return c.ok && c.op && c.i == c.s.size() && std::isfinite(out);
}

// ---- doviz ----
static wstring code(const wstring& w) {
    static const struct { const wchar_t *w, *c; } N[] = { { L"dolar", L"USD" }, { L"dollar", L"USD" }, { L"dollars", L"USD" }, { L"$", L"USD" }, { L"euro", L"EUR" }, { L"avro", L"EUR" }, { L"euros", L"EUR" }, { L"€", L"EUR" }, { L"sterlin", L"GBP" }, { L"pound", L"GBP" }, { L"pounds", L"GBP" }, { L"£", L"GBP" }, { L"tl", L"TRY" }, { L"lira", L"TRY" }, { L"₺", L"TRY" }, { L"yen", L"JPY" }, { L"frank", L"CHF" }, { L"yuan", L"CNY" }, { L"dolares", L"USD" }, { L"dollaro", L"USD" }, { L"dollari", L"USD" }, { L"доллар", L"USD" }, { L"доллара", L"USD" }, { L"долларов", L"USD" }, { L"евро", L"EUR" }, { L"libras", L"GBP" }, { L"livre", L"GBP" }, { L"livres", L"GBP" }, { L"pfund", L"GBP" }, { L"franken", L"CHF" }, { L"лир", L"TRY" }, { L"liras", L"TRY" } };
    for (auto& n : N) if (w == n.w) return n.c;
    wstring u = w; if (!u.empty()) CharUpperW(&u[0]); for (auto c : CODES) if (u == c) return c; return L"";
}
static DWORD WINAPI rateThread(void*) {
    auto* r = new Rates; { Net net; std::string b; if (net.get(L"https://api.frankfurter.dev/v1/latest?base=USD", b)) { J j(b.c_str()), v = j["rates"]; r->date = j["date"].str(); r->v[L"USD"] = 1; for (auto c : CODES) { char k[4] = { char(c[0]), char(c[1]), char(c[2]), 0 }; if (double x = v[k].num()) r->v[c] = x; } } }
    r->bad = r->v.size() < 3; r->at = GetTickCount64(); if (!PostMessageW(gWnd, WM_SEARCH, 1, LPARAM(r))) delete r;
    return 0;
}
static bool money(const wstring& q, std::vector<Result>& out) {
    wstring f = fold(q); size_t i = 0; std::vector<wstring> w; double n = 0; bool have = false;
    while (i < f.size()) { if (f[i] == L' ') { ++i; continue; } double v; if (iswdigit(f[i])) { if (!number(f, i, v) || have) return false; n = v; have = true; continue; } if (wcschr(L"$€£₺", f[i])) { w.push_back(wstring(1, f[i++])); continue; } size_t a = i; while (i < f.size() && iswalpha(f[i])) ++i; if (i == a) return false; wstring t = f.substr(a, i - a); if (t != L"to" && t != L"in" && t != L"kac" && t != L"ne" && t != L"kadar" && t != L"a" && t != L"en" && t != L"em" && t != L"zu" && t != L"nach" && t != L"в") w.push_back(t); }
    if (w.empty() || w.size() > 2) return false; wstring a = code(w[0]), b = w.size() > 1 ? code(w[1]) : L""; if (a.empty() || (w.size() > 1 && b.empty())) return false; if (!have) n = 1;
    if (rates.v.empty() || GetTickCount64() - rates.at > (rates.bad ? 30000u : 21600000u)) if (!InterlockedExchange(&fetching, 1)) { HANDLE h = CreateThread(nullptr, 256 << 10, rateThread, nullptr, STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr); if (h) CloseHandle(h); else fetching = 0; }
    if (rates.v.size() < 3) { out.push_back({ RES_NOTE, rates.bad ? tr(L"Kur alınamadı") : tr(L"Kur alınıyor"), L"", L"" }); return true; }
    std::vector<wstring> to; if (!b.empty()) to.push_back(b); else { wchar_t l[10] = L""; GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_SINTLSYMBOL, l, 10); wstring home = code(fold(wstring(l).substr(0, 3))); if (home.empty() || lang() == LNG_TR) home = L"TRY"; if (a != home) to.push_back(home); for (auto c : { L"USD", L"EUR" }) if (to.size() < 2 && a != c && home != c && a == home) to.push_back(c); }
    for (auto& t : to) { auto x = rates.v.find(a), y = rates.v.find(t); if (x == rates.v.end() || y == rates.v.end()) continue; double v = n / x->second * y->second; out.push_back({ RES_COPY, show(n, 4) + L" " + a + L" = " + show(v, v < 1 ? 4 : 2) + L" " + t, tr(L"günlük kur"), show(v, v < 1 ? 4 : 2) }); }
    return !out.empty();
}

// ---- uygulamalar ----
static DWORD WINAPI listThread(void*) {
    auto* v = new std::vector<AppItem>; HRESULT co = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); IShellItem* f = nullptr; IEnumShellItems* e = nullptr;
    if (SUCCEEDED(SHCreateItemFromParsingName(L"shell:AppsFolder", nullptr, __uuidof(IShellItem), (void**)&f)) && f && SUCCEEDED(f->BindToHandler(nullptr, BHID_EnumItems, __uuidof(IEnumShellItems), (void**)&e)) && e) {
        IShellItem* it = nullptr; while (v->size() < 1500 && e->Next(1, &it, nullptr) == S_OK && it) { wchar_t *n = nullptr, *p = nullptr; if (SUCCEEDED(it->GetDisplayName(SIGDN_NORMALDISPLAY, &n)) && SUCCEEDED(it->GetDisplayName(SIGDN_PARENTRELATIVEPARSING, &p)) && n && p) { AppItem x; x.name = n; x.target = wstring(L"shell:AppsFolder\\") + p; v->push_back(x); } CoTaskMemFree(n); CoTaskMemFree(p); it->Release(); it = nullptr; }
    }
    if (e) e->Release();
    if (f) f->Release();
#ifdef ISLAND_TEST
    WIN32_FIND_DATAW d; HANDLE h = FindFirstFileW(L"C:\\Oyun\\*.exe", &d); if (h != INVALID_HANDLE_VALUE) { do { AppItem x; x.target = wstring(L"C:\\Oyun\\") + d.cFileName; x.name = d.cFileName; x.name.resize(x.name.size() - 4); v->push_back(x); } while (FindNextFileW(h, &d)); FindClose(h); }
#endif
    if (SUCCEEDED(co)) CoUninitialize();
    if (!PostMessageW(gWnd, WM_SEARCH, 0, LPARAM(v))) delete v;
    return 0;
}
struct IconReply { wstring target; Bitmap* icon; };
static DWORD WINAPI iconThread(void* a) {
    HRESULT co = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    for (;;) { wstring t; AcquireSRWLockExclusive(&lock); if (!want.empty()) { t = want.back(); want.pop_back(); } ReleaseSRWLockExclusive(&lock); if (t.empty()) { InterlockedExchange(&painting, 0); AcquireSRWLockShared(&lock); bool more = !want.empty(); ReleaseSRWLockShared(&lock); if (!more || InterlockedCompareExchange(&painting, 1, 0)) break; continue; }
        auto* r = new IconReply{ t, appIcon(t, int(INT_PTR(a))) }; if (!PostMessageW(gWnd, WM_SEARCH, 2, LPARAM(r))) { delete r->icon; delete r; break; } }
    if (SUCCEEDED(co)) CoUninitialize();
    return 0;
}
static int score(const wstring& name, const wstring& q) {
    wstring n = fold(name); if (n == q) return 100; if (n.compare(0, q.size(), q) == 0) return 80 - std::min(20, int(n.size() - q.size()));
    size_t p = n.find(L" " + q); if (p != wstring::npos) return 55; p = n.find(q); if (p != wstring::npos) return q.size() > 1 ? 40 : 0;
    wstring in; bool gap = true; for (wchar_t c : n) { if (gap && iswalnum(c)) in += c; gap = !iswalnum(c); } if (q.size() > 1 && in.compare(0, q.size(), q) == 0) return 35; // "vsc" -> Visual Studio Code
    size_t k = 0; for (wchar_t c : n) if (k < q.size() && c == q[k]) ++k; return q.size() > 2 && k == q.size() ? 10 : 0;
}
void searchOpen() { if (listAt && GetTickCount64() - listAt < 600000) return; if (InterlockedExchange(&listing, 1)) return; HANDLE h = CreateThread(nullptr, 0, listThread, nullptr, 0, nullptr); if (h) CloseHandle(h); else listing = 0; }
void searchClose() { for (auto& i : icons) delete i.second; icons.clear(); asked.clear(); ui.results.clear(); ui.sel = 0; }
Bitmap* searchIcon(const wstring& t) { auto i = icons.find(t); return i == icons.end() ? nullptr : i->second; }
void searchUpdate(int px) {
    wstring q = trim(ui.typed), f = fold(q); auto& out = ui.results; out.clear(); ui.sel = 0; if (q.empty()) return;
    double v; if (calculate(q, v)) out.push_back({ RES_COPY, q + L" = " + show(v, 8), tr(L"Enter ile kopyala"), show(v, 8) }); else money(q, out);
    std::vector<std::pair<int, const AppItem*>> hit; std::set<wstring> seen; for (auto* l : { &ui.launch, &all }) for (auto& a : *l) { int s = score(a.name, f); if (s && seen.insert(fold(a.name)).second) hit.push_back({ s + (l == &ui.launch ? 8 : 0), &a }); } // sik kullanilan one gecer
    std::stable_sort(hit.begin(), hit.end(), [](const std::pair<int, const AppItem*>& a, const std::pair<int, const AppItem*>& b) { return a.first > b.first; });
    size_t room = out.empty() ? 4 : 5 - out.size() - 1; for (size_t i = 0; i < hit.size() && i < room; ++i) out.push_back({ RES_APP, hit[i].second->name, L"", hit[i].second->target });
    if (out.size() < 4) out.push_back({ RES_YOUTUBE, tr(L"YouTube'da ara: ") + q, L"", q }); out.push_back({ RES_WEB, tr(L"İnternette ara: ") + q, L"", q });
    bool more = false; AcquireSRWLockExclusive(&lock); want.clear(); for (auto& r : out) if (r.kind == RES_APP && !asked.count(r.target)) { want.push_back(r.target); more = true; } ReleaseSRWLockExclusive(&lock);
    if (more && !InterlockedCompareExchange(&painting, 1, 0)) { HANDLE h = CreateThread(nullptr, 0, iconThread, (void*)INT_PTR(px), 0, nullptr); if (h) CloseHandle(h); else painting = 0; }
}
void searchReply(int kind, void* p, int px) {
    if (kind == 0) { auto* v = (std::vector<AppItem>*)p; all.swap(*v); delete v; listAt = GetTickCount64(); listing = 0; }
    else if (kind == 1) { auto* r = (Rates*)p; if (!r->bad || rates.v.empty()) rates = *r; else rates.at = r->at; delete r; fetching = 0; }
    else { auto* r = (IconReply*)p; if (ui.page == P_SEARCH && icons.size() < 60) { delete icons[r->target]; icons[r->target] = r->icon; asked.insert(r->target); } else delete r->icon; delete r; return; }
    if (ui.input == IN_SEARCH) { int s = ui.sel; searchUpdate(px); ui.sel = std::clamp(s, 0, std::max(0, int(ui.results.size()) - 1)); }
}
