// YouTube sayfasi: Windows'taki WebView2 (Edge) bileseni, adanin ustune oturan ayri bir pencerede.
// Tarayicidaki cerezlere dokunulmaz; oturumu kullanici burada kendisi acar ve yalniz %LOCALAPPDATA%\DynamicIsland\web icinde saklanir.
// Bilesen yalniz sayfa acikken yasar. Arayuzler WebView2 SDK'daki sira numarasiyla cagrilir (IUnknown ilk 3 yer).
#include "ui.h"
#include <objbase.h>

template <class... A> static HRESULT call(IUnknown* o, int slot, A... a) { return ((HRESULT(STDMETHODCALLTYPE*)(void*, A...))(*(void***)o)[slot])(o, a...); }
struct Handler final : IUnknown { // iki parametreli Invoke: (sonuc ya da gonderen, nesne)
    typedef void (*Fn)(void*, IUnknown*); LONG n = 0; GUID id; Fn fn; Handler(const GUID& i, Fn f) : id(i), fn(f) {}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID r, void** o) override { if (r == IID_IUnknown || r == id) { *o = this; AddRef(); return S_OK; } *o = nullptr; return E_NOINTERFACE; }
    ULONG STDMETHODCALLTYPE AddRef() override { return ULONG(InterlockedIncrement(&n)); }
    ULONG STDMETHODCALLTYPE Release() override { LONG k = InterlockedDecrement(&n); if (!k) delete this; return ULONG(k); }
    virtual HRESULT STDMETHODCALLTYPE Invoke(void* a, IUnknown* b) { fn(a, b); return S_OK; }
};
static const GUID H_ENV = { 0x4e8a3389, 0xc9d8, 0x4bd2, { 0xb6, 0xb5, 0x12, 0x4f, 0xee, 0x6c, 0xc1, 0x4d } }, H_CTL = { 0x6c4819f3, 0xc9b7, 0x4260, { 0x81, 0x27, 0xc9, 0xf5, 0xbd, 0xe7, 0xf6, 0x8c } },
    H_NAV = { 0x9adbe429, 0xf36d, 0x432b, { 0x9d, 0xdc, 0xf8, 0x88, 0x1f, 0xbd, 0x76, 0xe3 } }, H_SRC = { 0x3c067f9f, 0x5388, 0x4772, { 0x8b, 0x48, 0x79, 0xf7, 0xef, 0x1a, 0xb3, 0x7c } }, H_NEW = { 0xd4c185fe, 0xc81c, 0x4989, { 0x97, 0xaf, 0x2d, 0x3f, 0xa7, 0xab, 0x56, 0x51 } },
    H_MSG = { 0x57213f19, 0x00e6, 0x49fa, { 0x8e, 0x07, 0x89, 0x8e, 0xa0, 0x1e, 0xcb, 0xd2 } }, H_FAIL = { 0x79e0aea4, 0x990b, 0x42d9, { 0xaa, 0x1d, 0x0f, 0xcc, 0x2e, 0x5b, 0xc7, 0xf1 } }, I_WEB13 = { 0xf75f09a8, 0x667e, 0x4983, { 0x88, 0xd6, 0xc8, 0x77, 0x3f, 0x31, 0x5e, 0x84 } };
enum { ENV_CONTROLLER = 3, CTL_VISIBLE = 4, CTL_BOUNDS = 6, CTL_ZOOM = 8, CTL_CLOSE = 24, CTL_WEB = 25, WEB_SETTINGS = 3, WEB_SOURCE = 4, WEB_GO = 5, WEB_ON_NAV = 7, WEB_ON_SOURCE = 11, WEB_ON_FAIL = 25, WEB_SCRIPT = 27, WEB_ON_MSG = 34, WEB_ON_NEW = 44, WEB13_PROFILE = 105,
    PROFILE_SCHEME = 9, SET_STATUS = 10, SET_DEVTOOLS = 12, SET_MENU = 14, ARG_URI = 3, NAV_CANCEL = 8, NEW_HANDLED = 6, MSG_SOURCE = 3, MSG_TEXT = 5 };

WebState web;
static HWND wnd; static IUnknown *env, *ctl, *view; static wstring target; static RECT area; static HMODULE dll;
static const wchar_t* HOME = L"https://m.youtube.com/?persist_app=1&app=m";
// Bir videoya basilinca bilesen icinde acilmaz; numarasi programa bildirilir.
static const wchar_t* SCRIPT = LR"((()=>{if(!/(^|\.)youtube\.com$/.test(location.hostname))return;addEventListener('click',e=>{const a=e.target.closest&&e.target.closest('a[href]');if(!a)return;let u;try{u=new URL(a.href)}catch{return}
if(!/(^|\.)youtube\.com$/.test(u.hostname))return;const s=u.pathname.match(/^\/shorts\/([\w-]{11})/),v=u.pathname==='/watch'&&u.searchParams.get('v');if(!s&&!v)return;e.preventDefault();e.stopImmediatePropagation();chrome.webview.postMessage(s?'s'+s[1]:'v'+v)},true)})())";

static wstring str(IUnknown* o, int slot) { LPWSTR s = nullptr; wstring r; if (o && SUCCEEDED(call(o, slot, &s)) && s) { r = s; CoTaskMemFree(s); } return r; }
static wstring hostOf(const wstring& u) { if (u.compare(0, 8, L"https://")) return L""; size_t e = u.find_first_of(L"/?#", 8); wstring h = u.substr(8, e == wstring::npos ? e : e - 8); return h.find_first_of(L"@\\") == wstring::npos ? h : L""; }
static bool under(const wstring& h, const wchar_t* d) { size_t n = wcslen(d); return h == d || (h.size() > n && !h.compare(h.size() - n, n, d) && h[h.size() - n - 1] == L'.'); }
static bool youtube(const wstring& u) { return under(hostOf(u), L"youtube.com"); }
static bool allowed(const wstring& u) { wstring h = hostOf(u); return u == L"about:blank" || under(h, L"youtube.com") || under(h, L"google.com") || !h.compare(0, 16, L"accounts.google.") || !h.compare(0, 15, L"consent.google."); }
static bool openVideo(const wstring& id, bool shorts) {
    if (id.size() != 11) return false;
    for (wchar_t c : id) if (!((c >= L'0' && c <= L'9') || ((c | 32) >= L'a' && (c | 32) <= L'z') || c == L'-' || c == L'_')) return false;
    PostMessageW(gWnd, WM_VIDEO, shorts, LPARAM(new wstring(id))); return true;
}
static void changed() { PostMessageW(gWnd, WM_WEB, 0, 0); }
static void fail() { PostMessageW(gWnd, WM_WEB, 1, 0); } // geri cagri icindeyken kapatilmaz
void webFail() { webClose(); web.state = WEB_MISSING; }

static void onSource(void*, IUnknown*) { wstring u = str(view, WEB_SOURCE), h = hostOf(u); size_t p = u.find(L'/', 8); wstring path = p == wstring::npos ? L"/" : u.substr(p, u.find_first_of(L"?#", p) - p); web.home = youtube(u) && path == L"/"; web.login = under(h, L"accounts.google.com") || under(h, L"accounts.youtube.com"); changed(); }
static void onNav(void*, IUnknown* a) { wstring u = str(a, ARG_URI); if (allowed(u)) return; call(a, NAV_CANCEL, BOOL(TRUE)); if (!hostOf(u).empty()) PostMessageW(gWnd, WM_VIDEO, 2, LPARAM(new wstring(u))); }
static void onNew(void*, IUnknown* a) { call(a, NEW_HANDLED, BOOL(TRUE)); wstring u = str(a, ARG_URI); if (allowed(u)) { if (view) call(view, WEB_GO, u.c_str()); } else if (!hostOf(u).empty()) PostMessageW(gWnd, WM_VIDEO, 2, LPARAM(new wstring(u))); }
static void onMsg(void*, IUnknown* a) { wstring m = str(a, MSG_TEXT); if (youtube(str(a, MSG_SOURCE)) && m.size() == 12 && (m[0] == L'v' || m[0] == L's')) openVideo(m.substr(1), m[0] == L's'); }
static void onFail(void*, IUnknown*) { fail(); }

static void bounds() { if (!ctl) return; RECT r; GetClientRect(wnd, &r); call(ctl, CTL_BOUNDS, r); }
static void onController(void* hr, IUnknown* c) {
    if (FAILED(HRESULT(LONG_PTR(hr))) || !c) { if (web.state == WEB_LOADING) fail(); return; }
    if (web.state != WEB_LOADING || ctl) { call(c, CTL_CLOSE); return; } // beklerken sayfa kapandi
    ctl = c; ctl->AddRef(); if (FAILED(call(ctl, CTL_WEB, &view)) || !view) { fail(); return; }
    IUnknown *set = nullptr, *w13 = nullptr, *prof = nullptr; int64_t t;
    if (SUCCEEDED(call(view, WEB_SETTINGS, &set)) && set) { call(set, SET_STATUS, BOOL(FALSE)); call(set, SET_DEVTOOLS, BOOL(FALSE)); call(set, SET_MENU, BOOL(FALSE)); set->Release(); }
    if (SUCCEEDED(view->QueryInterface(I_WEB13, (void**)&w13)) && w13) { if (SUCCEEDED(call(w13, WEB13_PROFILE, &prof)) && prof) { call(prof, PROFILE_SCHEME, 2); prof->Release(); } w13->Release(); } // koyu tema
    auto on = [&](int slot, const GUID& id, Handler::Fn f) { Handler* h = new Handler(id, f); h->AddRef(); call(view, slot, (IUnknown*)h, &t); h->Release(); };
    on(WEB_ON_NAV, H_NAV, onNav); on(WEB_ON_SOURCE, H_SRC, onSource); on(WEB_ON_NEW, H_NEW, onNew); on(WEB_ON_MSG, H_MSG, onMsg); on(WEB_ON_FAIL, H_FAIL, onFail);
    call(view, WEB_SCRIPT, SCRIPT, (IUnknown*)nullptr); call(ctl, CTL_ZOOM, double(cfg.zoom) / 125); bounds(); call(ctl, CTL_VISIBLE, BOOL(TRUE)); call(view, WEB_GO, target.c_str());
    web.state = WEB_READY; changed();
}
static void onEnvironment(void* hr, IUnknown* e) {
    if (web.state != WEB_LOADING) return;
    if (FAILED(HRESULT(LONG_PTR(hr))) || !e) { fail(); return; }
    env = e; env->AddRef(); Handler* h = new Handler(H_CTL, onController); h->AddRef(); if (FAILED(call(env, ENV_CONTROLLER, wnd, (IUnknown*)h))) { h->Release(); fail(); return; } h->Release();
}
static bool loadDll() {
    if (dll) return true;
#ifdef ISLAND_TEST
    if (const char* f = getenv("ISLAND_WEB")) { dll = LoadLibraryA(f); return dll; }
#endif
    HRSRC r = FindResourceW(nullptr, MAKEINTRESOURCEW(2), RT_RCDATA); HGLOBAL g = r ? LoadResource(nullptr, r) : nullptr; const void* d = g ? LockResource(g) : nullptr; DWORD n = r ? SizeofResource(nullptr, r) : 0, k = 0; if (!d) return false;
    wstring path = dataDir() + L"\\WebView2Loader.dll"; HANDLE f = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr); if (f == INVALID_HANDLE_VALUE) return false;
    bool ok = WriteFile(f, d, n, &k, nullptr) && k == n; CloseHandle(f); if (ok) dll = LoadLibraryExW(path.c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32); return dll;
}
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_SIZE) bounds();
    if (m == WM_CLOSE) return 0;
    if (m == WM_ACTIVATE) PostMessageW(gWnd, WM_WEB, 0, 0);
    return DefWindowProcW(h, m, w, l);
}
static void start() {
    if (web.state != WEB_OFF) return;
    static bool com = false; if (!com) { com = true; CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); WNDCLASSW c{}; c.lpfnWndProc = proc; c.hInstance = GetModuleHandleW(nullptr); c.lpszClassName = L"DynamicIslandWeb"; c.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH); c.hCursor = LoadCursorW(nullptr, IDC_ARROW); RegisterClassW(&c); }
    typedef HRESULT(STDMETHODCALLTYPE * Create)(LPCWSTR, LPCWSTR, IUnknown*, IUnknown*); Create create = loadDll() ? (Create)(void*)GetProcAddress(dll, "CreateCoreWebView2EnvironmentWithOptions") : nullptr;
    if (!wnd) wnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, L"DynamicIslandWeb", L"YouTube", WS_POPUP | WS_CLIPCHILDREN, area.left, area.top, area.right - area.left, area.bottom - area.top, gWnd, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!create || !wnd) { web.state = WEB_MISSING; changed(); return; }
    web.state = WEB_LOADING; web.home = true; if (target.empty()) target = HOME;
    Handler* h = new Handler(H_ENV, onEnvironment); h->AddRef(); if (FAILED(create(nullptr, (dataDir() + L"\\web").c_str(), nullptr, h)) && web.state == WEB_LOADING) fail(); h->Release(); changed();
}
void webShow(const RECT& r, int radius) {
    bool moved = !EqualRect(&r, &area); area = r; start(); if (web.state != WEB_READY || !wnd) return;
    if (moved || !web.shown) { int w = r.right - r.left, h = r.bottom - r.top; SetWindowRgn(wnd, CreateRoundRectRgn(0, 0, w + 1, h + 1, 2 * radius, 2 * radius), TRUE); SetWindowPos(wnd, HWND_TOPMOST, r.left, r.top, w, h, SWP_NOACTIVATE | SWP_SHOWWINDOW); bounds(); }
    else SetWindowPos(wnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); // adaya tiklaninca arkada kalmasin
    if (!web.shown) { web.shown = true; call(ctl, CTL_VISIBLE, BOOL(TRUE)); }
}
void webMove(const RECT& r) { if (web.shown && !EqualRect(&r, &area)) { area = r; SetWindowPos(wnd, nullptr, r.left, r.top, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE); } }
void webHide() { if (web.shown) { web.shown = false; ShowWindow(wnd, SW_HIDE); if (ctl) call(ctl, CTL_VISIBLE, BOOL(FALSE)); } }
void webClose() {
    webHide(); if (ctl) call(ctl, CTL_CLOSE);
    for (IUnknown** p : { &view, &ctl, &env }) if (*p) { (*p)->Release(); *p = nullptr; }
    if (wnd) { DestroyWindow(wnd); wnd = nullptr; } web = WebState(); target.clear();
}
void webGo(const wstring& query) { target = query.empty() ? HOME : L"https://m.youtube.com/results?persist_app=1&app=m&search_query=" + urlEncode(query); web.home = query.empty(); if (view) call(view, WEB_GO, target.c_str()); }
bool webTyping() { return web.shown && web.login && GetForegroundWindow() == wnd; }
