// Windows bildirimleri (UserNotificationListener). Paketlenmemis programlara "yeni bildirim" olayi verilmez, bu yuzden liste kisa araliklarla sorulur.
// Bildirimin yazisi yalniz ekranda gosterilir: diske yazilmaz, bir yere gonderilmez.
#include "winrt.h"
#include <set>

enum { LIS_ASK = 6, LIS_STATUS, LIS_ALL = 10, UN_NOTE = 6, UN_APP, UN_ID, NOTE_VISUAL = 8, VIS_BINDINGS = 8, VIS_BINDING, BIND_TEXTS = 11, TEXT_TEXT = 6, APP_AUMID = 7, APP_DISPLAY, DISP_NAME = 6 };
static const GUID IID_ListenerStatics = { 0xff6123cf, 0x4386, 0x4aa3, { 0xb7, 0x3d, 0xb8, 0x04, 0xe5, 0xb6, 0x3b, 0x23 } };
static HANDLE stop_; static SRWLOCK lock = SRWLOCK_INIT; static wstring info = tr(L"kapalı"); static int iconPx = 50;
static void say(const wstring& s) { AcquireSRWLockExclusive(&lock); info = s; ReleaseSRWLockExclusive(&lock); }
wstring noteInfo() { AcquireSRWLockShared(&lock); wstring s = info; ReleaseSRWLockShared(&lock); return s; }

static Note* read(const Ref& n) {
    Ref app = get(n, UN_APP), vis = get(get(n, UN_NOTE), NOTE_VISUAL), bind; HSTRING g = nullptr; WindowsCreateString(L"ToastGeneric", 12, &g); if (vis && FAILED(call(vis.p, VIS_BINDING, g, &bind.p))) bind.p = nullptr; WindowsDeleteString(g);
    if (!bind) { Ref all = get(vis, VIS_BINDINGS); if (all && FAILED(call(all.p, VEC_AT, UINT32(0), &bind.p))) bind.p = nullptr; }
    Ref texts = get(bind, BIND_TEXTS); UINT32 c = 0; if (texts) call(texts.p, VEC_SIZE, &c); wstring id = getStr(app, APP_AUMID), name = getStr(get(app, APP_DISPLAY), DISP_NAME); Note x;
    for (UINT32 i = 0; i < c && i < 4; ++i) { Ref t; if (FAILED(call(texts.p, VEC_AT, i, &t.p)) || !t) continue; wstring s = getStr(t, TEXT_TEXT); for (auto& k : s) if (k == L'\n' || k == L'\r') k = L' '; if (s.empty()) continue; if (x.title.empty()) x.title = s; else x.body += (x.body.empty() ? L"" : L" ") + s; }
    if (x.title.empty()) return nullptr;
    wstring l = id; if (!l.empty()) CharLowerW(&l[0]); if ((cfg.react && l.find(L"spotify") != wstring::npos) || (cfg.shots && (l.find(L"screensketch") != wstring::npos || l.find(L"snippingtool") != wstring::npos))) return nullptr; // bunlari ada zaten kendi gosteriyor
    if (x.body.empty()) { x.body = x.title; x.title = name.empty() ? tr(L"Bildirim") : name; } if (!id.empty()) { x.target = L"shell:AppsFolder\\" + id; x.icon = roundIcon(appIcon(x.target, iconPx * 2), iconPx); }
    return new Note(x);
}
static DWORD WINAPI run(void* a) {
    HANDLE stop = (HANDLE)a; HRESULT ro = RoInitialize(RO_INIT_SINGLETHREADED);
    auto rest = [&](DWORD ms) { ULONGLONG end = GetTickCount64() + ms; for (;;) { ULONGLONG n = GetTickCount64(); DWORD left = n >= end ? 0 : DWORD(end - n), r = MsgWaitForMultipleObjects(1, &stop, FALSE, left, QS_ALLINPUT); if (r == WAIT_OBJECT_0) return true; if (r != WAIT_OBJECT_0 + 1) return false; MSG m; while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m); } }; // true: kapan
    {
        static const wchar_t CLS[] = L"Windows.UI.Notifications.Management.UserNotificationListener"; HSTRING name = nullptr; WindowsCreateString(CLS, UINT32(wcslen(CLS)), &name); Ref st, lis; HRESULT hr = RoGetActivationFactory(name, IID_ListenerStatics, (void**)&st.p); if (FAILED(hr)) st.p = nullptr; WindowsDeleteString(name);
        lis = get(st, 6); if (!lis) say(tr(L"açılamadı, kod ") + hex(hr)); std::set<UINT32> seen; bool first = true, quit = !lis; int fails = 0; long shown = 0; if (lis) finish(get(lis, LIS_ASK)); // izin sorusu
        while (!quit) {
            int ok = 0; HRESULT sh = call(lis.p, LIS_STATUS, &ok); if (FAILED(sh) || ok == 2) { say(FAILED(sh) ? tr(L"izin okunamadı, kod ") + hex(sh) : wstring(tr(L"izin yok (Ayarlar > Gizlilik > Bildirimler)"))); quit = rest(30000); first = true; continue; }
            Ref op, all; HRESULT oh = call(lis.p, LIS_ALL, 1, &op.p); if (FAILED(oh)) op.p = nullptr; all = await(op);
            if (!all) { say(tr(L"liste alınamadı, kod ") + hex(oh) + tr(L", izin ") + std::to_wstring(ok)); quit = rest(++fails < 5 ? 3000 : 60000); continue; }
            fails = 0; UINT32 n = 0; call(all.p, VEC_SIZE, &n); std::set<UINT32> now;
            for (UINT32 i = 0; i < n && i < 200; ++i) { Ref x; UINT32 id = 0; if (FAILED(call(all.p, VEC_AT, i, &x.p)) || !x || FAILED(call(x.p, UN_ID, &id))) continue; now.insert(id); if (first || seen.count(id)) continue; if (Note* k = read(x)) { ++shown; if (!PostMessageW(gWnd, WM_NOTE, 0, LPARAM(k))) { delete k->icon; delete k; } } }
            seen.swap(now); first = false; say(tr(L"çalışıyor, ") + std::to_wstring(n) + tr(L" bildirim, ") + std::to_wstring(shown) + tr(L" gösterildi"));
            LASTINPUTINFO in = { sizeof in, 0 }; GetLastInputInfo(&in); quit = rest(GetTickCount() - in.dwTime > 120000 ? 10000 : 2000); // basinda kimse yokken seyrek
        }
    }
    if (SUCCEEDED(ro)) RoUninitialize();
    CloseHandle(stop); return 0;
}
void notesWatch(bool on, int px) {
    iconPx = px; if (on == (stop_ != nullptr)) return;
    if (!on) { SetEvent(stop_); stop_ = nullptr; say(tr(L"kapalı")); return; } // olayi is parcacigi kapatir
    say(tr(L"başlıyor")); stop_ = CreateEventW(nullptr, TRUE, FALSE, nullptr); HANDLE h = CreateThread(nullptr, 1 << 20, run, stop_, STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr); if (h) CloseHandle(h); else { CloseHandle(stop_); stop_ = nullptr; }
}
