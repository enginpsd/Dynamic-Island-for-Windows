// Calan muzik: Windows'un medya oturumlari (GlobalSystemMediaTransportControls, Windows 10 1809+).
// Spotify hesabi ya da anahtar istemez; Spotify yoksa tarayici gibi baska bir kaynak gosterilir.
// Is parcacigi yalniz ada acikken yasar. WinRT basligi derleyicide olmadigi icin arayuzler sira numarasiyla cagrilir;
// numaralar Windows SDK tanimindaki siradir (IInspectable ilk 6 yeri tutar).
#include "ui.h"
#include "winrt.h"
#include <shcore.h>
#include <shlwapi.h>

enum { MAN_CURRENT = 6, MAN_SESSIONS, SES_APP = 6, SES_PROPS, SES_TIME, SES_INFO, SES_NEXT = 16, SES_PREV, SES_TOGGLE = 20, SES_SEEK = 24, PROP_TITLE = 6, PROP_ARTIST = 9, PROP_THUMB = 15,
    INFO_CONTROLS = 6, INFO_STATUS, CTL_NEXT = 12, CTL_PREV, CTL_TOGGLE = 16, CTL_SEEK = 20, TIME_END = 7, TIME_POS = 10, TIME_STAMP, REF_OPEN = 6 };
static const GUID IID_Statics = { 0x2050c4ee, 0x11a0, 0x57de, { 0xae, 0xd7, 0xc9, 0x7c, 0x70, 0x33, 0x82, 0x45 } };

// Durum ekrani icin son bilgiler
static SRWLOCK infoLock = SRWLOCK_INIT; static wstring info_ = tr(L"henüz başlamadı"); static LONG lastHr;
static void note(const wstring& s) { AcquireSRWLockExclusive(&infoLock); info_ = s; ReleaseSRWLockExclusive(&infoLock); }
wstring mediaInfo() { AcquireSRWLockShared(&infoLock); wstring s = info_; ReleaseSRWLockShared(&infoLock); return s; }

struct Command { int what; int64_t value; };
static SRWLOCK lock = SRWLOCK_INIT; static std::vector<Command> queue; static HANDLE wake; static volatile LONG wanted, alive, fast, dirty;
// Windows sarki ya da oturum degisince haber verir; is parcacigi o ana kadar uyur.
struct Sink final : IUnknown {
    GUID id; bool list; Sink(const GUID& i, bool l) : id(i), list(l) {}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID r, void** o) override { static const GUID AGILE = { 0x94ea2b94, 0xe9cc, 0x49e0, { 0xc0, 0xff, 0xee, 0x64, 0xca, 0x8f, 0x5b, 0x90 } }; if (r == IID_IUnknown || r == id || r == AGILE) { *o = this; return S_OK; } *o = nullptr; return E_NOINTERFACE; }
    ULONG STDMETHODCALLTYPE AddRef() override { return 2; } ULONG STDMETHODCALLTYPE Release() override { return 1; }
    virtual HRESULT STDMETHODCALLTYPE Invoke(IUnknown*, IUnknown*) { if (list) InterlockedExchange(&dirty, 1); SetEvent(wake); return S_OK; }
};
static Sink onList({ 0x2e2a8630, 0xdc8c, 0x530a, { 0x97, 0x46, 0xbc, 0x98, 0x4d, 0x4b, 0x02, 0x9e } }, true), onProps({ 0x0f2ce2b7, 0xafa7, 0x5ed0, { 0x8c, 0xb6, 0x8c, 0x40, 0xcf, 0x9b, 0x3a, 0x5f } }, false), onPlay({ 0x2bdf1426, 0xd41f, 0x5896, { 0x89, 0x7f, 0xef, 0xc0, 0xb0, 0xfa, 0x73, 0x92 } }, false);
struct Watch { Ref s; int64_t play, props; };

wstring sourceName(const wstring& id) {
    wstring l = id; CharLowerW(&l[0]);
    static const wchar_t* K[][2] = { { L"spotify", L"Spotify" }, { L"chrome", L"Chrome" }, { L"msedge", L"Edge" }, { L"opera", L"Opera" }, { L"brave", L"Brave" }, { L"308046b0af4a39cb", L"Firefox" }, { L"firefox", L"Firefox" }, { L"zunemusic", L"Medya Yürütücüsü" }, { L"vlc", L"VLC" } };
    for (auto& k : K) if (l.find(k[0]) != wstring::npos) return k[1];
    size_t e = l.rfind(L".exe"); return e != wstring::npos ? id.substr(0, e) : tr(L"Başka uygulama");
}
static bool playing(const Ref& s) { int st = 0; Ref i = get(s, SES_INFO); return i && SUCCEEDED(call(i.p, INFO_STATUS, &st)) && st == 4; }
// Once calan Spotify, sonra calan baska bir sey, sonra duraklatilmis Spotify, en son Windows'un sectigi.
static Ref choose(const Ref& man) {
    Ref best = get(man, MAN_CURRENT), list = get(man, MAN_SESSIONS); int rank = best ? playing(best) ? 3 : 1 : 0; UINT32 n = 0;
    if (list) call(list.p, VEC_SIZE, &n);
    for (UINT32 i = 0; i < n && i < 16; ++i) { Ref s; if (FAILED(call(list.p, VEC_AT, i, &s.p)) || !s) continue; bool sp = sourceName(getStr(s, SES_APP)) == L"Spotify", on = playing(s); int k = sp && on ? 4 : on ? 3 : sp ? 2 : 1; if (k > rank) { rank = k; best = std::move(s); } }
    return best;
}
static std::string thumbBytes(const Ref& props) {
    std::string out; Ref stream = await(get(get(props, PROP_THUMB), REF_OPEN)); IStream* s = nullptr;
    if (!stream || FAILED(CreateStreamOverRandomAccessStream(stream.p, IID_IStream, (void**)&s))) return out;
    char b[16384]; ULONG n; while (out.size() < (4u << 20) && SUCCEEDED(s->Read(b, sizeof b, &n)) && n) out.append(b, n);
    s->Release(); return out;
}
static Bitmap* decode(const std::string& b) {
    IStream* s = SHCreateMemStream((const BYTE*)b.data(), UINT(b.size())); if (!s) return nullptr;
    Bitmap* out = nullptr;
    { Bitmap src(s); int w = int(src.GetWidth()), h = int(src.GetHeight());
      if (src.GetLastStatus() == Ok && w > 0 && h > 0) {
          Rect r; int n = std::min(w, h); r = Rect((w - n) / 2, (h - n) / 2, n, n);
          Color c; if (w == 300 && h == 300 && src.GetPixel(4, 150, &c) == Ok && c.GetA() == 0) r = Rect(34, 1, 232, 232); // Spotify kapagin altina kendi yazisini ekler
          out = new Bitmap(ART_PX, ART_PX, PixelFormat32bppPARGB); Graphics q(out); q.SetInterpolationMode(InterpolationModeHighQualityBicubic); q.SetPixelOffsetMode(PixelOffsetModeHighQuality); ImageAttributes ia; ia.SetWrapMode(WrapModeTileFlipXY);
          q.DrawImage(&src, Rect(0, 0, ART_PX, ART_PX), r.X, r.Y, r.Width, r.Height, UnitPixel, &ia);
      } }
    s->Release(); return out;
}
// Kapagin en baskin canli rengi: tonlar 12 dilime ayrilir, doygun ve parlak pikseller agir basar.
DWORD mainColor(Bitmap* b) {
    if (!b) return 0;
    BitmapData d; Rect all(0, 0, ART_PX, ART_PX); double w[13] = {}, c[13][3] = {}; if (b->LockBits(&all, ImageLockModeRead, PixelFormat32bppARGB, &d) != Ok) return 0;
    for (int y = 2; y < ART_PX; y += 4) for (int x = 2; x < ART_PX; x += 4) {
        const BYTE* p = (const BYTE*)d.Scan0 + y * d.Stride + x * 4; int hi = std::max({ p[0], p[1], p[2] }), lo = std::min({ p[0], p[1], p[2] }), k = hi - lo, i = 12; double v = .02;
        if (k > 24 && hi > 40) { double h = hi == p[2] ? double(p[1] - p[0]) / k : hi == p[1] ? 2 + double(p[0] - p[2]) / k : 4 + double(p[2] - p[1]) / k; i = int((h < 0 ? h + 6 : h) * 2) % 12; v = double(k) / hi * hi / 255; }
        w[i] += v; for (int j = 0; j < 3; ++j) c[i][j] += p[j] * v;
    }
    b->UnlockBits(&d); int m = int(std::max_element(w, w + 13) - w); if (w[m] <= 0) return 0;
    return DWORD(c[m][2] / w[m]) << 16 | DWORD(c[m][1] / w[m]) << 8 | DWORD(c[m][0] / w[m]);
}
static void send(const Media& m, Bitmap* art, bool artNew) { auto* x = new MediaReply{ m, art, artNew, artNew ? mainColor(art) : 0 }; if (!PostMessageW(gWnd, WM_MEDIA, 0, LPARAM(x))) { delete art; delete x; } }
static int64_t now100() { FILETIME f; GetSystemTimeAsFileTime(&f); return int64_t(uint64_t(f.dwHighDateTime) << 32 | f.dwLowDateTime); }

#ifdef ISLAND_TEST
static bool fake(Media& m) { // ekran denemesi icin sahte oturum
    if (!getenv("ISLAND_MEDIA")) return false;
    static bool on = true; static int track; static int64_t base = 730000000, at = now100(); AcquireSRWLockExclusive(&lock); auto q = std::move(queue); queue.clear(); ReleaseSRWLockExclusive(&lock);
    for (auto& c : q) { if (on) base += now100() - at; at = now100(); if (c.what == MEDIA_TOGGLE) on = !on; else if (c.what == MEDIA_SEEK) base = c.value; else { track += c.what == MEDIA_NEXT ? 1 : -1; base = 0; } }
    m = { true, true, on, true, true, true, true, L"Örnek Şarkı " + std::to_wstring(track + 1) + L", uzun bir adla gelen parça", L"Örnek Sanatçı", L"Spotify", base, 2150000000, at }; return true;
}
#endif
static void loop() {
    Ref man, statics; HSTRING name = nullptr; static const wchar_t CLS[] = L"Windows.Media.Control.GlobalSystemMediaTransportControlsSessionManager";
    WindowsCreateString(CLS, UINT32(wcslen(CLS)), &name);
    for (int tries = 1; wanted && !man; ++tries) { // Windows yeni acildiysa medya servisi hazir olmayabilir: olana kadar denenir
#ifdef ISLAND_TEST
        if (getenv("ISLAND_MEDIA")) break;
#endif
        statics = Ref(); lastHr = RoGetActivationFactory(name, IID_Statics, (void**)&statics.p); if (FAILED(lastHr)) statics.p = nullptr; else man = await(get(statics, 6));
        if (!man) { note(tr(L"bağlanamadı, deneme ") + std::to_wstring(tries) + tr(L", kod ") + hex(lastHr)); send(Media(), nullptr, false); WaitForSingleObject(wake, tries < 6 ? 2000 : 15000); }
    }
    WindowsDeleteString(name);
    std::vector<Watch> watched; bool evented = false; int64_t token = 0; if (man) evented = SUCCEEDED(call(man.p, 10, (IUnknown*)&onList, &token));
    auto unwatch = [&] { for (auto& x : watched) { call(x.s.p, 28, x.play); call(x.s.p, 30, x.props); } watched.clear(); };
    InterlockedExchange(&dirty, 1); Media last; bool first = true; int artPolls = 0; size_t artHash = 0;
    while (wanted) {
        Media m; Ref props, s;
#ifdef ISLAND_TEST
        if (fake(m)) { if (first || !m.same(last)) { static int shown = -99; int t = _wtoi(m.title.c_str() + 12); Bitmap* a = nullptr; bool n = t != shown; if (n) { shown = t; a = new Bitmap(ART_PX, ART_PX, PixelFormat32bppPARGB); Graphics q(a); static const DWORD K[] = { 0xFF7B3FE4, 0xFFE4572E, 0xFF17BEBB, 0xFFF2F2F2 }; q.Clear(Color(K[(t + 7) % 4])); SolidBrush k(Color(255, 20, 20, 30)); q.FillEllipse(&k, 60, 60, 80, 80); } send(m, a, n); } first = false; last = m; WaitForSingleObject(wake, 1000); continue; }
#endif
        if (man && InterlockedExchange(&dirty, 0)) {
            unwatch(); Ref l = get(man, MAN_SESSIONS); UINT32 n = 0; if (l) call(l.p, VEC_SIZE, &n);
            for (UINT32 i = 0; i < n && i < 16; ++i) { Watch x{}; if (SUCCEEDED(call(l.p, VEC_AT, i, &x.s.p)) && x.s) { if (FAILED(call(x.s.p, 27, (IUnknown*)&onPlay, &x.play)) || FAILED(call(x.s.p, 29, (IUnknown*)&onProps, &x.props))) evented = false; watched.push_back(std::move(x)); } }
        }
        s = choose(man);
        if (man) { // hangi programlar gorunuyor
            Ref l = get(man, MAN_SESSIONS); UINT32 n = 0; if (l) call(l.p, VEC_SIZE, &n); wstring t = tr(L"bağlı, ") + std::to_wstring(n) + tr(L" oturum, haber ") + (evented ? tr(L"var") : tr(L"yok")); for (UINT32 i = 0; i < n && i < 6; ++i) { Ref x; if (SUCCEEDED(call(l.p, VEC_AT, i, &x.p)) && x) t += L"\n    " + getStr(x, SES_APP) + (playing(x) ? tr(L" (çalıyor)") : tr(L" (duruyor)")); } note(t);
        }
        AcquireSRWLockExclusive(&lock); auto todo = std::move(queue); queue.clear(); ReleaseSRWLockExclusive(&lock);
        if (s && !todo.empty()) {
            for (auto& c : todo) { Ref op; if (c.what == MEDIA_SEEK) call(s.p, SES_SEEK, c.value, &op.p); else call(s.p, c.what == MEDIA_NEXT ? SES_NEXT : c.what == MEDIA_PREV ? SES_PREV : SES_TOGGLE, &op.p); finish(op); }
            Sleep(120);
        }
        if (s) {
            Ref info = get(s, SES_INFO), ctl = get(info, INFO_CONTROLS), time = get(s, SES_TIME); props = await(get(s, SES_PROPS));
            m.title = getStr(props, PROP_TITLE); m.artist = getStr(props, PROP_ARTIST); m.source = sourceName(getStr(s, SES_APP)); m.spotify = m.source == L"Spotify"; m.ok = !m.title.empty();
            int st = 0; if (info) call(info.p, INFO_STATUS, &st); m.playing = st == 4;
            m.next = getBool(ctl, CTL_NEXT); m.prev = getBool(ctl, CTL_PREV); m.toggle = getBool(ctl, CTL_TOGGLE); m.seek = getBool(ctl, CTL_SEEK);
            m.pos = getTime(time, TIME_POS); m.end = getTime(time, TIME_END); m.stamp = getTime(time, TIME_STAMP);
            int64_t n = now100(); if (m.stamp > n || n - m.stamp > 864000000000ll) m.stamp = last.stamp && last.pos == m.pos && last.title == m.title ? last.stamp : n; // bazi uygulamalar zaman yazmaz
        }
        bool song = first || m.title != last.title || m.artist != last.artist || m.source != last.source; if (song) artPolls = 3;
        if (first || !m.same(last)) send(m, nullptr, false);
        // Kapak bazen sarki adindan sonra gelir: degisimden sonra birkac kez bakilir.
        if (artPolls > 0) { --artPolls; std::string b = m.ok ? thumbBytes(props) : std::string(); size_t h = b.empty() ? 0 : std::hash<std::string>()(b); if (h != artHash || first) { artHash = h; send(m, b.empty() ? nullptr : decode(b), true); } }
        first = false; last = m; WaitForSingleObject(wake, fast ? 1000 : artPolls > 0 ? 700 : m.playing || !evented ? 1500 : 5000); // haber gelmese de sarki degisimi kacmaz
    }
    unwatch(); if (man && token) call(man.p, 11, token);
}
static DWORD WINAPI run(void*) {
    HRESULT hr = RoInitialize(RO_INIT_MULTITHREADED);
    for (;;) { loop(); InterlockedExchange(&alive, 0); if (!wanted || InterlockedCompareExchange(&alive, 1, 0)) break; } // kapanirken yeniden istendiyse surdur
    if (SUCCEEDED(hr)) RoUninitialize();
    return 0;
}
void mediaStart() {
    if (!wake) wake = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    InterlockedExchange(&wanted, 1); if (InterlockedCompareExchange(&alive, 1, 0)) return;
    HANDLE h = CreateThread(nullptr, 1 << 20, run, nullptr, STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr); if (h) CloseHandle(h); else InterlockedExchange(&alive, 0);
}
void mediaFast(bool on) { if (InterlockedExchange(&fast, on) != LONG(on) && on && wake) SetEvent(wake); }
void mediaStop() { InterlockedExchange(&wanted, 0); if (wake) SetEvent(wake); }
void mediaCommand(int what, int64_t value) { AcquireSRWLockExclusive(&lock); if (queue.size() < 8) queue.push_back({ what, value }); ReleaseSRWLockExclusive(&lock); if (wake) SetEvent(wake); }
int64_t mediaPos(const Media& m) { int64_t p = m.pos + (m.playing ? now100() - m.stamp : 0); return std::clamp<int64_t>(p, 0, std::max<int64_t>(m.end, 0)); }
