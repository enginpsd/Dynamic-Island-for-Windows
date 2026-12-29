// Uygulamalar sayfasi: sabitlenenler ve en cok kullanilanlar.
// Kullanim sayisini Windows zaten tutar (UserAssist); yalniz okunur, bilgisayardan cikmaz. Liste ve simgeler ayri is parcaciginda hazirlanir.
#include "ui.h"
#include <shlobj.h>
#include <shobjidl.h>
#include <shellapi.h>
#include <shlwapi.h>

static const wchar_t FOLDER[] = L"shell:AppsFolder\\"; // Baslat menusundeki uygulamalar
static volatile LONG busy, again;

static wstring lower(wstring s) { if (!s.empty()) CharLowerW(&s[0]); return s; }
static bool has(const wstring& s, const wchar_t* k) { return s.find(k) != wstring::npos; }

// ---- uygulamalar.txt: "+hedef|ad" sabit, "-hedef|ad" listede gosterme ----
struct Pin { bool on; wstring target, name; };
static SRWLOCK lock = SRWLOCK_INIT; static std::vector<Pin> pins; static bool loaded;
static wstring file() { return dataDir() + L"\\uygulamalar.txt"; }
static void load() {
    if (loaded) return; loaded = true; std::string s; char b[4096]; DWORD n; HANDLE f = CreateFileW(file().c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr); if (f == INVALID_HANDLE_VALUE) return;
    while (s.size() < 65536 && ReadFile(f, b, sizeof b, &n, nullptr) && n) s.append(b, n); CloseHandle(f);
    int len = MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0); wstring w(len, 0); if (len) MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), &w[0], len);
    for (size_t a = 0; a < w.size();) { size_t e = w.find(L'\n', a); if (e == wstring::npos) e = w.size(); wstring l = w.substr(a, e - a); a = e + 1; while (!l.empty() && l.back() == L'\r') l.pop_back(); size_t c = l.find(L'|'); if (l.size() > 2 && (l[0] == L'+' || l[0] == L'-')) pins.push_back({ l[0] == L'+', l.substr(1, c == wstring::npos ? c : c - 1), c == wstring::npos ? L"" : l.substr(c + 1) }); }
}
static void save() {
    wstring w; for (auto& p : pins) w += (p.on ? L"+" : L"-") + p.target + L"|" + p.name + L"\r\n";
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), nullptr, 0, nullptr, nullptr); std::string s(n, 0); if (n) WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), &s[0], n, nullptr, nullptr);
    HANDLE f = CreateFileW(file().c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr); DWORD k; if (f != INVALID_HANDLE_VALUE) { WriteFile(f, s.data(), DWORD(s.size()), &k, nullptr); CloseHandle(f); }
}
void appMark(const wstring& target, const wstring& name, int how) { // 1 sabitle, 0 isareti kaldir, -1 gosterme
    AcquireSRWLockExclusive(&lock); load(); wstring t = lower(target); pins.erase(std::remove_if(pins.begin(), pins.end(), [&](const Pin& p) { return lower(p.target) == t; }), pins.end());
    if (how) pins.push_back({ how > 0, target, name }); save(); ReleaseSRWLockExclusive(&lock); appsLoad();
}

// ---- Windows'un kullanim kaydi ----
struct Used { wstring id; double score; };
static std::vector<Used> usage() {
    std::vector<Used> out; HKEY k; if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\UserAssist\\{CEBFF5CD-ACE2-4F4F-9178-9926F41749EA}\\Count", 0, KEY_READ, &k)) return out;
    FILETIME now; GetSystemTimeAsFileTime(&now); double today = (double(now.dwHighDateTime) * 4294967296.0 + now.dwLowDateTime) / 864e9;
    for (DWORD i = 0;; ++i) {
        wchar_t v[1024]; BYTE d[256]; DWORD vn = 1024, dn = sizeof d, type = 0; LONG r = RegEnumValueW(k, i, v, &vn, nullptr, &type, d, &dn); if (r == ERROR_MORE_DATA) continue; if (r) break;
        if (dn < 68) continue;
        for (wchar_t* c = v; *c; ++c) { if (*c >= L'a' && *c <= L'z') *c = wchar_t(L'a' + (*c - L'a' + 13) % 26); else if (*c >= L'A' && *c <= L'Z') *c = wchar_t(L'A' + (*c - L'A' + 13) % 26); } // kayit adlari ROT13
        DWORD runs, ms; FILETIME last; memcpy(&runs, d + 4, 4); memcpy(&ms, d + 12, 4); memcpy(&last, d + 60, 8); double age = today - (double(last.dwHighDateTime) * 4294967296.0 + last.dwLowDateTime) / 864e9;
        double s = (std::min<double>(runs, 500) * 4 + std::min(ms / 60000.0, 3000.0)) * (age < 14 ? 1 : age < 60 ? .3 : .04); if (s > 0 && wcsncmp(v, L"UEME_", 5)) out.push_back({ v, s });
    }
    RegCloseKey(k); std::sort(out.begin(), out.end(), [](const Used& a, const Used& b) { return a.score > b.score; }); return out;
}
static wstring realPath(const wstring& id) { // {klasor kimligi}\yol -> C:\...
    if (id.size() < 40 || id[0] != L'{') return id;
    GUID g; wchar_t* p = nullptr; wstring out; if (SUCCEEDED(CLSIDFromString(id.substr(0, 38).c_str(), &g)) && SUCCEEDED(SHGetKnownFolderPath(g, 0, nullptr, &p)) && p) out = p + id.substr(38); CoTaskMemFree(p); return out;
}
static bool skip(const wstring& l) { static const wchar_t* K[] = { L"dynamicisland", L"shellexperiencehost", L"startmenuexperience", L"lockapp", L"search_cw5n", L"searchhost", L"pickerhost", L"credentialui", L"unins", L"setup", L"install", L"update", L"rundll32", L"openwith", L"consent.exe", L"msiexec" }; for (auto k : K) if (has(l, k)) return true; return false; }

// ---- ad ve simge ----
static wstring nameOf(IShellItem* it) { wchar_t* p = nullptr; wstring s; if (SUCCEEDED(it->GetDisplayName(SIGDN_NORMALDISPLAY, &p)) && p) s = p; CoTaskMemFree(p); wstring l = lower(s); for (auto e : { L".exe", L".lnk", L".url" }) if (l.size() > 4 && l.compare(l.size() - 4, 4, e) == 0) { s.resize(s.size() - 4); break; } return s; }
static Bitmap* fromBitmap(HBITMAP h) {
    BITMAP b; if (!GetObjectW(h, sizeof b, &b) || b.bmWidth <= 0 || b.bmHeight <= 0 || b.bmWidth > 512 || b.bmHeight > 512) return nullptr;
    int w = b.bmWidth, n = b.bmHeight; std::vector<DWORD> px(size_t(w) * n); BITMAPINFO bi{}; bi.bmiHeader = { sizeof(BITMAPINFOHEADER), w, -n, 1, 32, BI_RGB, 0, 0, 0, 0, 0 };
    HDC dc = GetDC(nullptr); int ok = GetDIBits(dc, h, 0, n, px.data(), &bi, DIB_RGB_COLORS); ReleaseDC(nullptr, dc); if (!ok) return nullptr;
    bool alpha = false, any = false; for (DWORD c : px) { alpha |= (c >> 24) != 0; any |= c != 0; } if (!any) return nullptr; // bos resim
    Bitmap* out = new Bitmap(w, n, PixelFormat32bppPARGB); BitmapData d; Rect r(0, 0, w, n); if (out->LockBits(&r, ImageLockModeWrite, PixelFormat32bppPARGB, &d) != Ok) { delete out; return nullptr; }
    for (int y = 0; y < n; ++y) for (int x = 0; x < w; ++x) { DWORD c = px[size_t(y) * w + x]; ((DWORD*)((BYTE*)d.Scan0 + y * d.Stride))[x] = alpha ? c : c | 0xFF000000; }
    out->UnlockBits(&d); return out;
}
static Bitmap* iconOf(IShellItem* it, int px, bool thumb = false) { // thumb: resim ve videoda kucuk onizleme
    IShellItemImageFactory* f = nullptr; HBITMAP h = nullptr; Bitmap* out = nullptr;
    if (SUCCEEDED(it->QueryInterface(__uuidof(IShellItemImageFactory), (void**)&f)) && f) { SIZE s = { px, px }; if (SUCCEEDED(f->GetImage(s, thumb ? SIIGBF_RESIZETOFIT : SIIGBF_ICONONLY, &h)) && h) { out = fromBitmap(h); DeleteObject(h); } f->Release(); }
    wchar_t* p = nullptr; if (!out && SUCCEEDED(it->GetDisplayName(SIGDN_FILESYSPATH, &p)) && p) { // kabuk simge vermediyse dosyanin kendi simgesi
        HICON c = nullptr; UINT id; if (PrivateExtractIconsW(p, 0, px, px, &c, &id, 1, 0) == 1 && c) {
            BITMAPINFO bi{}; bi.bmiHeader = { sizeof(BITMAPINFOHEADER), px, -px, 1, 32, BI_RGB, 0, 0, 0, 0, 0 }; void* bits; HDC dc = CreateCompatibleDC(nullptr); if (HBITMAP b = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0)) { HGDIOBJ o = SelectObject(dc, b); DrawIconEx(dc, 0, 0, c, px, px, 0, nullptr, DI_NORMAL); GdiFlush(); SelectObject(dc, o); out = fromBitmap(b); DeleteObject(b); }
            DeleteDC(dc); DestroyIcon(c);
        }
    }
    CoTaskMemFree(p); return out;
}

Bitmap* fileIcon(const wstring& path, int px) { IShellItem* it = nullptr; Bitmap* b = nullptr; if (SUCCEEDED(SHCreateItemFromParsingName(path.c_str(), nullptr, __uuidof(IShellItem), (void**)&it)) && it) { b = iconOf(it, px, true); it->Release(); } return b; }
Bitmap* appIcon(const wstring& target, int px) { IShellItem* it = nullptr; Bitmap* b = nullptr; if (SUCCEEDED(SHCreateItemFromParsingName(target.c_str(), nullptr, __uuidof(IShellItem), (void**)&it)) && it) { b = iconOf(it, px); it->Release(); } return b; }
static DWORD WINAPI work(void* a) {
    int px = int(INT_PTR(a)); HRESULT co = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    do {
        InterlockedExchange(&again, 0); AcquireSRWLockExclusive(&lock); load(); auto mine = pins; ReleaseSRWLockExclusive(&lock);
        auto* list = new std::vector<AppItem>(); std::vector<wstring> seen; // ayni uygulama iki kez gelmesin
        auto add = [&](const wstring& target, const wstring& name, bool pinned) {
            IShellItem* it = nullptr; if (FAILED(SHCreateItemFromParsingName(target.c_str(), nullptr, __uuidof(IShellItem), (void**)&it)) || !it) return false;
            AppItem x; x.target = target; x.pinned = pinned; x.name = name.empty() ? nameOf(it) : name; wstring l = lower(x.name); bool ok = !l.empty() && std::find(seen.begin(), seen.end(), l) == seen.end();
            if (ok) { seen.push_back(l); x.icon = iconOf(it, px); list->push_back(x); } it->Release(); return !l.empty(); // bulundu; gizli ya da listede varsa yolundan bir daha denenmesin
        };
        for (auto& p : mine) if (!p.on) seen.push_back(lower(p.name)); 
        for (auto& p : mine) if (p.on && list->size() < 23) add(p.target, p.name, true);
        int tries = 0; for (auto& u : usage()) {
            if (list->size() >= 7 || ++tries > 60) break; // 7 uygulama ve ekleme dugmesi iki satiri doldurur
            wstring l = lower(u.id); if (skip(l)) continue; if (add(FOLDER + u.id, L"", false)) continue;
            wstring p = realPath(u.id), q = lower(p); if (p.size() > 7 && p[1] == L':' && !has(q, L"\\windows\\") && q.compare(q.size() - 4, 4, L".exe") == 0 && GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES) add(p, L"", false); // Baslat menusunde olmayan oyunlar
        }
        if (list->size() < 7) { // kullanim kaydi kapaliysa ya da yeniyse: gorev cubuguna sabitlenenler
            wchar_t* r = nullptr; if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_UserPinned, 0, nullptr, &r)) && r) { wstring dir = wstring(r) + L"\\TaskBar\\"; WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((dir + L"*.lnk").c_str(), &f); if (h != INVALID_HANDLE_VALUE) { do { if (list->size() >= 7) break; add(dir + f.cFileName, L"", false); } while (FindNextFileW(h, &f)); FindClose(h); } } CoTaskMemFree(r);
        }
        if (!PostMessageW(gWnd, WM_APPLIST, 0, LPARAM(list))) { for (auto& x : *list) delete x.icon; delete list; }
    } while (InterlockedCompareExchange(&again, 0, 1));
    if (SUCCEEDED(co)) CoUninitialize();
    InterlockedExchange(&busy, 0); return 0;
}
static int iconPx = 48;
void appsLoad(int px) { if (px) iconPx = px; InterlockedExchange(&again, 1); if (InterlockedCompareExchange(&busy, 1, 0)) return; HANDLE h = CreateThread(nullptr, 0, work, (void*)INT_PTR(iconPx), 0, nullptr); if (h) CloseHandle(h); else InterlockedExchange(&busy, 0); }

static DWORD WINAPI runThread(void* a) {
    wstring* t = (wstring*)a; HRESULT co = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); wstring dir; if (t->size() > 3 && (*t)[1] == L':') dir = t->substr(0, t->rfind(L'\\') + 1); // oyunlar dosyalarini kendi klasorunde arar
    ShellExecuteW(nullptr, nullptr, t->c_str(), nullptr, dir.empty() ? nullptr : dir.c_str(), SW_SHOWNORMAL); if (SUCCEEDED(co)) CoUninitialize(); delete t; return 0;
}
void appRun(const wstring& target) { AllowSetForegroundWindow(ASFW_ANY); wstring* t = new wstring(target); HANDLE h = CreateThread(nullptr, 0, runThread, t, 0, nullptr); if (h) CloseHandle(h); else delete t; }

// ---- ekleme: dosya secici ve surukle birak ----
static wstring targetOf(IShellItem* it) { wchar_t* p = nullptr; wstring s; if (FAILED(it->GetDisplayName(SIGDN_FILESYSPATH, &p)) || !p) it->GetDisplayName(SIGDN_DESKTOPABSOLUTEPARSING, &p); if (p) s = p; CoTaskMemFree(p); return s; }
static DWORD WINAPI pickThread(void*) {
    HRESULT co = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); IFileOpenDialog* d = nullptr;
    if (SUCCEEDED(CoCreateInstance(__uuidof(FileOpenDialog), nullptr, CLSCTX_ALL, __uuidof(IFileOpenDialog), (void**)&d))) {
        COMDLG_FILTERSPEC f[] = { { tr(L"Uygulamalar"), L"*.exe;*.lnk;*.url" }, { tr(L"Tüm dosyalar"), L"*.*" } }; d->SetFileTypes(2, f); d->SetTitle(tr(L"Dynamic Island'a eklenecek uygulama")); d->SetOkButtonLabel(tr(L"Ekle")); DWORD o = 0; d->GetOptions(&o); d->SetOptions(o | FOS_NODEREFERENCELINKS | FOS_DONTADDTORECENT);
        IShellItem* it = nullptr; if (SUCCEEDED(SHGetKnownFolderItem(FOLDERID_CommonPrograms, KF_FLAG_DEFAULT, nullptr, __uuidof(IShellItem), (void**)&it)) && it) { d->SetDefaultFolder(it); it->Release(); it = nullptr; }
        if (SUCCEEDED(d->Show(nullptr)) && SUCCEEDED(d->GetResult(&it)) && it) { wstring t = targetOf(it), n = nameOf(it); it->Release(); if (!t.empty()) appMark(t, n, 1); }
        d->Release();
    }
    if (SUCCEEDED(co)) CoUninitialize();
    return 0;
}
void appPick() { HANDLE h = CreateThread(nullptr, 0, pickThread, nullptr, 0, nullptr); if (h) CloseHandle(h); }

struct DropSink final : IDropTarget {
    bool good = false; int side = 0; // 0: raf (sol), 1: uygulamalara sabitle (sag)
    void aim(POINTL p) { RECT r; GetWindowRect(gWnd, &r); int s = float(p.x - r.left) > float(r.right - r.left) * (X0 + CW / 2) / OPEN_W; if (s != side) { side = s; PostMessageW(gWnd, WM_APPDRAG, WPARAM(3 + s), 0); } }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID r, void** o) override { if (r == __uuidof(IUnknown) || r == __uuidof(IDropTarget)) { *o = this; return S_OK; } *o = nullptr; return E_NOINTERFACE; }
    ULONG STDMETHODCALLTYPE AddRef() override { return 2; } ULONG STDMETHODCALLTYPE Release() override { return 1; }
    static IShellItemArray* items(IDataObject* d) { IShellItemArray* a = nullptr; return SUCCEEDED(SHCreateShellItemArrayFromDataObject(d, __uuidof(IShellItemArray), (void**)&a)) ? a : nullptr; }
    HRESULT STDMETHODCALLTYPE DragEnter(IDataObject* d, DWORD, POINTL, DWORD* e) override { side = 0; IShellItemArray* a = ownDrag ? nullptr : items(d); good = a; if (a) a->Release(); if (good) SendMessageW(gWnd, WM_APPDRAG, 1, 0); *e = good ? *e & DROPEFFECT_LINK ? DROPEFFECT_LINK : DROPEFFECT_COPY : DROPEFFECT_NONE; return S_OK; }
    HRESULT STDMETHODCALLTYPE DragOver(DWORD, POINTL p, DWORD* e) override { if (good) aim(p); *e = good ? *e & DROPEFFECT_LINK ? DROPEFFECT_LINK : DROPEFFECT_COPY : DROPEFFECT_NONE; return S_OK; }
    HRESULT STDMETHODCALLTYPE DragLeave() override { if (good) PostMessageW(gWnd, WM_APPDRAG, 0, 0); good = false; return S_OK; }
    HRESULT STDMETHODCALLTYPE Drop(IDataObject* d, DWORD, POINTL at, DWORD* e) override {
        aim(at);
        IShellItemArray* a = ownDrag ? nullptr : items(d); DWORD n = 0; if (a) { a->GetCount(&n); for (DWORD i = 0; i < n && i < 8; ++i) { IShellItem* it = nullptr; if (SUCCEEDED(a->GetItemAt(i, &it)) && it) { wstring t = targetOf(it); bool path = t.size() > 2 && (t[1] == L':' || t[0] == L'\\'); if (!side && path) shelfAdd(t); else if (!t.empty()) { appMark(t, nameOf(it), 1); side = 1; } it->Release(); } } a->Release(); }
        *e = n ? *e & DROPEFFECT_LINK ? DROPEFFECT_LINK : DROPEFFECT_COPY : DROPEFFECT_NONE; good = false; PostMessageW(gWnd, WM_APPDRAG, 2, side); return S_OK; // dosya yerinde kalir, yalniz kisayolu eklenir
    }
};
static DropSink drop_;
void appsDrop(bool on) { if (on) RegisterDragDrop(gWnd, &drop_); else RevokeDragDrop(gWnd); }
