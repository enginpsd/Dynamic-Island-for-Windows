// Kendini guncelleme: GitHub'daki son surume gunde bir bakilir. Dosya yalniz kullanici isteyince iner ve GitHub'in verdigi sha256 ozetiyle karsilastirilir.
// Depo adi derlerken verilir (-DISLAND_REPO=sahip/depo); GitHub Actions bunu kendisi yazar. Bos ise denetim kapalidir.
#include "ui.h"
#include "json.h"
#include <bcrypt.h>

#ifndef UPDATE_REPO
#define UPDATE_REPO L""
#endif
static volatile LONG busy; static wstring asset, digest;
bool updatesOn() { return *UPDATE_REPO != 0; }
const wchar_t* agent() { return *UPDATE_REPO ? L"DynamicIslandForWindows/" APP_VERSION L" (https://github.com/" UPDATE_REPO L")" : L"DynamicIslandForWindows/" APP_VERSION L" (Windows masaustu uygulamasi)"; } // hava ve soz kaynaklari istegi yapani tanimak ister
wstring updatePage() { return wstring(L"https://github.com/") + UPDATE_REPO + L"/releases/latest"; }
static bool newer(const wstring& v) { int a[3] = {}, b[3] = {}; if (swscanf(v.c_str(), L"%d.%d.%d", a, a + 1, a + 2) < 2) return false; swscanf(APP_VERSION, L"%d.%d.%d", b, b + 1, b + 2); for (int i = 0; i < 3; ++i) if (a[i] != b[i]) return a[i] > b[i]; return false; }
static std::string sha256(const std::string& s) {
    BCRYPT_ALG_HANDLE a = nullptr; BYTE h[32]; std::string o; if (BCryptOpenAlgorithmProvider(&a, BCRYPT_SHA256_ALGORITHM, nullptr, 0)) return o; BCRYPT_HASH_HANDLE k = nullptr;
    if (!BCryptCreateHash(a, &k, nullptr, 0, nullptr, 0, 0)) { if (!BCryptHashData(k, (PUCHAR)s.data(), ULONG(s.size()), 0) && !BCryptFinishHash(k, h, 32, 0)) for (BYTE x : h) { char c[3]; snprintf(c, 3, "%02x", x); o += c; } BCryptDestroyHash(k); } BCryptCloseAlgorithmProvider(a, 0); return o;
}
static void tell(int state, const wstring& v = L"") { auto* s = new wstring(v); if (!PostMessageW(gWnd, WM_UPDATE, WPARAM(state), LPARAM(s))) delete s; }
static DWORD WINAPI check(void*) {
    Net net; std::string b; int st = UPD_ERROR; wstring v;
    if (net.get(wstring(L"https://api.github.com/repos/") + UPDATE_REPO + L"/releases/latest", b)) {
        J j(b.c_str()); v = j["tag_name"].str(); if (!v.empty() && (v[0] == L'v' || v[0] == L'V')) v.erase(0, 1); st = UPD_NONE; asset.clear(); digest.clear();
        for (J a = j["assets"].first(); a; a = a.next()) if (a["name"].str() == APP L".exe") { asset = a["browser_download_url"].str(); digest = a["digest"].str(); }
        if (newer(v) && !asset.empty()) st = UPD_READY;
    } else if (net.code == 404) st = UPD_NONE;
    InterlockedExchange(&busy, 0); tell(st, v); return 0;
}
static DWORD WINAPI fetch(void*) {
    const wstring from = wstring(L"https://github.com/") + UPDATE_REPO + L"/releases/download/"; Net net; std::string b; bool ok = false; wstring dir = dataDir() + L"\\guncelleme", f = dir + L"\\" APP L".exe";
    if (asset.compare(0, from.size(), from) == 0 && digest.compare(0, 7, L"sha256:") == 0 && net.get(asset, b, 30u << 20) && b.size() > 100000 && b[0] == 'M' && b[1] == 'Z') {
        std::string h = sha256(b); if (h.size() == 64 && wstring(h.begin(), h.end()) == digest.substr(7)) { CreateDirectoryW(dir.c_str(), nullptr); HANDLE k = CreateFileW(f.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr); DWORD n = 0; if (k != INVALID_HANDLE_VALUE) { ok = WriteFile(k, b.data(), DWORD(b.size()), &n, nullptr) && n == b.size(); CloseHandle(k); } }
    }
    if (ok) { wstring c = L"\"" + f + L"\" --guncelle"; STARTUPINFOW si{}; si.cb = sizeof si; PROCESS_INFORMATION pi{}; ok = CreateProcessW(f.c_str(), &c[0], nullptr, nullptr, FALSE, 0, nullptr, dir.c_str(), &si, &pi); if (ok) { CloseHandle(pi.hThread); CloseHandle(pi.hProcess); } } // yeni surum eskisini kapatip yerine gecer
    InterlockedExchange(&busy, 0); if (!ok) tell(UPD_FAILED); return 0;
}
static bool go(LPTHREAD_START_ROUTINE f) { if (!updatesOn() || InterlockedCompareExchange(&busy, 1, 0)) return false; HANDLE h = CreateThread(nullptr, 512 << 10, f, nullptr, STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr); if (h) CloseHandle(h); else busy = 0; return h; }
bool updateCheck() { return go(check); }
bool updateInstall() { return go(fetch); }
void updateClean() { wstring d = dataDir() + L"\\guncelleme"; DeleteFileW((d + L"\\" APP L".exe").c_str()); RemoveDirectoryW(d.c_str()); }
