// Sag tik menusu: adayla ayni renk, yazi ve kose. Windows'un beyaz menusu yerine kendi katmanli penceremizde cizilir.
// popupMenu secilen maddenin numarasini dondurur, vazgecilirse 0. Alt menuler ayni pencerede acilir.
#include "ui.h"
#include <windowsx.h>

struct Pane { const std::vector<MenuItem>* items; wstring title; RECT at; std::vector<BYTE> ground; };
static HWND wnd; static std::vector<Pane> panes; static size_t cur; static int hot, result; static bool done; static float S; static int fade; static HDC dc; static HBITMAP bmp; static HGDIOBJ old; static BYTE* bits; static int bw, bh;

static void canvas(int w, int h) {
    if (bmp && w == bw && h == bh) return; if (bmp) { SelectObject(dc, old); DeleteObject(bmp); }
    BITMAPINFO bi{}; bi.bmiHeader = { sizeof(BITMAPINFOHEADER), w, -h, 1, 32, BI_RGB, 0, 0, 0, 0, 0 }; bmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, (void**)&bits, nullptr, 0); old = SelectObject(dc, bmp); bw = w; bh = h;
}
static void show(bool redraw = true) {
    Pane& p = panes[cur]; int w = p.at.right - p.at.left, h = p.at.bottom - p.at.top; canvas(w, h); if (!bmp) return;
    if (redraw) { if (!p.ground.empty()) memcpy(bits, p.ground.data(), p.ground.size()); else { float c[3]; for (int i = 0; i < 3; ++i) c[i] = palette().pale() ? ui.tint[i] * .985f : ui.tint[i] + (255 - ui.tint[i]) * .075f; islandGround(bits, w, h, w * 4, c, MENU_R * S, S); } /* adanin ustunde secilsin diye bir ton acik */ drawMenu(bits, w, h, S, *p.items, p.title, hot); GdiFlush(); }
    POINT to = { p.at.left, p.at.top }, from = { 0, 0 }; SIZE sz = { w, h }; BLENDFUNCTION bf = { AC_SRC_OVER, 0, BYTE(fade), AC_SRC_ALPHA }; HDC s = GetDC(nullptr); UpdateLayeredWindow(wnd, s, &to, &sz, dc, &from, 0, &bf, ULW_ALPHA); ReleaseDC(nullptr, s);
}
static void finish(int id) { result = id; done = true; }
static int under() { POINT p; GetCursorPos(&p); const Pane& k = panes[cur]; return PtInRect(&k.at, p) ? menuHit(*k.items, k.title, float(p.x - k.at.left) / S, float(p.y - k.at.top) / S) : -1; }
static void open(size_t i) { cur = i; hot = under(); show(); }
static void choose(int i) { // baslik satiri 0 numara, maddeler ondan sonra
    Pane& p = panes[cur]; int head = p.title.empty() ? 0 : 1; if (i < 0) return; if (head && i == 0) { open(0); return; }
    const MenuItem& m = (*p.items)[size_t(i - head)]; if (m.line) return; if (m.sub.empty()) { finish(m.id); return; }
    for (size_t k = 1; k < panes.size(); ++k) if (panes[k].items == &m.sub) { open(k); return; }
}
static void move(int d) { const Pane& p = panes[cur]; int n = int(p.items->size()) + (p.title.empty() ? 0 : 1), head = p.title.empty() ? 0 : 1; for (int i = 0; i < n; ++i) { hot = hot < 0 ? (d > 0 ? 0 : n - 1) : (hot + d + n) % n; if (hot < head || !(*p.items)[size_t(hot - head)].line) break; } show(); }
static LRESULT CALLBACK proc(HWND h, UINT msg, WPARAM w, LPARAM l) {
    switch (msg) {
    case WM_MOUSEMOVE: { TRACKMOUSEEVENT t = { sizeof t, TME_LEAVE, h, 0 }; TrackMouseEvent(&t); int k = under(); if (k != hot) { hot = k; show(); } return 0; }
    case WM_MOUSELEAVE: if (hot >= 0 && under() < 0) { hot = -1; show(); } return 0;
    case WM_LBUTTONUP: case WM_RBUTTONUP: choose(under()); return 0;
    case WM_KEYDOWN: if (w == VK_ESCAPE) { if (cur) open(0); else finish(0); } else if (w == VK_DOWN) move(1); else if (w == VK_UP) move(-1); else if (w == VK_LEFT) { if (cur) open(0); } else if (w == VK_RETURN || w == VK_SPACE || w == VK_RIGHT) { bool leaf = hot >= 0 && !(cur && hot == 0) && (*panes[cur].items)[size_t(hot - (cur ? 1 : 0))].sub.empty(); if (w != VK_RIGHT || !leaf) choose(hot); } return 0;
    case WM_ACTIVATE: if (LOWORD(w) == WA_INACTIVE && !done) finish(0); return 0;
    case WM_TIMER:
        if (w == 1) { fade = std::min(255, fade + 60); if (fade == 255) KillTimer(h, 1); show(false); }
        else if ((GetAsyncKeyState(VK_LBUTTON) | GetAsyncKeyState(VK_RBUTTON)) & 0x8001) { POINT p; GetCursorPos(&p); if (!PtInRect(&panes[cur].at, p) && WindowFromPoint(p) != gWnd) finish(0); } // odak alinamadiysa disari tiklama boyle yakalanir
        return 0;
    case WM_MOUSEACTIVATE: return MA_ACTIVATE;
    case WM_SETCURSOR: SetCursor(LoadCursorW(nullptr, IDC_ARROW)); return TRUE;
    case WM_CLOSE: finish(0); return 0;
    case WM_DESTROY: wnd = nullptr; done = true; return 0;
    }
    return DefWindowProcW(h, msg, w, l);
}
// Yalniz menu acikken: disariya basilinca menu kapanir, tiklama yerine ulasir.
static LRESULT CALLBACK outside(int code, WPARAM w, LPARAM l) {
    if (code == HC_ACTION && wnd && (w == WM_LBUTTONDOWN || w == WM_RBUTTONDOWN || w == WM_MBUTTONDOWN)) { POINT p = ((MSLLHOOKSTRUCT*)l)->pt; HWND h = WindowFromPoint(p); if (!PtInRect(&panes[cur].at, p) && h != gWnd) PostMessageW(wnd, WM_CLOSE, 0, 0); }
    return CallNextHookEx(nullptr, code, w, l);
}
int popupMenu(const std::vector<MenuItem>& items, float scale) {
    if (wnd) return 0;
    static bool reg = false; if (!reg) { reg = true; WNDCLASSW c{}; c.lpfnWndProc = proc; c.hInstance = GetModuleHandleW(nullptr); c.lpszClassName = APP L"Menu"; RegisterClassW(&c); }
    POINT p; GetCursorPos(&p); MONITORINFO mi{ sizeof mi, {}, {}, 0 }; GetMonitorInfoW(MonitorFromPoint(p, MONITOR_DEFAULTTONEAREST), &mi); const RECT& a = mi.rcWork;
    panes.clear(); panes.push_back({ &items, L"", {}, {} }); for (auto& m : items) if (!m.sub.empty()) panes.push_back({ &m.sub, m.text, {}, {} });
    S = scale; for (auto& k : panes) { SizeF z = menuSize(*k.items, k.title); S = std::min(S, float(a.bottom - a.top - 16) / z.Height); } // kucuk ekranda sigacak kadar kuculur
    int top = 0; for (auto& k : panes) { SizeF z = menuSize(*k.items, k.title); int w = int(std::ceil(z.Width * S)), h = int(std::ceil(z.Height * S)), x = std::clamp(int(p.x) + 2, int(a.left) + 8, std::max(int(a.left) + 8, int(a.right) - w - 8)), y = &k == &panes[0] ? int(p.y) + 2 : top; y = std::clamp(y, int(a.top) + 8, std::max(int(a.top) + 8, int(a.bottom) - h - 8)); if (&k == &panes[0]) top = y; k.at = { x, y, x + w, y + h };
        if (cfg.theme == THEME_GLASS) { k.ground.resize(size_t(w) * h * 4); glassDraw(k.ground.data(), w, h, w * 4, k.at, nullptr, MENU_R * S, S); } } // cam zemin, menu gorunmeden once alinir
    HWND before = GetForegroundWindow(); wnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW, APP L"Menu", L"", WS_POPUP, 0, 0, 1, 1, gWnd, nullptr, GetModuleHandleW(nullptr), nullptr); if (!wnd) { panes.clear(); return 0; }
    dc = CreateCompatibleDC(nullptr); cur = 0; hot = -1; result = 0; done = false; fade = 60; show(); ShowWindow(wnd, SW_SHOW); SetForegroundWindow(wnd); SetFocus(wnd); SetTimer(wnd, 1, 15, nullptr); GetAsyncKeyState(VK_LBUTTON); GetAsyncKeyState(VK_RBUTTON); SetTimer(wnd, 2, 50, nullptr); HHOOK hook = SetWindowsHookExW(WH_MOUSE_LL, outside, GetModuleHandleW(nullptr), 0);
    MSG m; while (!done) {
        BOOL r = GetMessageW(&m, nullptr, 0, 0); if (r <= 0) { if (!r) PostQuitMessage(int(m.wParam)); break; }
        if (m.hwnd == gWnd && (m.message == WM_LBUTTONDOWN || m.message == WM_RBUTTONDOWN || m.message == WM_MBUTTONDOWN)) { finish(0); break; } // adaya tiklamak yalniz menuyu kapatir
        if (m.hwnd == gWnd && m.message == WM_MOUSEWHEEL) continue;
        TranslateMessage(&m); DispatchMessageW(&m);
    }
    if (hook) UnhookWindowsHookEx(hook);
    if (wnd) { bool front = GetForegroundWindow() == wnd; done = true; DestroyWindow(wnd); if (front && before && before != gWnd && IsWindow(before)) SetForegroundWindow(before); }
    if (bmp) { SelectObject(dc, old); DeleteObject(bmp); bmp = nullptr; } DeleteDC(dc); dc = nullptr; panes.clear(); return result;
}
