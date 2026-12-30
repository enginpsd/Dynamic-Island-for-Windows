// Ada penceresi: yer, animasyon, fare ve zamanlama.
#include "ui.h"
#include <windowsx.h>
#include <shellapi.h>
#include <cmath>

Config cfg; HWND gWnd; Ui ui;
enum { T_ANIM = 1, T_TICK, T_OPEN, T_GOAL, T_SECOND, T_MEDIA, T_WEB, T_WEBOFF, T_HOVER, T_GLASS, T_TOAST, T_SONG, T_WAVE, T_LYRIC, T_WELCOME, T_UPDATE, T_SEND, T_TEST };
enum { M_REFRESH = 1, M_AUTO, M_CENTER, M_FOLDER, M_QUIT, M_CITY, M_LIVE, M_REACT, M_WAVE, M_COVER, M_STATUS, M_SHOT, M_NOTE, M_LASTSHOT, M_TEAM, M_THEME = 20, M_LANG = 30, M_KEY = 40, M_PAGE = 50, M_DOWN = 60, M_UPDATES, M_CHECK, M_SETTINGS, M_SEARCH, M_COLORS, M_SIZES, M_LANGS, M_KEYS, M_ZOOM = 100 };

static float scale = 1, curW = 120, curH = PILL_H, velW, velH, pillW = 120, targetW = 120, targetH = PILL_H, openT;
static bool hover, tracking, hidden, animating, pressed, dragging, menuOpen; static POINT pressAt; static int pressOffset;
static HDC memDC; static HBITMAP dib; static HGDIOBJ oldBmp; static BYTE* bits; static int dibW, dibH;
static ULONGLONG lastFull, lastLive, lastWeather; static bool weatherBusy; static HWND before; static ULONGLONG muteUntil; static LARGE_INTEGER freq, prevT;

static void rescale() { UINT d = GetDpiForWindow(gWnd); scale = (d ? d : 96) / 96.f * cfg.zoom / 100.f; }
static bool isOpen() { return !hidden && (hover || menuOpen || ui.input || webTyping() || ui.welcome || ui.drop || ui.send.on || GetTickCount64() < ui.goalUntil); }
static bool visited; // ada kendiliginden acildiktan sonra fare hic ustune geldi mi
static void openWelcome(UINT ms) { ui.welcome = true; visited = false; SetTimer(gWnd, T_WELCOME, ms, nullptr); }
static bool isToast() { return !hidden && !isOpen() && GetTickCount64() < ui.toastUntil; }
static int sliding = -1;
static void freeDib() { if (dib) { SelectObject(memDC, oldBmp); DeleteObject(dib); dib = nullptr; dibW = dibH = 0; } }
static bool needDib(int w, int h) {
    if (dib && dibW >= w && dibH >= h) return true;
    int nw = std::max(w, dibW), nh = std::max(h, dibH); freeDib();
    BITMAPINFO bi{}; bi.bmiHeader = { sizeof(BITMAPINFOHEADER), nw, -nh, 1, 32, BI_RGB, 0, 0, 0, 0, 0 };
    dib = CreateDIBSection(memDC, &bi, DIB_RGB_COLORS, (void**)&bits, nullptr, 0); if (!dib) return false;
    oldBmp = SelectObject(memDC, dib); dibW = nw; dibH = nh; return true;
}
static bool inside() { POINT p; RECT r; GetCursorPos(&p); GetWindowRect(gWnd, &r); return PtInRect(&r, p); }
static RECT webRect() { RECT r; GetWindowRect(gWnd, &r); auto px = [](float v) { return int(v * scale + .5f); }; return { r.left + px(X0), r.top + px(WEB_Y), r.left + px(X1), r.top + px(WEB_Y + WEB_H) }; }
static void buildLayers() {
#ifdef ISLAND_TEST
    LARGE_INTEGER a, b, f; QueryPerformanceCounter(&a);
#endif
    layersBuild(scale, isOpen() || openT > .3f, !isOpen() || openT < .4f); // kapanirken de sayfa bir sure gorunur
#ifdef ISLAND_TEST
    QueryPerformanceCounter(&b); QueryPerformanceFrequency(&f); double ms = double(b.QuadPart - a.QuadPart) * 1000 / double(f.QuadPart); if (ms > .5) { fprintf(stderr, "HAZIRLIK %.1f ms\n", ms); fflush(stderr); }
#endif
}
static void paint(bool frame = false) { // frame: animasyon karesi; digerleri icerik degisti demektir
    if (hidden) return;
    int w = std::max(8, int(curW * scale + .5f)), h = std::max(8, int(curH * scale + .5f)); if (!needDib(w, h)) return;
    float t = std::clamp((curH - 64) / (OPEN_H - 64), 0.f, 1.f); openT = t; // 64'e kadar kapali hal ve haberler
    MONITORINFO mi{ sizeof mi, {}, {}, 0 }; GetMonitorInfoW(MonitorFromPoint({ 0, 0 }, MONITOR_DEFAULTTOPRIMARY), &mi); RECT& a = mi.rcWork;
    int half = int(OPEN_W * scale / 2) + 4, mid = int(a.left + a.right) / 2, want = mid + int(cfg.offset * scale), cx = std::clamp(want, int(a.left) + half, std::max(int(a.left) + half, int(a.right) - half));
    if (cx != want) cfg.offset = int((cx - mid) / scale);
    POINT dst = { cx - w / 2, a.top + int(6 * scale) }, src = { 0, 0 }; SIZE sz = { w, h }; BLENDFUNCTION bf = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
    // Cam icin: animasyon surerken en genis alanin goruntusu bir kez alinir
    int mw = std::max(w, int(std::max({ targetW, pillW, curW }) * scale) + 24), mh = std::max(h, int(std::max(targetH, curH) * scale) + 24); RECT at = { dst.x, dst.y, dst.x + w, dst.y + h }, need = animating ? RECT{ cx - mw / 2, dst.y, cx - mw / 2 + mw, dst.y + mh } : at;
    if (animating) { if (!frame) layersStale(); buildLayers(); drawFrame(bits, w, h, dibW * 4, scale, t, at, need); } else drawIsland(bits, w, h, dibW * 4, scale, t, at, need);
    GdiFlush();
    HDC screen = GetDC(nullptr); UpdateLayeredWindow(gWnd, screen, &dst, &sz, memDC, &src, 0, &bf, ULW_ALPHA); ReleaseDC(nullptr, screen);
    if (web.shown) webMove(webRect());
}
// Zemin rengi: tema rengi, muzik calarken kapagin koyultulmus rengi
static void wantTint(float* c, float& a) {
    DWORD t = palette().ground, k = ui.color; bool on = cfg.cover && k && cfg.theme != THEME_TEAM /* takim rengi hep kalir */ && ui.media.ok && ui.media.playing, glass = cfg.theme == THEME_GLASS; float b[3] = { float(t >> 16 & 255), float(t >> 8 & 255), float(t & 255) }, v[3] = { float(k >> 16 & 255), float(k >> 8 & 255), float(k & 255) };
    if (cfg.theme == THEME_WHITE) { float hi = std::max({ v[0], v[1], v[2], 1.f }); for (int i = 0; i < 3; ++i) c[i] = on ? b[i] * .94f + v[i] / hi * 15 : b[i]; a = 0; return; } // beyaz tema beyaz kalir, kapak rengi yalniz hissedilir
    a = glass && on ? .4f : 0; float lum = v[0] * .3f + v[1] * .59f + v[2] * .11f, f = (glass ? 78.f : 38.f) / std::max(lum, glass ? 78.f : 38.f), m = on ? glass ? 1.f : .8f : 0.f; for (int i = 0; i < 3; ++i) c[i] = b[i] + (v[i] * f - b[i]) * m;
}
static bool tintStep(float dt) { // dt < 0: hemen
    float c[3], a; wantTint(c, a); float k = dt < 0 ? 1 : 1 - std::exp(-dt * 7), far_ = std::fabs(a - ui.tintA) * 100; for (int i = 0; i < 3; ++i) { far_ = std::max(far_, std::fabs(c[i] - ui.tint[i])); ui.tint[i] += (c[i] - ui.tint[i]) * k; } ui.tintA += (a - ui.tintA) * k; return dt < 0 || far_ < 1.2f;
}
// Son sayfa gecisinin olcumu; Durum ekraninda gorunur
static struct FrameLog {
    int n = 0; double sum = 0, top = 0, gap = 0, first = 0, last = 0; wstring line = tr(L"henüz ölçülmedi");
    static double ms() { LARGE_INTEGER a; QueryPerformanceCounter(&a); return double(a.QuadPart) * 1000 / double(freq.QuadPart); }
    void add(double from) { double c = ms() - from; sum += c; top = std::max(top, c); if (n++) gap = std::max(gap, from - last); else first = from; last = from; }
    void dump(int hz) { if (n > 5) { wchar_t b[160]; swprintf(b, 160, tr(L"%.0f FPS (ekran %d Hz), kare çizimi ort. %.1f ms, en çok %.1f ms, en uzun ara %.1f ms"), (n - 1) * 1000 / std::max(1.0, last - first), hz, sum / n, top, gap); line = b;
#ifdef ISLAND_TEST
            fprintf(stderr, "KARE %d adet, %.1f FPS, cizim ort %.2f en cok %.2f, ara en cok %.1f ms\n", n, (n - 1) * 1000 / std::max(1.0, last - first), sum / n, top, gap); fflush(stderr);
#endif
        } n = 0; sum = top = gap = 0; }
} frames;
// Kare saati: animasyon surerken calisir, ekranin yenilenmesini bekler ve pencereye haber verir. Kareler esit aralikla gelir.
// 60 Hz'in katlarinda (120, 144, 240) her yenilemede degil, 60'in altina inmeyecek sekilde atlanarak cizilir.
static volatile LONG frameRun, frameWaiting; static float framePeriod = 1 / 60.f; static int frameHz = 60;
static int refreshRate() { DEVMODEW m{}; m.dmSize = sizeof m; return EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &m) && m.dmDisplayFrequency >= 30 ? int(m.dmDisplayFrequency) : 60; }
static DWORD WINAPI frameThread(void* a) {
    LONG run = LONG(LONG_PTR(a)); int hz = refreshRate(), skip = std::max(1, (hz + 2) / 60); typedef HRESULT(WINAPI * Flush)(); HMODULE dll = LoadLibraryExW(L"dwmapi.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32); Flush flush = dll ? (Flush)(void*)GetProcAddress(dll, "DwmFlush") : nullptr;
    HANDLE t = CreateWaitableTimerExW(nullptr, nullptr, 2 /* yuksek cozunurluk */, TIMER_ALL_ACCESS); if (!t) t = CreateWaitableTimerExW(nullptr, nullptr, 0, TIMER_ALL_ACCESS);
    LARGE_INTEGER f, n; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&n); double next = double(n.QuadPart), period = double(f.QuadPart) * skip / hz; int bad = 0;
    while (frameRun == run) {
        LONGLONG was = n.QuadPart; bool ok = flush && bad < 3; if (ok) for (int i = 0; i < skip && ok; ++i) ok = SUCCEEDED(flush());
        QueryPerformanceCounter(&n); if (ok && double(n.QuadPart - was) < period * .3) ++bad; else if (ok) bad = 0; // hemen donuyorsa ekrani beklemiyordur
        if (!ok || bad) { next = std::max(next + period, double(n.QuadPart) - period); double left = (next - double(n.QuadPart)) / double(f.QuadPart); if (left > .0002) { LARGE_INTEGER d; d.QuadPart = -LONGLONG(left * 1e7); if (t && SetWaitableTimer(t, &d, 0, nullptr, nullptr, FALSE)) WaitForSingleObject(t, 50); else Sleep(DWORD(left * 1000)); } QueryPerformanceCounter(&n); }
        else next = double(n.QuadPart);
        if (frameRun == run && !InterlockedExchange(&frameWaiting, 1)) PostMessageW(gWnd, WM_FRAME, WPARAM(run), 0);
    }
    if (t) CloseHandle(t);
    if (dll) FreeLibrary(dll);
    return 0;
}
static void framesStart() { frameHz = refreshRate(); framePeriod = float(std::max(1, (frameHz + 2) / 60)) / float(frameHz); InterlockedExchange(&frameWaiting, 0); LONG run = InterlockedIncrement(&frameRun); HANDLE h = CreateThread(nullptr, 256 << 10, frameThread, (void*)LONG_PTR(run), STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr); if (h) { SetThreadPriority(h, THREAD_PRIORITY_ABOVE_NORMAL); CloseHandle(h); } else SetTimer(gWnd, T_ANIM, USER_TIMER_MINIMUM, nullptr); }
static void framesStop() { InterlockedIncrement(&frameRun); KillTimer(gWnd, T_ANIM); }
static void settle() { // Dinlenme hali: zamanlayici yok, buyuk tuval ve katmanlar birakilir. Kucultulmus logolar kalir; her biri birkac KB.
    framesStop(); animating = false; frames.dump(frameHz); curW = targetW; curH = targetH; velW = velH = 0; ui.slide = 1; ui.toastA = isToast() ? 1.f : 0.f; tintStep(-1);
    if (!isOpen()) { ui.pick = false; layersFree(); freeDib(); ui.scroll = 0; ui.page = ui.home; }
    paint();
    if (isOpen() && ui.page == P_YOUTUBE) { if (web.state == WEB_READY) webShow(webRect(), int(R_CARD * scale)); else if (web.state == WEB_OFF) SetTimer(gWnd, T_WEB, 450, nullptr); } // tekerlekle gecerken bosuna acilmasin
}
// Tepki, dalga ya da kapak rengi aciksa muzik arka planda da izlenir: Windows haber verene kadar uyur. Hepsi kapaliysa yalniz ada acikken.
static void watchMedia(bool open) {
    static bool was; bool on = open || (!hidden && (cfg.react || cfg.wave || cfg.cover)); if (on != was) { was = on; if (on) { KillTimer(gWnd, T_MEDIA); mediaStart(); } else SetTimer(gWnd, T_MEDIA, 6000, nullptr); } mediaFast(open);
    if (open && ui.page == P_MUSIC && ((ui.media.playing && !ui.lyrics) || ui.mixer)) SetTimer(gWnd, T_SECOND, 1000, nullptr); else KillTimer(gWnd, T_SECOND);
    static int rate; int ms = ui.waving() && !open && !hidden ? 66 : 0; if (ms != rate) { rate = ms; if (ms) SetTimer(gWnd, T_WAVE, ms, nullptr); else KillTimer(gWnd, T_WAVE); }
}
// Dort cubuk, o an calan sesin yuksekligiyle oynar. Sessizlikte seyrek bakilir.
static void waveTick() {
    // Seviye son saniyelerin en yuksegine oranlanir: ses kisik olsa da cubuklar tam boy oynar.
    static ULONGLONG was; static float top; ULONGLONG n = GetTickCount64(); float p = audioPeak(), t = float(n % 1000000) / 1000, most = 0; static const float F[] = { 7.1f, 9.7f, 8.3f, 11.3f }, H[] = { .8f, 1, .9f, .7f };
    float dt = std::min(1.f, float(n - was) / 1000); was = n; top = std::max({ p, top * (1 - .25f * dt), .0004f }); bool blind = audioQuiet(); // olculemiyorsa (sarki telefonda calsa da) sakin bir hareket
    p = blind ? .55f : std::pow(p / top, 1.3f); float speed = blind ? .45f : 1;
    for (int i = 0; i < 4; ++i) { float v = p * H[i] * (.35f + .65f * std::fabs(std::sin(t * F[i] * speed + float(i) * 1.7f))), d = (v - ui.bars[i]) * (v > ui.bars[i] ? .6f : .28f); ui.bars[i] += d; most = std::max(most, std::fabs(d)); }
    if (animating || hidden || most <= .012f) return;
    int w = std::max(8, int(curW * scale + .5f)), h = std::max(8, int(curH * scale + .5f)); if (!dib || w > dibW || h > dibH || !drawWave(bits, w, h, dibW * 4, scale)) { paint(); return; }
    GdiFlush(); POINT src = { 0, 0 }; SIZE sz = { w, h }; BLENDFUNCTION bf = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA }; HDC screen = GetDC(nullptr); BOOL ok = UpdateLayeredWindow(gWnd, screen, nullptr, &sz, memDC, &src, 0, &bf, ULW_ALPHA); ReleaseDC(nullptr, screen); if (!ok) paint();
}
// YouTube bileseni yalniz sayfasi acikken gorunur; baska yere gecince bir dakika sonra tamamen kapanir.
static void watchGlass() { static int now; int ms = cfg.theme != THEME_GLASS || hidden ? 0 : isOpen() ? 80 : 250; if (ms == now) return; now = ms; if (ms) SetTimer(gWnd, T_GLASS, ms, nullptr); else { KillTimer(gWnd, T_GLASS); glassFree(); } }
static void watchWeb(bool on) {
    static bool was; if (!on) { webHide(); KillTimer(gWnd, T_WEB); }
    if (on == was) return;
    was = on; if (on) { KillTimer(gWnd, T_WEBOFF); SetTimer(gWnd, T_HOVER, 200, nullptr); } else { KillTimer(gWnd, T_HOVER); if (web.state != WEB_OFF) SetTimer(gWnd, T_WEBOFF, 60000, nullptr); }
}
// Liste sayfa ilk acilinca hazirlanir, sonra on dakikada bir yenilenir.
static void watchApps(bool on) { static ULONGLONG at; static int px; int p = int(40 * scale + .5f); ULONGLONG n = GetTickCount64(); if (!on || (at && p == px && n - at < 600000)) return; at = n; px = p; appsLoad(p); }
// Sozler yalniz ekrandayken yasar: istek o zaman atilir, sonra bir sonraki satirin anina kadar uyunur. Baska sayfada ya da ada kapaliyken hicbir sey calismaz.
static void watchLyrics() {
    bool on = isOpen() && ui.page == P_MUSIC && ui.lyrics && ui.media.ok; KillTimer(gWnd, T_LYRIC); if (!on) return;
    wstring k = lyricsKey(ui.media); if (k != ui.words.key) { ui.words = Lyrics(); ui.words.key = k; ui.scroll = 0; lyricsLoad(ui.media); return; }
    if (ui.words.state != LYR_OK || !ui.words.synced || !ui.media.playing) return;
    int64_t pos = mediaPos(ui.media); int i = lyricAt(ui.words, pos) + 1; if (i < int(ui.words.lines.size())) SetTimer(gWnd, T_LYRIC, UINT(std::clamp(ui.words.lines[i].ms - int(pos / 10000) - 140, 15, 60000)), nullptr);
}
// Takim listesi yalniz secme ekrani acikken istenir
static void watchTeams() {
    if (!ui.picking() || !isOpen() || !matchPage(ui.page)) return; if (ui.pickLeague.empty()) ui.pickLeague = cfg.league;
    static wstring asked; static ULONGLONG at; if (ui.pickLoaded == ui.pickLeague || (asked == ui.pickLeague && GetTickCount64() - at < 40000)) return; asked = ui.pickLeague; at = GetTickCount64(); ui.pickTeams.clear(); startTeams(ui.pickLeague);
}
static void watchShelf(bool on) { static bool was; if (on && !was) shelfLoad(int(40 * scale + .5f)); was = on; }
static void watchDownloads() { downloadsWatch(cfg.downloads && !hidden, int(40 * scale + .5f)); }
static void update() {
    watchTeams();
    watchLyrics(); shotWatch(cfg.shots); notesWatch(cfg.notes && !hidden, int(40 * scale + .5f));
    watchApps(isOpen() && ui.page == P_APPS); watchShelf(isOpen() && ui.page == P_APPS && ui.raf); watchDownloads();
    watchGlass(); watchMedia(isOpen()); watchWeb(isOpen() && ui.page == P_YOUTUBE);
    if (hidden) return;
    if (isOpen()) { targetW = OPEN_W; targetH = openHeight(ui.page); } else { pillW = pillWidth(memDC); bool t = isToast(); targetW = t ? std::max(ui.toastW(), pillW) : pillW; targetH = t ? ui.toastH() : PILL_H; }
    BOOL fx = TRUE; SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &fx, 0);
    if (!fx || (ui.slide >= 1 && ui.toastA == (isToast() ? 1.f : 0.f) && tintStep(0) && std::fabs(targetW - curW) < .5f && std::fabs(targetH - curH) < .5f)) { settle(); return; }
    if (!animating) { animating = true; layersStale(); buildLayers(); QueryPerformanceCounter(&prevT); framesStart(); } // katmanlar saat baslamadan hazirlanir
}
static void step() {
    LARGE_INTEGER n; QueryPerformanceCounter(&n); float dt = std::min(.05f, float(n.QuadPart - prevT.QuadPart) / float(freq.QuadPart)); if (std::fabs(dt - framePeriod) < framePeriod * .35f) dt = framePeriod; /* kucuk oynamalar hareketi titretmesin */ prevT = n; ui.slide = std::min(1.f, ui.slide + dt / .3f); bool hue = tintStep(dt); ui.toastA = std::clamp(ui.toastA + (isToast() ? dt : -dt) / .18f, 0.f, 1.f);
    const float K = 420, C = 34; // yay: hafifce asip oturur
    for (int i = 0; i < 4; ++i) { float d = dt / 4; velW += (K * (targetW - curW) - C * velW) * d; curW += velW * d; velH += (K * (targetH - curH) - C * velH) * d; curH += velH * d; }
    if (ui.slide >= 1 && hue && ui.toastA == (isToast() ? 1.f : 0.f) && std::fabs(targetW - curW) + std::fabs(targetH - curH) < .6f && std::fabs(velW) + std::fabs(velH) < 12) settle(); else {
double t0 = FrameLog::ms(); paint(true); frames.add(t0); }
}

static bool tappable() { return ui.toast >= TOAST_SHOT && isToast(); }
static void showToast(int kind, int ms) { if ((!cfg.react && kind < TOAST_SHOT) || hidden || isOpen() || (kind == TOAST_SONG && tappable())) return; ui.toast = kind; ui.toastUntil = GetTickCount64() + ms; SetTimer(gWnd, T_TOAST, ms + 30, nullptr); layersStale(); update(); if (!animating) paint(); }
static void onPower() { // sarj takildi, cikti ya da pil azaldi
    static int ac = -1, last = 101; SYSTEM_POWER_STATUS p; if (!GetSystemPowerStatus(&p) || (p.BatteryFlag != 255 && (p.BatteryFlag & 128)) || p.BatteryLifePercent > 100) return;
    int b = p.BatteryLifePercent; bool on = p.ACLineStatus == 1, tell = (ac >= 0 && on != (ac == 1)) || (!on && last <= 100 && ((b <= 20 && last > 20) || (b <= 10 && last > 10))); ac = on; last = b; ui.battery = b; ui.charging = on; if (tell) showToast(TOAST_POWER, 3500);
}
static void onMedia(MediaReply* r) {
    static wstring song; ui.media = r->m; if (r->artNew) { delete ui.art; ui.art = r->art; ui.color = r->color; }
    if (ui.media.ok) { wstring s = ui.media.title + L"\n" + ui.media.artist; if (s != song) { bool first = song.empty(); song = s; if (!first && ui.media.playing) SetTimer(gWnd, T_SONG, 450, nullptr); } } // kapak yetissin diye biraz beklenir
    delete r; update(); if ((isToast() || (isOpen() && ui.page == P_MUSIC && ui.lyrics)) && !animating) paint();
}
static std::vector<Note*> mails; // sirada bekleyen bildirimler
static bool nextMail() { if (mails.empty() || isOpen() || hidden) { for (auto* n : mails) { delete n->icon; delete n; } mails.clear(); return false; } Note* n = mails.front(); mails.erase(mails.begin()); delete ui.mail.icon; ui.mail = *n; delete n; showToast(TOAST_NOTE, 5000); return true; }
static void onNote(Note* n) {
    QUERY_USER_NOTIFICATION_STATE q; bool quiet = SUCCEEDED(SHQueryUserNotificationState(&q)) && q != QUNS_ACCEPTS_NOTIFICATIONS && q != QUNS_APP; // sunum, oyun ya da sessiz saat
    if (quiet || isOpen() || hidden || mails.size() > 4) { delete n->icon; delete n; return; } mails.push_back(n); if (!(tappable() && ui.toast == TOAST_NOTE)) nextMail();
}
static void refreshApps() { if (sliding < 0) audioApps(ui.apps); }

// ---- veri zamanlamasi ----
static void tick() {
    ULONGLONG n = GetTickCount64(); const Match* m = ui.current(); int64_t now = nowSec();
    bool near_ = m && now > m->at - 600 && now < m->at + 4 * 3600 && m->state != 2;
    ULONGLONG gap = ui.failed ? 60000 : 3600000;
    if (cfg.team && tabOn(P_MATCH) && (!lastFull || n - lastFull >= gap)) { if (!working) { lastFull = n; startFull(&ui.data); } }
    else if (near_ && tabOn(P_MATCH) && n - lastLive >= 25000 && !working) { lastLive = n; startLive(*m); }
    if (!cfg.city.empty() && !weatherBusy && (!lastWeather || n - lastWeather >= (ui.weather.ok && now - ui.weather.at < 1800 ? 1800000u : ui.weatherFails < 4 ? 60000u : 600000u))) { lastWeather = n; weatherBusy = startWeather(cfg.city, false); }
    if (!animating) update();
    SYSTEMTIME l = localTime(now); SetTimer(gWnd, T_TICK, std::min(30000, (60 - l.wSecond) * 1000 + 50), nullptr); // dakika degisince saat hemen yenilensin
}
// Secim, arkada eski takimin verisi aliniyorsa onun bitmesini bekler; ayarlar o sirada degismez.
static void applyTeam() {
    if (ui.pending < 0 || working) return; const Team t = ui.pickTeams[size_t(ui.pending)]; ui.pending = -1; if (t.id == cfg.team) return;
    cfg.team = t.id; cfg.teamName = ui.teamName = t.name; cfg.league = ui.pickLeague; for (int i = 0; i < LEAGUE_COUNT; ++i) if (cfg.league == LEAGUES[i].slug) cfg.leagueName = LEAGUES[i].name;
    saveTeam(); teamPalette(); ui.data = Data(); ui.failed = false; for (bool& b : ui.seg) b = false; lastFull = lastLive = 0; tick();
}
static void refresh() { lastFull = lastWeather = 0; ui.weatherFails = 0; tick(); }
static void onLive(Match* m) {
    const Match* old = ui.current(); bool same = old && std::llabs(old->at - m->at) < 12 * 3600, goal = false;
    if (same && m->state == 1 && m->us >= 0 && old->us >= 0) {
        bool ours = m->us > old->us, theirs = m->them > old->them;
        if (ours || theirs) { goal = true; ui.goalText = tr(L"GOL · ") + (ours ? ui.teamName : m->name); for (size_t i = m->goals.size(); i--;) if (m->goals[i].us == ours) { ui.goalText = tr(L"GOL · ") + m->goals[i].who + L" " + m->goals[i].min; break; } }
    }
    ui.data.live = *m; ui.data.hasLive = m->state != 0; delete m;
    if (goal && !hidden && !ui.input && !ui.send.on && tabOn(P_MATCH)) { ui.page = P_MATCH; ui.goalUntil = GetTickCount64() + 7000; SetTimer(gWnd, T_GOAL, 7100, nullptr); }
    update();
}

// ---- yazi alani ----
static void setPage(int p);
static void beginInput(int kind) {
    if (ui.input == kind) { SetForegroundWindow(gWnd); SetFocus(gWnd); return; } // odak kactiysa ikinci tik geri alir
    if (!ui.input) before = GetForegroundWindow();
    ui.input = kind; if (kind == IN_SEARCH) { ui.results.clear(); ui.sel = 0; searchOpen(); } ui.typed.clear(); ui.note.clear(); SetForegroundWindow(gWnd); SetFocus(gWnd); update(); paint();
}
static void endInput(bool giveBack) {
    if (!ui.input) return;
    bool search = ui.input == IN_SEARCH;
    ui.input = IN_NONE; ui.typed.clear(); if (giveBack && before && GetForegroundWindow() == gWnd) SetForegroundWindow(before);
    POINT p; RECT r; GetCursorPos(&p); GetWindowRect(gWnd, &r); hover = PtInRect(&r, p); if (search) { searchClose(); if (hover && ui.page == P_SEARCH) setPage(ui.home); } if (!hidden) { update(); paint(); }
}
static DWORD WINAPI openThread(void* a) { wstring* u = (wstring*)a; HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); ShellExecuteW(nullptr, L"open", u->c_str(), nullptr, nullptr, SW_SHOWNORMAL); if (SUCCEEDED(hr)) CoUninitialize(); delete u; return 0; }
static void openUrl(const wstring& u) { AllowSetForegroundWindow(ASFW_ANY); wstring* c = new wstring(u); HANDLE h = CreateThread(nullptr, 0, openThread, c, 0, nullptr); if (h) CloseHandle(h); else delete c; } // tarayici acilirken ada donmasin
static void collapse() { muteUntil = GetTickCount64() + 800; endInput(false); hover = false; update(); if (!isOpen()) settle(); } // disari bir sey acinca ada kapansin
static void searchYoutube(const wstring& q) { if (!q.empty()) openUrl(L"https://www.youtube.com/results?search_query=" + urlEncode(q)); }
static void submit() {
    wstring s = ui.typed; size_t a = s.find_first_not_of(L' '), b = s.find_last_not_of(L' '); s = a == wstring::npos ? L"" : s.substr(a, b - a + 1);
    if (ui.input == IN_CITY) { if (s.empty() || weatherBusy) return; ui.note = tr(L"Aranıyor"); weatherBusy = startWeather(s, true); paint(); return; }
    if (s.empty() && !(ui.input == IN_NONE && ui.media.ok)) return;
    if (s.empty()) s = ui.media.artist.empty() ? ui.media.title : ui.media.artist + L" " + ui.media.title;
    endInput(false); if (web.state == WEB_MISSING) { collapse(); searchYoutube(s); return; }
    hover = true; webGo(s); update(); paint();
}
static void paste() {
    if (!OpenClipboard(gWnd)) return;
    if (HANDLE h = GetClipboardData(CF_UNICODETEXT)) if (const wchar_t* c = (const wchar_t*)GlobalLock(h)) { for (; *c && *c != L'\r' && *c != L'\n' && ui.typed.size() < 120; ++c) if (*c >= 32) ui.typed += *c; GlobalUnlock(h); }
    CloseClipboard();
}
static void copyText(const wstring& s) { if (!OpenClipboard(gWnd)) return; EmptyClipboard(); if (HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, (s.size() + 1) * 2)) { memcpy(GlobalLock(h), s.c_str(), (s.size() + 1) * 2); GlobalUnlock(h); if (!SetClipboardData(CF_UNICODETEXT, h)) GlobalFree(h); } CloseClipboard(); }
static void runResult(int i) {
    if (i < 0 || i >= int(ui.results.size())) return; Result& e = ui.results[size_t(i)]; const wstring t = e.target; ui.sel = i;
    if (e.kind == RES_COPY) { copyText(t); e.sub = tr(L"Kopyalandı"); paint(); return; } if (e.kind == RES_NOTE) return;
    int k = e.kind; collapse(); if (k == RES_APP) appRun(t); else if (k == RES_YOUTUBE) searchYoutube(t); else openUrl(L"https://www.google.com/search?q=" + urlEncode(t));
}
static void openSearch() { ui.welcome = false; if (ui.page != P_SEARCH) setPage(P_SEARCH); beginInput(IN_SEARCH); }
static void onHotkey() { if (hidden || menuOpen) return; if (ui.input == IN_SEARCH) { endInput(true); hover = ui.welcome = false; if (ui.page == P_SEARCH) ui.home = ui.home > P_SCORERS ? int(P_TODAY) : ui.home; muteUntil = GetTickCount64() + 600; update(); if (!animating) paint(); } else openSearch(); }
// Ctrl + Alt, Turkce klavyede AltGr'dir: harf iceren kisayol yazmayi bozar, o yuzden yalniz bosluk kullanilir
static const struct { UINT mod; const wchar_t* name; } KEYS[] = { { 0, L"Kapalı" }, { MOD_CONTROL | MOD_ALT, L"Ctrl + Alt + Boşluk" }, { MOD_CONTROL | MOD_SHIFT, L"Ctrl + Shift + Boşluk" }, { MOD_ALT, L"Alt + Boşluk" } };
static bool keyTaken;
static void bindKeys() { UnregisterHotKey(gWnd, 1); UnregisterHotKey(gWnd, 2); keyTaken = cfg.key && !RegisterHotKey(gWnd, 1, KEYS[cfg.key].mod | MOD_NOREPEAT, VK_SPACE); if (cfg.key) RegisterHotKey(gWnd, 2, MOD_CONTROL | MOD_SHIFT | MOD_NOREPEAT, VK_F12); }
static void typed(wchar_t c) {
    wstring& t = ui.typed;
    if (c == 13) { if (ui.input == IN_SEARCH) runResult(ui.sel); else submit(); return; }
    if (c == 27) { endInput(true); return; }
    if (c == 22) paste();
    else if (c == 8) { if (!t.empty()) { bool pair = t.size() > 1 && IS_LOW_SURROGATE(t.back()); t.pop_back(); if (pair) t.pop_back(); } }
    else if (c == 127) { while (!t.empty() && t.back() == L' ') t.pop_back(); while (!t.empty() && t.back() != L' ') t.pop_back(); }
    else if (c >= 32 && t.size() < 120) t += c;
    if (ui.input == IN_SEARCH) searchUpdate(int(24 * scale + .5f));
    paint();
}
static void onWeather(WeatherReply* r) {
    weatherBusy = false;
    if (r->lookup && !r->found) ui.note = r->reached ? tr(L"Bu şehir bulunamadı, başka türlü yazmayı dene") : tr(L"Bağlantı kurulamadı");
    else { if (r->lookup) { cfg.city = r->city; cfg.lat = r->lat; cfg.lon = r->lon; saveConfig(); lastWeather = GetTickCount64(); ui.weather = Weather(); ui.note.clear(); if (ui.input == IN_CITY) endInput(true); }
        if (r->city == cfg.city) { if (r->w.ok) { ui.weather = r->w; ui.weatherFails = 0; } else { ui.weatherError = r->error; ++ui.weatherFails; } } }
    delete r; if (!animating) update(); paint();
}

// ---- durum ekrani: calismayan bir sey olunca sebebi gorunsun ----
static DWORD WINAPI statusThread(void* a) { wstring* s = (wstring*)a; MessageBoxW(nullptr, s->c_str(), tr(L"Dynamic Island for Windows durumu"), MB_OK | MB_SETFOREGROUND | MB_TOPMOST); delete s; return 0; }
static void showStatus() {
    auto yes = [](bool b) { return b ? tr(L"açık") : tr(L"kapalı"); }; wchar_t path[1024]; GetModuleFileNameW(nullptr, path, 1024); wchar_t build[32] = L"?"; DWORD n = sizeof build; RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", L"CurrentBuildNumber", RRF_RT_REG_SZ, nullptr, build, &n);
    SYSTEM_POWER_STATUS p{}; GetSystemPowerStatus(&p); static const wchar_t* WEB[] = { L"kapalı", L"açılıyor", L"hazır", L"bulunamadı" };
    wstring* s = new wstring(L"Sürüm: " APP_VERSION L"\nWindows: " + wstring(build) + tr(L"\nYer: ") + path + tr(L"\n\nMüzik: ") + mediaInfo() + tr(L"\n    ekranda: ") + (!ui.media.ok ? tr(L"şarkı yok") : ui.media.source + (ui.media.playing ? tr(L", çalıyor") : tr(L", duruyor")) + (ui.art ? tr(L", kapak var") : tr(L", kapak yok"))) + tr(L"\n\nSes: ") + audioInfo()
        + tr(L"\n\nTepkiler ") + yes(cfg.react) + tr(L", dalga ") + yes(cfg.wave) + tr(L", kapak rengi ") + yes(cfg.cover) + tr(L"\nPil: ") + ((p.BatteryFlag & 128) ? tr(L"yok") : L"%" + std::to_wstring(p.BatteryLifePercent)) + tr(L"\nHava: ") + (cfg.city.empty() ? tr(L"şehir seçilmedi") : ui.weather.ok ? tr(L"geldi") : tr(L"gelmedi, hata ") + std::to_wstring(ui.weatherError)) + tr(L"\nMaçlar: ") + (ui.data.okFixture ? tr(L"geldi") : tr(L"gelmedi")) + L"\nYouTube: " + tr(WEB[web.state]) + tr(L"\nBildirimler: ") + noteInfo() + tr(L"\nEkran görüntüsü: ") + (cfg.shots ? shotInfo() : tr(L"kapalı")) + (cfg.theme == THEME_GLASS ? L"\nGlass: " + std::to_wstring(glassMode()) : wstring()) + tr(L"\nSon geçiş: ") + frames.line);
    HANDLE h = CreateThread(nullptr, 0, statusThread, s, 0, nullptr); if (h) CloseHandle(h); else delete s;
}

// ---- menu ve fare ----
static void setPage(int p);
static int ask(const std::vector<MenuItem>& v) { menuOpen = true; int id = popupMenu(v, scale * .92f); menuOpen = false; return id; }
static const struct { int v; const wchar_t* n; } ZOOM[] = { { 100, L"Küçük" }, { 125, L"Normal" }, { 150, L"Büyük" }, { 175, L"Çok büyük" } };
static MenuItem item(int id, const wstring& t, bool check = false) { MenuItem m; m.id = id; m.text = t; m.check = check; return m; }
static std::vector<MenuItem> colorItems() { std::vector<MenuItem> v; for (int i = 0; i < THEME_COUNT; ++i) { MenuItem m = item(M_THEME + i, tr(THEME_NAMES[i]), cfg.theme == i); int keep = cfg.theme; cfg.theme = i; m.dot = i == THEME_GLASS ? 0x8A97A8 : palette().ground; cfg.theme = keep; if (i == THEME_TEAM && !m.check) m.note = cfg.team ? cfg.teamName : wstring(tr(L"önce takım seç")); v.push_back(m); } return v; }
static const wchar_t* const LANGS[] = { L"Windows dili", L"Türkçe", L"English", L"Deutsch", L"Français", L"Español", L"Italiano", L"Português", L"Русский", L"Azərbaycanca" };
static wstring updateText() { return !updatesOn() ? L"" : ui.update == UPD_READY ? tr(L"Yeni sürüm: ") + ui.newVersion : wstring(tr(ui.update == UPD_BUSY ? tr(L"Bakılıyor") : ui.update == UPD_NONE ? tr(L"Güncel") : ui.update == UPD_ERROR ? tr(L"Bakılamadı") : ui.update == UPD_FAILED ? tr(L"Olmadı, tekrar dene") : L"")); }
std::vector<SetRow> settingsRows(int tab) {
    auto on = [](int id, const wchar_t* t, bool v) { return SetRow{ id, tr(t), L"", 0, v }; }; auto pick = [](int id, const wchar_t* t, const wstring& v) { return SetRow{ id, tr(t), v, 1, false }; }; auto run = [](int id, const wchar_t* t, const wstring& v = L"") { return SetRow{ id, tr(t), v, 2, false }; };
    if (tab == 0) { wstring z; for (auto& k : ZOOM) if (k.v == cfg.zoom) z = tr(k.n); return { pick(M_COLORS, tr(L"Renk"), tr(THEME_NAMES[cfg.theme])), pick(M_SIZES, tr(L"Boyut"), z), pick(M_KEYS, tr(L"Kısayol"), keyTaken ? wstring(tr(L"başka program kullanıyor")) : wstring(tr(KEYS[cfg.key].name))), pick(M_LANGS, tr(L"Dil"), tr(LANGS[cfg.lang])), pick(M_CITY, tr(L"Şehir"), cfg.city.empty() ? wstring(tr(L"seçilmedi")) : cfg.city), on(M_AUTO, tr(L"Windows ile başlat"), autoStart()) }; }
    if (tab == 1) return { on(M_PAGE + P_MUSIC, tr(L"Müzik"), tabOn(P_MUSIC)), on(M_PAGE + P_YOUTUBE, L"YouTube", tabOn(P_YOUTUBE)), on(M_PAGE + P_APPS, tr(L"Uygulamalar ve raf"), tabOn(P_APPS)), on(M_PAGE + P_MATCH, tr(L"Maç"), tabOn(P_MATCH)), pick(M_TEAM, tr(L"Takım"), cfg.team ? cfg.teamName : wstring(tr(L"seçilmedi"))), on(M_LIVE, tr(L"Maç sırasında skoru göster"), cfg.livePill) };
    if (tab == 2) return { on(M_REACT, tr(L"Şarkı, ses ve pil"), cfg.react), on(M_WAVE, tr(L"Ses dalgası"), cfg.wave), on(M_COVER, tr(L"Kapak rengi"), cfg.cover), on(M_SHOT, tr(L"Ekran görüntüsü"), cfg.shots), on(M_NOTE, tr(L"Windows bildirimleri"), cfg.notes), on(M_DOWN, tr(L"Biten indirmeler"), cfg.downloads) };
    std::vector<SetRow> v = { { 0, tr(L"Sürüm"), APP_VERSION, 3, false } }; if (updatesOn()) { v.push_back(run(M_CHECK, ui.update == UPD_READY ? tr(L"Güncelle") : tr(L"Güncelleme denetle"), updateText())); v.push_back(on(M_UPDATES, tr(L"Yeni sürümü haber ver"), cfg.updates)); }
    v.push_back(run(M_STATUS, tr(L"Durum bilgisi"))); v.push_back(run(M_CENTER, tr(L"Adayı ortaya al"))); v.push_back(run(M_FOLDER, tr(L"Ayar klasörü"))); return v;
}
static void command(int id);
static bool askedUpdate; // kullanici kendi baktiysa sonucu ayar satirinda gorur
static void menu() {
    std::vector<MenuItem> v; auto rule = [&] { MenuItem m; m.line = true; v.push_back(m); }; v.push_back(item(M_SEARCH, tr(L"Ara"))); v.push_back(item(M_SETTINGS, tr(L"Ayarlar"))); MenuItem c = item(0, tr(L"Renk")); c.sub = colorItems(); c.note = tr(THEME_NAMES[cfg.theme]); v.push_back(c); rule();
    if (tabOn(P_MATCH)) v.push_back(item(M_TEAM, tr(cfg.team ? tr(L"Takımı değiştir") : tr(L"Takım seç")))); if (!ui.shot.path.empty()) v.push_back(item(M_LASTSHOT, tr(L"Son ekran görüntüsü"))); v.push_back(item(M_REFRESH, tr(L"Yenile"))); if (ui.update == UPD_READY) v.push_back(item(M_CHECK, tr(L"Güncelle"))); rule(); v.push_back(item(M_QUIT, tr(L"Kapat")));
    int id = ask(v); if (!inside()) hover = false; command(id);
}
static void showSettings(int tab) { ui.setTab = tab; ui.scroll = 0; openWelcome(60000); if (ui.page != P_SETTINGS) setPage(P_SETTINGS); else { update(); paint(); } }
static void pickFrom(const std::vector<MenuItem>& v) { int id = ask(v); if (!inside()) { hover = false; openWelcome(20000); } if (id) command(id); else { update(); if (!animating) paint(); } }
static void command(int id) {
    if (id == M_TEAM) { ui.pick = true; openWelcome(60000); ui.pickLeague = cfg.league; ui.scroll = 0; if (ui.page != P_MATCH) setPage(P_MATCH); else { update(); paint(); } return; }
    if (id == M_CITY) { if (ui.page != P_TODAY) setPage(P_TODAY); beginInput(IN_CITY); return; }
    if (id == M_SEARCH) { openSearch(); return; }
    if (id == M_SETTINGS) { showSettings(0); return; }
    if (id == M_COLORS) { pickFrom(colorItems()); return; }
    if (id == M_SIZES) { std::vector<MenuItem> v; for (auto& z : ZOOM) v.push_back(item(M_ZOOM + z.v, tr(z.n), cfg.zoom == z.v)); pickFrom(v); return; }
    if (id == M_KEYS) { std::vector<MenuItem> v; for (int i = 0; i < 4; ++i) v.push_back(item(M_KEY + i, tr(KEYS[i].name), cfg.key == i)); pickFrom(v); return; }
    if (id == M_LANGS) { std::vector<MenuItem> v; for (int i = 0; i < LNG_COUNT; ++i) v.push_back(item(M_LANG + i, tr(LANGS[i]), cfg.lang == i)); pickFrom(v); return; }
    if (id >= M_KEY && id < M_KEY + 4) { cfg.key = id - M_KEY; saveConfig(); bindKeys(); update(); paint(); return; }
    if (id >= M_LANG && id < M_LANG + LNG_COUNT) { cfg.lang = id - M_LANG; saveConfig(); update(); paint(); return; }
    if (id > M_PAGE && id <= M_PAGE + P_MATCH) { int p = id - M_PAGE; cfg.hide ^= 1 << p; saveConfig(); if (!tabOn(std::min(ui.home, int(P_MATCH)))) ui.home = P_TODAY; if (p == P_MATCH && tabOn(p)) { lastFull = 0; tick(); } update(); paint(); return; }
    if (id == M_DOWN || id == M_UPDATES) { bool& b = id == M_DOWN ? cfg.downloads : cfg.updates; b = !b; saveConfig(); update(); paint(); return; }
    if (id == M_CHECK) { if (ui.update == UPD_READY || ui.update == UPD_FAILED) { if (updateInstall()) ui.update = UPD_BUSY; } else if (updateCheck()) { ui.update = UPD_BUSY; askedUpdate = true; } update(); paint(); return; }
    if (!id) {} else if (id == M_LIVE) { cfg.livePill = !cfg.livePill; saveConfig(); }
    else if (id == M_REACT || id == M_WAVE || id == M_COVER) { bool& b = id == M_REACT ? cfg.react : id == M_WAVE ? cfg.wave : cfg.cover; b = !b; saveConfig(); }
    else if (id == M_SHOT || id == M_NOTE) { bool& b = id == M_SHOT ? cfg.shots : cfg.notes; b = !b; saveConfig(); }
    else if (id == M_LASTSHOT) { hover = false; showToast(TOAST_SHOT, 8000); muteUntil = GetTickCount64() + 800; }
    else if (id == M_STATUS) showStatus();
    else if (id == M_REFRESH) refresh(); else if (id == M_CENTER) { cfg.offset = 0; saveConfig(); } else if (id == M_AUTO) setAutoStart(!autoStart());
    else if (id == M_FOLDER) ShellExecuteW(nullptr, L"open", dataDir().c_str(), nullptr, nullptr, SW_SHOWNORMAL); else if (id == M_QUIT) { SendMessageW(gWnd, WM_CLOSE, 0, 0); return; }
    else if (id >= M_ZOOM) { cfg.zoom = id - M_ZOOM; saveConfig(); rescale(); freeDib(); freeListLogos(); }
    else if (id >= M_THEME) { cfg.theme = id - M_THEME; saveConfig(); }
    update(); paint();
}
// Uygulama ustunde sag tik
static void appMenu(AppItem a) {
    MenuItem one, two; one.id = 1; one.text = tr(a.pinned ? tr(L"Sabitlemeyi kaldır") : tr(L"Sabitle")); two.id = 2; two.text = tr(L"Listede gösterme"); int id = ask({ one, two });
    if (id == 1) appMark(a.target, a.name, a.pinned ? 0 : 1); else if (id == 2) appMark(a.target, a.name, -1);
    if (!inside()) hover = false; update(); if (!animating) paint();
}
static void setPage(int p) {
    if (p < 0 || p >= PAGES || p == ui.page) return; if (ui.page == P_SEND) sendStop();
    ui.from = ui.page; ui.fromScroll = ui.scroll; ui.dir = p > ui.page ? 1 : -1; ui.slide = 0; ui.scroll = 0; ui.note.clear(); if (!matchPage(p)) { ui.pick = false; if (ui.welcome && p != P_SETTINGS) { ui.welcome = false; hover = true; } } ui.page = p; if (p <= P_SCORERS && tabOn(std::min(p, int(P_MATCH)))) ui.home = p; if (matchPage(p)) ui.sub = p; if (animating) { layersNext(); buildLayers(); QueryPerformanceCounter(&prevT); } update();
}
// Tekerlek ekran degistirir. Listelerde once liste kayar; liste bitince, kisa bir duraklamadan sonraki tekerlek ekrana gecer.
static void wheel(int delta) {
    static int sum; static ULONGLONG moved, listMoved; ULONGLONG n = GetTickCount64();
    if (openT < .9f || ui.input || n < ui.goalUntil) return;
    if ((sum > 0) != (delta > 0)) sum = 0;
    sum += delta; if (std::abs(sum) < WHEEL_DELTA) return;
    int dir = sum < 0 ? 1 : -1; sum = 0;
    if (n - moved < 260) return; // hizli cevirince ekranlar atlanmasin
    int most = std::max(0, ui.listSize(ui.page) - ui.rows(ui.page)), to = std::clamp(ui.scroll + dir * (ui.page == P_MUSIC || ui.page == P_APPS || (matchPage(ui.page) && ui.picking()) || ui.page == P_SETTINGS ? 1 : 3), 0, most);
    if (to != ui.scroll) { ui.scroll = to; listMoved = n; paint(); return; }
    if (n - listMoved < 350) { listMoved = n; return; }
    if (ui.page > P_SCORERS) return; int to2 = ui.page + dir; while (to2 >= 0 && to2 < TABS && !tabOn(to2)) to2 += dir; // gizli sayfalar atlanir
    if (to2 >= 0 && to2 < (ui.picking() || !tabOn(P_MATCH) ? int(TABS) : int(P_SCORERS) + 1) && (to2 < TABS ? tabOn(to2) : true)) { moved = n; setPage(to2); }
}
static wstring carry; // raftan surukleniyor olabilecek dosya
static int hitAt(int x, int y) { float fx = x / scale - (curW - OPEN_W) / 2, fy = y / scale; for (size_t i = hits.size(); i--;) if (hits[i].r.Contains(fx, fy)) return hits[i].id; return HIT_NONE; }
static void slide(int x) { int i = sliding; if (i < 0 || i >= int(ui.apps.size())) return; float fx = x / scale - (curW - OPEN_W) / 2; int v = int(std::clamp((fx - MIX_X - 6) / (MIX_W - 12), 0.f, 1.f) * 100 + .5f); if (v == ui.apps[i].level && !ui.apps[i].mute) return; ui.apps[i].level = v; ui.apps[i].mute = false; audioSet(i, v); paint(); }
static void sendEnd() { KillTimer(gWnd, T_SEND); sendStop(); if (inside()) { hover = true; if (ui.page == P_SEND) setPage(ui.home); } else hover = false; update(); if (!animating) paint(); }
static void sendTick() { // QR ekrani acikken saniyede bir: bitince ya da unutulunca kendiliginden kapanir
    Sending& s = ui.send; if (!s.on) { KillTimer(gWnd, T_SEND); return; } ULONGLONG t = GetTickCount64() - s.since; if (sendBusy()) { if (s.state != SEND_DONE) s.since += std::min<ULONGLONG>(t, 1000); return; }
    if (t > (s.state == SEND_DONE ? 6000u : s.state >= SEND_GONE ? 15000u : 300000u)) sendEnd(); else if (s.state == SEND_WAIT && t >= 15000 && t < 16500 && !animating) paint(); // 15 saniyede okunmadiysa guvenlik duvari ipucu cikar
}
static void sendEvent(int what, int v) { Sending& s = ui.send; if (!s.on) return; if (what == SEND_CUT) { if (s.state != SEND_MOVE) return; what = SEND_SEEN; } if (what == SEND_SEEN && s.state == SEND_DONE) return; s.state = what; s.pct = v; s.since = GetTickCount64(); if (isOpen() && ui.page == P_SEND && !animating) paint(); }
static void shelfMenu(const wstring& path) {
    std::vector<MenuItem> m = { item(1, tr(L"Aç")) }; DWORD at = GetFileAttributesW(path.c_str()); if (path[0] != L'\\' && at != INVALID_FILE_ATTRIBUTES && !(at & FILE_ATTRIBUTE_DIRECTORY)) m.push_back(item(4, tr(L"Telefona gönder"))); m.push_back(item(2, tr(L"Klasörde göster"))); m.push_back(item(3, tr(L"Raftan çıkar")));
    int id = ask(m); if (!inside()) hover = false; if (id == 4) { sendStart(path); SetTimer(gWnd, T_SEND, 1000, nullptr); setPage(P_SEND); if (!animating) paint(); return; }
    if (id == 1) { collapse(); if (runnable(path)) fileReveal(path); else appRun(path); } else if (id == 2) { collapse(); fileReveal(path); } else if (id == 3) shelfDrop(path); update(); if (!animating) paint();
}
static void leagueMenu() {
    std::vector<MenuItem> v; for (int i = 0; i < LEAGUE_COUNT; ++i) { MenuItem m; m.id = i + 1; m.text = tr(LEAGUES[i].name); m.check = ui.pickLeague == LEAGUES[i].slug; v.push_back(m); }
    int id = ask(v); if (!inside()) { hover = false; if (id) openWelcome(30000); } // secilen lig gorunsun diye acik kalir
    if (id && ui.pending < 0 && ui.pickLeague != LEAGUES[id - 1].slug) { ui.pickLeague = LEAGUES[id - 1].slug; ui.pickLoaded.clear(); ui.pickTeams.clear(); ui.scroll = 0; }
    update(); if (!animating) paint();
}
static void click(int x, int y) {
    float fx = x / scale - (curW - OPEN_W) / 2, fy = y / scale;
    for (size_t i = hits.size(); i--;) if (hits[i].r.Contains(fx, fy)) {
        int id = hits[i].id;
        if (id >= HIT_RES && id < HIT_RES + 5) { runResult(id - HIT_RES); return; }
        if (id == HIT_SENDSTOP) { sendEnd(); return; } if (id == HIT_QR) { cfg.plainQr = !cfg.plainQr; saveConfig(); paint(); return; }
        if (id == HIT_SEARCH) { beginInput(IN_SEARCH); return; }
        if (id >= HIT_STAB && id < HIT_STAB + 4) { ui.setTab = id - HIT_STAB; ui.scroll = 0; paint(); return; }
        if (id >= HIT_SET && id < HIT_SET + ROWS) { auto l = settingsRows(ui.setTab); size_t k = size_t(ui.scroll + id - HIT_SET); if (k < l.size()) command(l[k].id); return; }
        if (id == HIT_ASEG || id == HIT_ASEG + 1) { ui.raf = id != HIT_ASEG; ui.scroll = 0; update(); paint(); return; }
        if (id == HIT_CLEAR) { shelfDrop(L""); return; }
        if (id >= HIT_APP && id < HIT_APP + 8 && ui.raf) { size_t k = size_t(ui.scroll * APP_COLS + id - HIT_APP); if (k < ui.shelf.size()) { wstring p = ui.shelf[k].path; collapse(); if (runnable(p)) fileReveal(p); else appRun(p); } return; }
        if (id == HIT_RETRY) { ui.pickLoaded.clear(); startTeams(ui.pickLeague); paint(); }
        else if (id == HIT_LEAGUE) leagueMenu();
        else if (id >= HIT_TEAM) { size_t k = size_t(ui.scroll * APP_COLS + id - HIT_TEAM); if (k < ui.pickTeams.size()) { ui.pending = int(k); if (ui.welcome) { ui.welcome = false; hover = true; } bool was = cfg.team != 0; applyTeam(); if (cfg.team || was) ui.pick = false; ui.scroll = 0; update(); paint(); } }
        else if (id >= HIT_APP) { size_t k = size_t(ui.scroll * APP_COLS + id - HIT_APP); wstring t = k < ui.launch.size() ? ui.launch[k].target : L""; collapse(); if (t.empty()) appPick(); else appRun(t); }
        else if (id >= HIT_SUB) setPage(P_MATCH + id - HIT_SUB);
        else if (id >= HIT_TAB) { endInput(true); hover = true; int p = id - HIT_TAB; if (p < P_MATCH) setPage(p); else if (!matchPage(ui.page)) setPage(ui.picking() ? int(P_MATCH) : ui.sub); } // mac sekmesi son bakilan yerden acilir
        else if (id == HIT_SEG) { ui.seg[ui.page] = !ui.seg[ui.page]; ui.scroll = 0; paint(); }
        else if (id == HIT_MIXER) { ui.mixer = !ui.mixer; ui.lyrics = false; ui.scroll = 0; if (ui.mixer) refreshApps(); update(); paint(); }
        else if (id == HIT_LYRICS) { ui.lyrics = !ui.lyrics; ui.mixer = false; ui.scroll = 0; update(); paint(); }
        else if (id >= HIT_MUTE && id < HIT_MUTE + MIX_ROWS) { int k = ui.scroll + id - HIT_MUTE; if (k < int(ui.apps.size())) { ui.apps[k].mute = !ui.apps[k].mute; audioMute(k, ui.apps[k].mute); paint(); } }
        else if (id == HIT_CITY) beginInput(IN_CITY); else if (id == HIT_YOUTUBE) beginInput(IN_YOUTUBE); else if (id == HIT_GO) { if (!ui.input && !web.home) { webGo(L""); paint(); } else submit(); }
        else if (id == HIT_BROWSER) { collapse(); openUrl(L"https://www.youtube.com/"); }
        else if (id == HIT_TOGGLE) { if (ui.media.toggle) mediaCommand(MEDIA_TOGGLE); } else if (id == HIT_NEXT) { if (ui.media.next) mediaCommand(MEDIA_NEXT); } else if (id == HIT_PREV) { if (ui.media.prev) mediaCommand(MEDIA_PREV); }
        else if (id == HIT_SEEK) mediaCommand(MEDIA_SEEK, int64_t(double(std::clamp((fx - T0 - 5) / (TW - 10), 0.f, 1.f)) * double(ui.media.end)));
        else if (id == HIT_SPOTIFY) { if (!ui.media.ok || ui.media.spotify) if (INT_PTR(ShellExecuteW(nullptr, L"open", L"spotify:", nullptr, nullptr, SW_SHOWNORMAL)) <= 32) openUrl(L"https://open.spotify.com"); }
        else if (int f = fotmobId(cfg.team)) ShellExecuteW(nullptr, L"open", (L"https://www.fotmob.com/teams/" + std::to_wstring(f) + L"/overview").c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        return;
    }
}
static void appbar(DWORD msg) { APPBARDATA a{}; a.cbSize = sizeof a; a.hWnd = gWnd; a.uCallbackMessage = WM_APPBAR; SHAppBarMessage(msg, &a); }

static LRESULT CALLBACK proc(HWND h, UINT msg, WPARAM w, LPARAM l) {
    static UINT taskbar = RegisterWindowMessageW(L"TaskbarCreated");
    switch (msg) {
    case WM_FRAME: InterlockedExchange(&frameWaiting, 0); if (animating && LONG(w) == frameRun) step(); return 0;
    case WM_TIMER:
        if (menuOpen && (w == T_SECOND || w == T_WAVE)) return 0; // menu acikken ada cizilmesin
        if (w == T_ANIM) step(); else if (w == T_TICK) tick(); else if (w == T_SECOND) { if (ui.mixer) refreshApps(); if (!animating) paint(); } else if (w == T_WAVE) waveTick(); else if (w == T_SONG) { KillTimer(h, w); if (ui.media.ok && ui.media.playing) showToast(TOAST_SONG, 3200); }
        else if (w == T_SEND) sendTick();
        else if (w == T_WELCOME) { KillTimer(h, w); if (ui.welcome) { ui.welcome = false; update(); } }
        else if (w == T_UPDATE) { SetTimer(h, w, 86400000, nullptr); if (cfg.updates && ui.update != UPD_BUSY) updateCheck(); }
        else if (w == T_LYRIC) { watchLyrics(); if (!animating && !menuOpen) paint(); }
        else if (w == T_TOAST) { KillTimer(h, w); if (ui.toast >= TOAST_SHOT && ui.toastA > 0 && !isOpen() && !hidden && inside()) { ui.toastUntil = GetTickCount64() + 900; SetTimer(h, T_TOAST, 930, nullptr); } else if (!nextMail()) update(); } // fare ustundeyken bekler
        else if (w == T_GLASS) { RECT a; GetWindowRect(h, &a); if (!animating && !menuOpen && dib && glassTick(h, a, (BYTE*)bits, dibW * 4, scale)) paint(); }
        else if (w == T_HOVER) { bool in = inside(); if (in != hover && !menuOpen) { hover = in; update(); } }
        else if (w == T_WEB) { KillTimer(h, w); if (isOpen() && ui.page == P_YOUTUBE && !animating) { webShow(webRect(), int(R_CARD * scale)); paint(); } }
        else if (w == T_WEBOFF) { KillTimer(h, w); webClose(); }
        else if (w == T_MEDIA) { KillTimer(h, w); mediaStop(); }
        else { KillTimer(h, w);
#ifdef ISLAND_TEST
            if (w == T_TEST) { SetTimer(h, T_TEST, 200, nullptr); if (FILE* f = fopen("Z:\\home\\claude\\mock\\event", "r")) { char k[8]; int v = 0; if (fscanf(f, "%7s %d", k, &v) == 2) { if (*k == 'v') PostMessageW(h, WM_VOLUME, abs(v), v < 0); else if (*k == 'n') mediaCommand(MEDIA_NEXT); else if (*k == 't') mediaCommand(MEDIA_TOGGLE); else if (*k == 'h') onHotkey(); else if (*k == 'm') onNote(new Note{ L"Örnek Kişi " + std::to_wstring(v), L"Akşam maçı nerede izliyoruz, haber verirsen ona göre çıkarım", L"C:\\Oyun\\Uzun Adlı notepad.exe", v % 2 ? roundIcon(v == 1 ? appIcon(L"C:\\Oyun\\Uzun Adlı notepad.exe", 100) : new Bitmap(L"Z:\\home\\claude\\ikon.png"), 50) : nullptr }); else { ui.battery = abs(v); ui.charging = v > 0; showToast(TOAST_POWER, 3500); } } fclose(f); DeleteFileA("Z:\\home\\claude\\mock\\event"); } return 0; }
#endif
            if (w == T_OPEN) { if (GetTickCount64() < muteUntil || tappable() || ownDrag) return 0; POINT p; RECT r; GetCursorPos(&p); GetWindowRect(h, &r); if (!PtInRect(&r, p) || pressed) return 0; hover = true; } update(); }
        return 0;
    case WM_MOUSEMOVE: {
        if (ui.welcome && !menuOpen && openT > .9f && inside()) visited = true;
        if (ui.page != P_YOUTUBE) KillTimer(h, T_HOVER);
        if (!tracking) { TRACKMOUSEEVENT t = { sizeof t, TME_LEAVE, h, 0 }; tracking = TrackMouseEvent(&t); }
        if (sliding >= 0) { slide(GET_X_LPARAM(l)); return 0; }
        if (pressed && !carry.empty()) { POINT p; GetCursorPos(&p); if (std::abs(p.x - pressAt.x) + std::abs(p.y - pressAt.y) > 6) { wstring f = carry; carry.clear(); pressed = false; ReleaseCapture(); hover = ui.welcome = false; update(); shotDrag(f); muteUntil = GetTickCount64() + 400; } return 0; } // raftan disari surukleme: ada kapanir ki altindaki pencereye birakilabilsin
        if (pressed && tappable()) { POINT p; GetCursorPos(&p); if ((ui.toast == TOAST_SHOT || ui.toast == TOAST_FILE) && std::abs(p.x - pressAt.x) + std::abs(p.y - pressAt.y) > 6) { pressed = false; ReleaseCapture(); ui.toastUntil = GetTickCount64() + 60000; SetTimer(h, T_TOAST, 60030, nullptr); shotDrag(ui.toast == TOAST_FILE ? ui.got.path : ui.shot.path); ui.toastUntil = GetTickCount64() + 700; SetTimer(h, T_TOAST, 730, nullptr); } return 0; }
        if (pressed) { POINT p; GetCursorPos(&p); if (!dragging && std::abs(p.x - pressAt.x) > 5) dragging = true; if (dragging) { cfg.offset = pressOffset + int((p.x - pressAt.x) / scale); paint(); } }
        else if (!hover && !tappable()) SetTimer(h, T_OPEN, 140, nullptr); // ustunden gecerken acilmasin
        return 0; }
    case WM_MOUSELEAVE: tracking = false; KillTimer(h, T_OPEN); if (ui.welcome && !menuOpen && visited && !inside()) { ui.welcome = false; hover = true; } /* menuden gelen fare disaridaysa ada acik bekler */ if (sliding >= 0) return 0;
        if (inside()) { SetTimer(h, T_HOVER, 200, nullptr); return 0; } /* Windows menu kapaninca ya da fare YouTube penceresine gecince de bu mesaji yollar; gercekten cikti mi diye bakilir */ if (hover && !menuOpen) { hover = false; update(); } return 0;
    case WM_LBUTTONDOWN: { int id = openT > .9f && ui.page == P_MUSIC && ui.mixer ? hitAt(GET_X_LPARAM(l), GET_Y_LPARAM(l)) : 0; if (id >= HIT_VOL && id < HIT_VOL + MIX_ROWS) { sliding = ui.scroll + id - HIT_VOL; SetCapture(h); slide(GET_X_LPARAM(l)); return 0; } }
        carry.clear(); if (openT > .9f && ui.page == P_APPS && ui.raf) { int id = hitAt(GET_X_LPARAM(l), GET_Y_LPARAM(l)); size_t k = size_t(ui.scroll * APP_COLS + id - HIT_APP); if (id >= HIT_APP && id < HIT_APP + 8 && k < ui.shelf.size()) carry = ui.shelf[k].path; }
        pressed = true; dragging = false; GetCursorPos(&pressAt); pressOffset = cfg.offset; SetCapture(h); return 0;
    case WM_LBUTTONUP: { if (sliding >= 0) { sliding = -1; ReleaseCapture(); if (!inside()) { hover = false; update(); } return 0; }
        bool was = pressed && !dragging, drag = dragging; pressed = dragging = false; ReleaseCapture();
        if (drag) saveConfig(); else if (was && tappable()) { if (ui.toast == TOAST_UPDATE) { if (ui.update != UPD_BUSY && updateInstall()) { ui.update = UPD_BUSY; ui.toastUntil = GetTickCount64() + 60000; SetTimer(h, T_TOAST, 60030, nullptr); layersStale(); paint(); } return 0; }
            wstring t = ui.toast == TOAST_SHOT ? ui.shot.path : ui.toast == TOAST_FILE ? ui.got.path : ui.mail.target; bool show = ui.toast == TOAST_FILE && runnable(t); /* inen program sormadan calistirilmaz, klasorde gosterilir */ ui.toastUntil = 0; muteUntil = GetTickCount64() + 800; update(); if (show) fileReveal(t); else if (!t.empty()) appRun(t); } else if (was) { if (openT > .9f) click(GET_X_LPARAM(l), GET_Y_LPARAM(l)); else { hover = true; update(); } } return 0; }
    case WM_CAPTURECHANGED: sliding = -1; pressed = dragging = false; return 0;
    case WM_RBUTTONUP: { int id = openT > .9f && ui.page == P_APPS ? hitAt(GET_X_LPARAM(l), GET_Y_LPARAM(l)) : 0; size_t k = size_t(ui.scroll * APP_COLS + id - HIT_APP); if (id >= HIT_APP && ui.raf && k < ui.shelf.size()) shelfMenu(ui.shelf[k].path); else if (id >= HIT_APP && !ui.raf && k < ui.launch.size()) appMenu(ui.launch[k]); else menu(); return 0; }
    case WM_CLIPBOARDUPDATE: if (cfg.shots && !hidden) shotCheck(int(SHOT_W * scale + .5f)); return 0;
    case WM_SHOT: { Shot* s = (Shot*)l; delete ui.shot.thumb; ui.shot = *s; delete s; showToast(TOAST_SHOT, 8000); return 0; }
    case WM_NOTE: onNote((Note*)l); return 0;
    case WM_HOTKEY: if (w == 1) onHotkey(); else if (w == 2) PostMessageW(h, WM_CLOSE, 0, 0); return 0;
    case WM_KEYDOWN: if (ui.input == IN_SEARCH && (w == VK_UP || w == VK_DOWN) && !ui.results.empty()) { int n = int(ui.results.size()); ui.sel = (ui.sel + (w == VK_DOWN ? 1 : n - 1)) % n; paint(); } return 0;
    case WM_SEARCH: searchReply(int(w), (void*)l, int(24 * scale + .5f)); if (ui.page == P_SEARCH && isOpen() && !animating) paint(); return 0;
    case WM_SEND: if (sendMine(w)) sendEvent(int(w & 255), int(l)); return 0;
    case WM_SHELF: if (w == 1) { ShelfItem* x = (ShelfItem*)l; delete ui.got.icon; ui.got = *x; delete x; layersStale(); showToast(TOAST_FILE, 7000); if (isOpen() && ui.page == P_APPS && ui.raf) shelfLoad(); }
        else { auto* v = (std::vector<ShelfItem>*)l; ui.shelf.swap(*v); for (auto& x : *v) delete x.icon; delete v; if (isOpen() && ui.page == P_APPS && !animating) paint(); } return 0;
    case WM_UPDATE: { wstring* v = (wstring*)l; ui.update = int(w); if (w == UPD_READY) { ui.newVersion = *v; if (!askedUpdate) showToast(TOAST_UPDATE, 9000); } else if (w == UPD_FAILED) showToast(TOAST_UPDATE, 5000); askedUpdate = false; delete v; if (!animating) paint(); return 0; }
    case WM_LYRICS: { Lyrics* x = (Lyrics*)l; if (x->key == ui.words.key) { ui.words = std::move(*x); watchLyrics(); if (isOpen() && !animating) paint(); } delete x; return 0; }
    case WM_APPLIST: { auto* v = (std::vector<AppItem>*)l; std::swap(ui.launch, *v); for (auto& x : *v) delete x.icon; delete v; ui.launchOk = true; if (isOpen() && !animating) paint(); return 0; }
    case WM_APPDRAG: if (w >= 3) { ui.side = int(w) - 3; if (animating) layersStale(); else paint(); return 0; }
        ui.drop = w == 1; if (w == 1) { ui.side = 0; endInput(false); hover = true; if (ui.page != P_APPS) setPage(P_APPS); } else { if (w == 2) { ui.raf = l == 0; ui.scroll = 0; } if (w == 0 || !inside()) hover = false; } update(); if (animating) layersStale(); else paint(); return 0;
    case WM_CHAR: if (ui.input) typed(wchar_t(w)); return 0;
#ifdef ISLAND_TEST
    case WM_ACTIVATE: if (GetForegroundWindow() && LOWORD(w) == WA_INACTIVE && !menuOpen) endInput(false); // Wine, pencere yoneticisi olmayinca odagi hemen geri alir
        return 0;
#else
    case WM_ACTIVATE: if (LOWORD(w) == WA_INACTIVE && !menuOpen) endInput(false); return 0;
#endif
    case WM_WEB: if (w == 1) webFail(); if (!animating) update(); if (!hidden) paint(); return 0;
    case WM_VIDEO: { wstring* s = (wstring*)l; collapse(); openUrl(w == 2 ? *s : w == 1 ? L"https://www.youtube.com/shorts/" + *s : L"https://www.youtube.com/watch?v=" + *s); delete s; return 0; }
    case WM_WEATHER: onWeather((WeatherReply*)l); return 0;
    case WM_MEDIA: onMedia((MediaReply*)l); return 0;
    case WM_VOLUME: { static int v = -1, m = -1; if (v == int(w) && m == int(l)) return 0; v = int(w); m = int(l); ui.volume = v; ui.muted = m; if (ui.mixer && isOpen() && !ui.apps.empty() && sliding < 0) { ui.apps[0].level = v; ui.apps[0].mute = m; if (!animating) paint(); } showToast(TOAST_VOLUME, 1600); return 0; }
    case WM_AUDIODEV: audioBind(); refreshApps(); return 0;
    case WM_POWERBROADCAST: if (w == PBT_APMPOWERSTATUSCHANGE || w == PBT_APMRESUMEAUTOMATIC) onPower(); return TRUE;
    case WM_MOUSEWHEEL: wheel(GET_WHEEL_DELTA_WPARAM(w)); return 0;
    case WM_SETCURSOR: SetCursor(LoadCursorW(nullptr, IDC_ARROW)); return TRUE;
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_TEAMS: { TeamList* t = (TeamList*)l; if (t->slug == ui.pickLeague && ui.pending < 0) { ui.pickTeams.swap(t->teams); ui.pickLoaded = t->slug; if (isOpen() && !animating) paint(); } delete t; return 0; }
    case WM_DATA: { Data* d = (Data*)l; if (d->team != cfg.team) { delete d; return 0; } // takim bu arada degisti
        Match keep = ui.data.live; bool had = ui.data.hasLive && keep.sofa; ui.failed = !d->okFixture; std::swap(ui.data, *d); delete d; if (had && !ui.data.hasLive) { ui.data.live = keep; ui.data.hasLive = true; }
        for (auto& t : ui.data.table[0]) if (t.id == cfg.team) ui.teamName = t.name;
        update(); paint(); return 0; }
    case WM_LIVE: onLive((Match*)l); return 0;
    case WM_LOGOS: dropLogoMisses(); teamPalette(); update(); paint(); return 0;
    case WM_WORK_DONE: working = false; if (ui.pending >= 0) { applyTeam(); update(); paint(); } HeapCompact(GetProcessHeap(), 0); return 0;
    case WM_APPBAR: // tam ekran oyun ya da film acilinca gizlen
        if (w == ABN_FULLSCREENAPP) { hidden = l != 0; if (hidden) { framesStop(); layersFree(); animating = false; hover = false; endInput(false); watchMedia(false); watchWeb(false); watchGlass(); ShowWindow(h, SW_HIDE); freeDib(); } else { ShowWindow(h, SW_SHOWNOACTIVATE); SetWindowPos(h, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); tick(); } }
        return 0;
    case WM_DPICHANGED: rescale(); freeDib(); freeListLogos(); update(); paint(); return 0;
    case WM_DISPLAYCHANGE: case WM_SETTINGCHANGE: paint(); return 0;
    case WM_TIMECHANGE: tick(); return 0;
    case WM_CLOSE: appsDrop(false); shotWatch(false); notesWatch(false, 0); downloadsWatch(false, 0); watchWeb(false); webClose(); DestroyWindow(h); return 0; // YouTube penceresi adadan once kapanir
    case WM_DESTROY: sendStop(); framesStop(); mediaStop(); appbar(ABM_REMOVE); PostQuitMessage(0); return 0;
    }
    if (msg == taskbar && taskbar) { appbar(ABM_NEW); return 0; }
    return DefWindowProcW(h, msg, w, l);
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR cmd, int) {
    if (wcsstr(cmd, L"--kaldir")) { loadConfig(); uninstall(wcsstr(cmd, L"--silent") != nullptr); return 0; }
    if (wcsstr(cmd, L"--silent")) return silentInstall(true) ? 0 : 1;
    if (wcsstr(cmd, L"--guncelle")) { loadConfig(); silentInstall(); return 0; }
#ifndef ISLAND_TEST
    if (offerInstall()) return 0;
#endif
    HANDLE one = CreateMutexW(nullptr, TRUE, L"Local\\" APP); if (GetLastError() == ERROR_ALREADY_EXISTS) return 0;
    bool first = loadConfig(); ui.teamName = cfg.teamName; drawInit(); teamPalette(); QueryPerformanceFrequency(&freq);
    WNDCLASSW wc{}; wc.lpfnWndProc = proc; wc.hInstance = inst; wc.lpszClassName = APP; RegisterClassW(&wc);
    gWnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, APP, APP, WS_POPUP, 0, 0, 10, 10, nullptr, nullptr, inst, nullptr); if (!gWnd) return 1;
    HDC s = GetDC(nullptr); memDC = CreateCompatibleDC(s); rescale(); ReleaseDC(nullptr, s);
    OleInitialize(nullptr); appsDrop(true); tintStep(-1);
#ifdef ISLAND_TEST
    SetTimer(gWnd, T_TEST, 200, nullptr);
#endif
    curW = pillW = pillWidth(memDC); paint(); ShowWindow(gWnd, SW_SHOWNOACTIVATE); appbar(ABM_NEW); SetTimer(gWnd, T_TICK, 30000, nullptr); tick(); audioStart(); onPower();
    bindKeys(); updateClean(); if (updatesOn()) SetTimer(gWnd, T_UPDATE, 45000, nullptr);
    if (first) { ui.page = P_MATCH; ui.home = P_TODAY; openWelcome(90000); update(); } // ilk acilis: takim secme ekrani kendiliginden gelir
    MSG m; while (GetMessageW(&m, nullptr, 0, 0) > 0) { TranslateMessage(&m); DispatchMessageW(&m); }
#ifdef ISLAND_TEST
    fprintf(stderr, "dongu bitti\n"); fflush(stderr);
#endif
    for (auto& x : ui.launch) delete x.icon; ui.launch.clear(); for (auto& x : ui.shelf) delete x.icon; searchClose(); delete ui.got.icon; delete ui.shot.thumb; delete ui.mail.icon; for (auto* n : mails) { delete n->icon; delete n; } audioEnd(); freeDib(); DeleteDC(memDC); delete ui.art; ui.art = nullptr; drawEnd(); CloseHandle(one);
#ifdef ISLAND_TEST
    fprintf(stderr, "cikis\n"); fflush(stderr);
#endif
    return 0;
}
