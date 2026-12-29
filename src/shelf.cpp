// Dosya rafi ve indirmeler. Raf yalniz dosyalarin yolunu tutar: dosyalar yerinde kalir, suruklenince kopyalari verilir.
#include "ui.h"
#include <shlobj.h>
#include <shellapi.h>

static SRWLOCK lock = SRWLOCK_INIT; static std::vector<wstring> kept, downs; static bool loaded; static volatile LONG busy, again; static int px_ = 50;
static wstring file() { return dataDir() + L"\\raf.txt"; }
static bool there(const wstring& p) { return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; }
static void drop(std::vector<wstring>& v, const wstring& p) { v.erase(std::remove_if(v.begin(), v.end(), [&](const wstring& x) { return !lstrcmpiW(x.c_str(), p.c_str()); }), v.end()); }
static void load() { if (loaded) return; loaded = true; std::string s; char b[4096]; DWORD n; HANDLE f = CreateFileW(file().c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr); if (f == INVALID_HANDLE_VALUE) return; while (s.size() < 65536 && ReadFile(f, b, sizeof b, &n, nullptr) && n) s.append(b, n); CloseHandle(f);
    int k = MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0); wstring w(size_t(k), 0); if (k) MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), &w[0], k); for (size_t a = 0; a < w.size();) { size_t e = w.find(L'\n', a); if (e == wstring::npos) e = w.size(); wstring l = w.substr(a, e - a); a = e + 1; while (!l.empty() && l.back() == L'\r') l.pop_back(); if (l.size() > 3) kept.push_back(l); } }
static void save() { wstring w; for (auto& p : kept) w += p + L"\r\n"; int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), nullptr, 0, nullptr, nullptr); std::string s(size_t(n), 0); if (n) WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), &s[0], n, nullptr, nullptr); DWORD k; HANDLE f = CreateFileW(file().c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr); if (f != INVALID_HANDLE_VALUE) { WriteFile(f, s.data(), DWORD(s.size()), &k, nullptr); CloseHandle(f); } }
static wstring leaf(const wstring& p) { return p.substr(p.find_last_of(L"\\/") + 1); }

static DWORD WINAPI work(void*) {
    HRESULT co = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    do {
        InterlockedExchange(&again, 0); AcquireSRWLockExclusive(&lock); load(); size_t was = kept.size(); for (auto* v : { &kept, &downs }) v->erase(std::remove_if(v->begin(), v->end(), [](const wstring& p) { return p[0] != L'\\' && !there(p); }), v->end()); if (kept.size() != was) save(); auto a = kept, b = downs; ReleaseSRWLockExclusive(&lock); // silinmis dosyalar raftan duser
        auto* out = new std::vector<ShelfItem>; for (auto& p : a) out->push_back({ p, leaf(p), fileIcon(p, px_), false }); for (auto& p : b) out->push_back({ p, leaf(p), fileIcon(p, px_), true });
        if (!PostMessageW(gWnd, WM_SHELF, 0, LPARAM(out))) { for (auto& x : *out) delete x.icon; delete out; }
    } while (InterlockedCompareExchange(&again, 0, 1));
    if (SUCCEEDED(co)) CoUninitialize();
    InterlockedExchange(&busy, 0); return 0;
}
void shelfLoad(int px) { if (px) px_ = px; InterlockedExchange(&again, 1); if (InterlockedCompareExchange(&busy, 1, 0)) return; HANDLE h = CreateThread(nullptr, 0, work, nullptr, 0, nullptr); if (h) CloseHandle(h); else InterlockedExchange(&busy, 0); }
void shelfAdd(const wstring& p) { AcquireSRWLockExclusive(&lock); load(); drop(kept, p); drop(downs, p); kept.insert(kept.begin(), p); if (kept.size() > 40) kept.resize(40); save(); ReleaseSRWLockExclusive(&lock); shelfLoad(); }
void shelfDrop(const wstring& p) { AcquireSRWLockExclusive(&lock); load(); if (p.empty()) { kept.clear(); downs.clear(); } else { drop(kept, p); drop(downs, p); } save(); ReleaseSRWLockExclusive(&lock); shelfLoad(); }
bool runnable(const wstring& p) { size_t d = p.rfind(L'.'); wstring e = d == wstring::npos ? L"" : p.substr(d); if (!e.empty()) CharLowerW(&e[0]); for (auto k : { L".exe", L".msi", L".bat", L".cmd", L".com", L".scr", L".ps1", L".vbs", L".js", L".jar", L".reg", L".lnk", L".hta", L".msix", L".appx" }) if (e == k) return true; return false; }
void fileReveal(const wstring& p) { ShellExecuteW(nullptr, L"open", L"explorer.exe", (L"/select,\"" + p + L"\"").c_str(), nullptr, SW_SHOWNORMAL); }

// ---- indirmeler: klasor degisince Windows haber verir, arada is parcacigi uyur ----
static HANDLE stop_;
static bool partial(const wstring& n) { size_t d = n.rfind(L'.'); wstring e = d == wstring::npos ? L"" : n.substr(d); if (!e.empty()) CharLowerW(&e[0]); for (auto k : { L".crdownload", L".part", L".partial", L".opdownload", L".download", L".tmp" }) if (e == k) return true; return false; }
static DWORD WINAPI watch(void* a) {
    HANDLE stop = (HANDLE)a; wchar_t* f = nullptr; wstring dir; if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Downloads, 0, nullptr, &f)) && f) dir = f; CoTaskMemFree(f); HRESULT co = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    HANDLE d = dir.empty() ? INVALID_HANDLE_VALUE : CreateFileW(dir.c_str(), FILE_LIST_DIRECTORY, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OVERLAPPED, nullptr);
    if (d != INVALID_HANDLE_VALUE) {
        std::vector<DWORD> buf(4096); OVERLAPPED o{}; o.hEvent = CreateEventW(nullptr, FALSE, FALSE, nullptr); HANDLE w[] = { stop, o.hEvent }; bool temp = false;
        while (ReadDirectoryChangesW(d, buf.data(), DWORD(buf.size() * 4), FALSE, FILE_NOTIFY_CHANGE_FILE_NAME, nullptr, &o, nullptr)) {
            DWORD r = WaitForMultipleObjects(2, w, FALSE, INFINITE), n = 0; if (r != WAIT_OBJECT_0 + 1) { CancelIo(d); GetOverlappedResult(d, &o, &n, TRUE); break; } if (!GetOverlappedResult(d, &o, &n, FALSE) || !n) continue;
            for (BYTE* p = (BYTE*)buf.data();;) { auto* i = (FILE_NOTIFY_INFORMATION*)p; wstring name(i->FileName, i->FileNameLength / 2); if (i->Action == FILE_ACTION_RENAMED_OLD_NAME) temp = partial(name); // tarayicilar inen dosyayi gecici addan asil adina cevirir
                else if (i->Action == FILE_ACTION_RENAMED_NEW_NAME) { if (temp && !partial(name)) { wstring full = dir + L"\\" + name; Sleep(150); if (there(full)) { AcquireSRWLockExclusive(&lock); drop(downs, full); downs.insert(downs.begin(), full); if (downs.size() > 6) downs.resize(6); ReleaseSRWLockExclusive(&lock); auto* x = new ShelfItem{ full, name, fileIcon(full, px_), true }; if (!PostMessageW(gWnd, WM_SHELF, 1, LPARAM(x))) { delete x->icon; delete x; } } } temp = false; }
                if (!i->NextEntryOffset) break; p += i->NextEntryOffset; }
        }
        CloseHandle(o.hEvent); CloseHandle(d);
    }
    if (SUCCEEDED(co)) CoUninitialize();
    CloseHandle(stop); return 0;
}
void downloadsWatch(bool on, int px) {
    px_ = px; if (on == (stop_ != nullptr)) return; if (!on) { SetEvent(stop_); stop_ = nullptr; return; }
    stop_ = CreateEventW(nullptr, TRUE, FALSE, nullptr); HANDLE h = CreateThread(nullptr, 512 << 10, watch, stop_, STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr); if (h) CloseHandle(h); else { CloseHandle(stop_); stop_ = nullptr; }
}
