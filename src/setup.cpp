// Ayarlar ve kurulum. Yonetici izni gerekmez; Windows'un sistem dosyalarina dokunulmaz.
//   %LOCALAPPDATA%\Programs\DynamicIsland  program      %LOCALAPPDATA%\DynamicIsland  ayarlar ve logolar
#include "app.h"
#include <shlobj.h>
#include <shellapi.h>
#include <tlhelp32.h>
#include <algorithm>

static const wchar_t *RUN = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", *UNINST = L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\" APP;
static wstring local() { static wstring s; if (s.empty()) { PWSTR p = nullptr; if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &p))) s = p; CoTaskMemFree(p); } return s; }
wstring dataDir() { static wstring d; if (d.empty()) { d = local() + L"\\" APP; CreateDirectoryW(d.c_str(), nullptr); CreateDirectoryW((d + L"\\logo").c_str(), nullptr); CreateDirectoryW((d + L"\\turnuva").c_str(), nullptr); } return d; }
static wstring programDir() { return local() + L"\\Programs\\" APP; }
static wstring programExe() { return programDir() + L"\\" APP L".exe"; }
static wstring self() { wchar_t b[MAX_PATH * 4]; DWORD n = GetModuleFileNameW(nullptr, b, MAX_PATH * 4); return wstring(b, n); }
static wstring ini() { return dataDir() + L"\\ayar.ini"; }

static wstring get(const wchar_t* k, const wchar_t* d) { wchar_t b[128]; GetPrivateProfileStringW(APP, k, d, b, 128, ini().c_str()); return b; }
static void put(const wchar_t* k, const wstring& v) { WritePrivateProfileStringW(APP, k, v.c_str(), ini().c_str()); }
void saveTeam() { put(L"takim", std::to_wstring(cfg.team)); put(L"takim_adi", cfg.teamName); put(L"lig", cfg.league); put(L"lig_adi", cfg.leagueName); }
bool loadConfig() {
    bool first = false;
    if (GetFileAttributesW(ini().c_str()) == INVALID_FILE_ATTRIBUTES) { // UTF-16 imzasi: Turkce harfler bozulmasin
        HANDLE f = CreateFileW(ini().c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, 0, nullptr);
        if (f != INVALID_HANDLE_VALUE) { DWORD n; const wchar_t b[] = L"\xFEFF[" APP L"]\r\n"; WriteFile(f, b, sizeof b - 2, &n, nullptr); CloseHandle(f); first = true; saveConfig(); }
    }
    cfg.team = std::max(0, _wtoi(get(L"takim", L"0").c_str())); cfg.teamName = get(L"takim_adi", cfg.team == 432 ? L"Galatasaray" : L""); { wstring t = get(L"tema", L""); int old = _wtoi(get(L"renk", L"0").c_str()); cfg.theme = t.empty() ? old == 4 ? 3 : old > 0 ? 2 : 0 : std::clamp(_wtoi(t.c_str()), 0, 3); } /* 0.14 ve oncesi: renk; bordo, kirmizi ve lacivert artik takim rengi */ cfg.offset = _wtoi(get(L"kayma", L"0").c_str()); cfg.zoom = std::clamp(_wtoi(get(L"boyut", L"125").c_str()), 100, 200);
    wstring l = get(L"lig", L"tur.1"); if (!l.empty() && l.find_first_not_of(L"abcdefghijklmnopqrstuvwxyz0123456789._-") == wstring::npos) cfg.league = l; cfg.leagueName = get(L"lig_adi", L"Süper Lig");
    cfg.livePill = get(L"canli_skor", L"0") == L"1"; cfg.plainQr = get(L"klasik_qr", L"0") == L"1"; cfg.react = get(L"tepkiler", L"1") == L"1"; cfg.wave = get(L"ses_dalgasi", L"1") == L"1"; cfg.cover = get(L"kapak_rengi", L"1") == L"1"; cfg.shots = get(L"ekran_goruntusu", L"1") == L"1"; cfg.notes = get(L"bildirimler", L"1") == L"1"; cfg.downloads = get(L"indirmeler", L"1") == L"1"; cfg.updates = get(L"guncelleme", L"1") == L"1"; cfg.hide = _wtoi(get(L"gizli", L"0").c_str()) & 0x1E; cfg.key = std::clamp(_wtoi(get(L"kisayol", L"1").c_str()), 0, 3); cfg.lang = std::clamp(_wtoi(get(L"dil", L"0").c_str()), 0, LNG_COUNT - 1); cfg.city = get(L"sehir", L""); cfg.lat = wcstod(get(L"enlem", L"0").c_str(), nullptr); cfg.lon = wcstod(get(L"boylam", L"0").c_str(), nullptr);
    return first;
}
void saveConfig() { put(L"tema", std::to_wstring(cfg.theme)); put(L"kayma", std::to_wstring(cfg.offset)); put(L"boyut", std::to_wstring(cfg.zoom)); put(L"canli_skor", cfg.livePill ? L"1" : L"0"); put(L"klasik_qr", cfg.plainQr ? L"1" : L"0"); put(L"tepkiler", cfg.react ? L"1" : L"0"); put(L"ses_dalgasi", cfg.wave ? L"1" : L"0"); put(L"kapak_rengi", cfg.cover ? L"1" : L"0"); put(L"ekran_goruntusu", cfg.shots ? L"1" : L"0"); put(L"bildirimler", cfg.notes ? L"1" : L"0"); put(L"indirmeler", cfg.downloads ? L"1" : L"0"); put(L"guncelleme", cfg.updates ? L"1" : L"0"); put(L"gizli", std::to_wstring(cfg.hide)); put(L"kisayol", std::to_wstring(cfg.key)); put(L"dil", std::to_wstring(cfg.lang));
    if (!cfg.city.empty()) { put(L"sehir", cfg.city); put(L"enlem", std::to_wstring(cfg.lat)); put(L"boylam", std::to_wstring(cfg.lon)); } }

static void setReg(const wchar_t* key, const wchar_t* name, const wstring& v) { RegSetKeyValueW(HKEY_CURRENT_USER, key, name, REG_SZ, v.c_str(), DWORD((v.size() + 1) * 2)); }
bool autoStart() { return RegGetValueW(HKEY_CURRENT_USER, RUN, APP, RRF_RT_REG_SZ, nullptr, nullptr, nullptr) == ERROR_SUCCESS; }
void setAutoStart(bool on) { if (on) setReg(RUN, APP, L"\"" + self() + L"\""); else RegDeleteKeyValueW(HKEY_CURRENT_USER, RUN, APP); }
// Kurulu kopyayi kapatir. Takilip kapanmadiysa yalniz kendi exe yolumuzdaki surec sonlandirilir.
static void closeRunning(const wchar_t* cls, const wchar_t* name, const wstring& path) {
    if (HWND w = FindWindowW(cls, cls)) { DWORD pid = 0; GetWindowThreadProcessId(w, &pid); HANDLE p = OpenProcess(SYNCHRONIZE, FALSE, pid); PostMessageW(w, WM_CLOSE, 0, 0); if (p) { WaitForSingleObject(p, 5000); CloseHandle(p); } }
    HANDLE t = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0); if (t == INVALID_HANDLE_VALUE) return;
    PROCESSENTRY32W e; e.dwSize = sizeof e; for (BOOL ok = Process32FirstW(t, &e); ok; ok = Process32NextW(t, &e)) {
        if (e.th32ProcessID == GetCurrentProcessId() || lstrcmpiW(e.szExeFile, name)) continue;
        HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_TERMINATE | SYNCHRONIZE, FALSE, e.th32ProcessID); if (!p) continue;
        wchar_t b[1024]; DWORD n = 1024; if (QueryFullProcessImageNameW(p, 0, b, &n) && !lstrcmpiW(b, path.c_str())) { TerminateProcess(p, 0); WaitForSingleObject(p, 3000); }
        CloseHandle(p);
    }
    CloseHandle(t);
}

// 0.17 ve oncesi "SkorAda" adiyla kuruluyordu: o kopya kapatilir, ayarlari yeni klasore tasinir, kayitlari silinir.
static void adoptOld() {
    const wstring exe = local() + L"\\Programs\\SkorAda\\SkorAda.exe", from = local() + L"\\SkorAda", to = local() + L"\\" APP;
    if (GetFileAttributesW(exe.c_str()) == INVALID_FILE_ATTRIBUTES) return;
    closeRunning(L"SkorAda", L"SkorAda.exe", exe);
    if (GetFileAttributesW((to + L"\\ayar.ini").c_str()) == INVALID_FILE_ATTRIBUTES) {
        RemoveDirectoryW((to + L"\\logo").c_str()); RemoveDirectoryW((to + L"\\turnuva").c_str()); RemoveDirectoryW(to.c_str()); // yalniz bossa silinir
        bool moved = false; for (int i = 0; i < 10 && !(moved = MoveFileExW(from.c_str(), to.c_str(), 0)); ++i) Sleep(300);
        HANDLE f = moved ? CreateFileW((to + L"\\ayar.ini").c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr) : INVALID_HANDLE_VALUE;
        if (f != INVALID_HANDLE_VALUE) {
            wstring s(GetFileSize(f, nullptr) / 2, 0); DWORD n = 0; ReadFile(f, &s[0], DWORD(s.size() * 2), &n, nullptr); size_t p = s.find(L"[SkorAda]");
            if (p != wstring::npos) { s.replace(p, 9, L"[" APP L"]"); SetFilePointer(f, 0, nullptr, FILE_BEGIN); WriteFile(f, s.data(), DWORD(s.size() * 2), &n, nullptr); SetEndOfFile(f); }
            CloseHandle(f);
        }
    }
    RegDeleteKeyValueW(HKEY_CURRENT_USER, RUN, L"SkorAda"); RegDeleteKeyW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\SkorAda");
    if (DeleteFileW(exe.c_str())) RemoveDirectoryW((local() + L"\\Programs\\SkorAda").c_str());
}

bool offerInstall() {
    wstring me = self(), exe = programExe(); if (!lstrcmpiW(me.c_str(), exe.c_str())) return false;
    bool have = GetFileAttributesW(exe.c_str()) != INVALID_FILE_ATTRIBUTES;
    wchar_t ask[300]; swprintf(ask, 300, tr(L"Dynamic Island for Windows %ls sürümüne güncellensin mi?\n\nAyarların kalır."), APP_VERSION);
    int a = have ? MessageBoxW(nullptr, ask, TITLE, MB_YESNOCANCEL | MB_ICONQUESTION | MB_SETFOREGROUND) : MessageBoxW(nullptr, tr(L"Dynamic Island for Windows bu bilgisayara kurulsun mu?\n\nEvet: kurulur ve Windows ile birlikte başlar.\nHayır: kurulmadan yalnızca bu sefer çalışır."), TITLE, MB_YESNOCANCEL | MB_ICONQUESTION | MB_SETFOREGROUND);
    if (a == IDCANCEL) return true;
    if (a != IDYES) return false;
    return silentInstall();
}
// quiet: winget gibi araclar icin; hic pencere acmaz, sonucu cikis koduyla bildirir
bool silentInstall(bool quiet) {
    wstring me = self(), exe = programExe(); if (!lstrcmpiW(me.c_str(), exe.c_str())) return true;
    closeRunning(APP, APP L".exe", programExe()); adoptOld(); const bool boot = GetFileAttributesW(exe.c_str()) == INVALID_FILE_ATTRIBUTES || autoStart(); SHCreateDirectoryExW(nullptr, programDir().c_str(), nullptr);
    bool copied = false; DWORD err = 0; for (int i = 0; i < 10 && !(copied = CopyFileW(me.c_str(), exe.c_str(), FALSE)); ++i) { err = GetLastError(); Sleep(400); } // antiviris dosyayi kisa sure tutabilir
    if (!copied && quiet) return false; if (!copied) { MessageBoxW(nullptr, (tr(L"Yeni sürüm kopyalanamadı (hata ") + std::to_wstring(err) + tr(L").\n\nBilgisayarı yeniden başlatıp tekrar dene.")).c_str(), TITLE, MB_ICONWARNING | MB_SETFOREGROUND); return true; }
    if (boot) setReg(RUN, APP, L"\"" + exe + L"\""); // guncellemede kullanicinin secimi korunur
    setReg(UNINST, L"DisplayName", TITLE); setReg(UNINST, L"DisplayVersion", APP_VERSION); setReg(UNINST, L"DisplayIcon", exe); setReg(UNINST, L"InstallLocation", programDir()); setReg(UNINST, L"Publisher", L"enginpsd"); setReg(UNINST, L"UninstallString", L"\"" + exe + L"\" --kaldir"); setReg(UNINST, L"QuietUninstallString", L"\"" + exe + L"\" --kaldir --silent");
    DWORD one = 1; RegSetKeyValueW(HKEY_CURRENT_USER, UNINST, L"NoModify", REG_DWORD, &one, 4); RegSetKeyValueW(HKEY_CURRENT_USER, UNINST, L"NoRepair", REG_DWORD, &one, 4);
    if (IsUserAnAdmin()) ShellExecuteW(nullptr, L"open", L"explorer.exe", (L"\"" + exe + L"\"").c_str(), nullptr, SW_SHOWNORMAL); // yonetici olarak calisan ada dosya suruklemeyi alamaz, Explorer normal yetkiyle acar
    else ShellExecuteW(nullptr, L"open", exe.c_str(), nullptr, programDir().c_str(), SW_SHOWNORMAL);
    return true;
}
// Yalniz kendi klasorumuz icin: baglantilari izlemeden icindekilerle siler.
static void removeTree(const wstring& d) {
    DWORD a = GetFileAttributesW(d.c_str()); if (a == INVALID_FILE_ATTRIBUTES || (a & FILE_ATTRIBUTE_REPARSE_POINT)) return;
    WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((d + L"\\*").c_str(), &f); if (h == INVALID_HANDLE_VALUE) return;
    do { if (!wcscmp(f.cFileName, L".") || !wcscmp(f.cFileName, L"..")) continue; wstring p = d + L"\\" + f.cFileName; if ((f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !(f.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) removeTree(p); else DeleteFileW(p.c_str()); } while (FindNextFileW(h, &f));
    FindClose(h); RemoveDirectoryW(d.c_str());
}
static void wipe(const wstring& dir, const wchar_t* pattern) { WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((dir + L"\\" + pattern).c_str(), &f); if (h == INVALID_HANDLE_VALUE) return; do if (!(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) DeleteFileW((dir + L"\\" + f.cFileName).c_str()); while (FindNextFileW(h, &f)); FindClose(h); }
void uninstall(bool quiet) {
    if (!quiet && MessageBoxW(nullptr, tr(L"Dynamic Island for Windows, ayarları ve indirdiği logolarla birlikte kaldırılsın mı?"), TITLE, MB_YESNO | MB_ICONQUESTION | MB_SETFOREGROUND) != IDYES) return;
    closeRunning(APP, APP L".exe", programExe()); wstring d = dataDir(); DeleteFileW((d + L"\\uygulamalar.txt").c_str()); wipe(d, L"ek-maclar-*.txt"); DeleteFileW((d + L"\\raf.txt").c_str()); removeTree(d + L"\\web"); DeleteFileW((d + L"\\WebView2Loader.dll").c_str()); wipe(d + L"\\logo", L"*.p*"); RemoveDirectoryW((d + L"\\logo").c_str()); wipe(d + L"\\ekran", L"*.png"); RemoveDirectoryW((d + L"\\ekran").c_str()); wipe(d + L"\\turnuva", L"*.png"); RemoveDirectoryW((d + L"\\turnuva").c_str()); DeleteFileW(ini().c_str()); DeleteFileW((d + L"\\ek-maclar.txt").c_str()); RemoveDirectoryW(d.c_str());
    RegDeleteKeyValueW(HKEY_CURRENT_USER, RUN, APP); RegDeleteKeyW(HKEY_CURRENT_USER, UNINST);
    if (lstrcmpiW(self().c_str(), programExe().c_str())) { DeleteFileW(programExe().c_str()); RemoveDirectoryW(programDir().c_str()); return; }
    // Calisan exe kendini silemez: kapandiktan sonra cmd siler.
    wstring c = L"cmd.exe /d /c ping -n 3 127.0.0.1 >nul & del /q \"" + programExe() + L"\" & rmdir \"" + programDir() + L"\""; STARTUPINFOW si{}; si.cb = sizeof si; PROCESS_INFORMATION pi{};
    if (CreateProcessW(nullptr, &c[0], nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, local().c_str(), &si, &pi)) { CloseHandle(pi.hThread); CloseHandle(pi.hProcess); }
}
