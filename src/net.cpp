#include "app.h"
#include <winhttp.h>

Net::Net() {
    session = WinHttpOpen(L"Mozilla/5.0 (Windows NT 10.0; Win64; x64) DynamicIslandForWindows", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0);
    if (!session) return;
    WinHttpSetTimeouts(session, 8000, 8000, 10000, 15000);
    DWORD gz = 3; WinHttpSetOption(session, 118 /* WINHTTP_OPTION_DECOMPRESSION: gzip | deflate */, &gz, sizeof gz);
}
Net::~Net() { if (conn) WinHttpCloseHandle(conn); if (session) WinHttpCloseHandle(session); }

#ifdef ISLAND_TEST
#include <cstdio>
// Yalniz test derlemesi: yanitlar ag yerine bir klasorden okunur.
bool Net::get(const wstring& url, std::string& out, size_t, const wchar_t*) {
    code = 404;
    struct { const wchar_t* part; const char* file; } M[] = { { L"lrclib", "lyrics" }, { L"frankfurter", "rates" }, { L"api.github", "release" }, { L"releases/download", "update.bin" }, { L"/v1/search", "city" }, { L"/v1/forecast", "weather" }, { L"locationforecast", "met" }, { L"scoreboard", "board" }, { L"fixture=true", "fixture" }, { L"schedule", "past" }, { L"tur.1/standings", "table" }, { L"eng.1/standings", "table2" }, { L"champions/standings", "table" }, { L"statistics", "scorers" }, { L"teamlogo/8637", "gs.png" }, { L"teamlogo", "logo.png" }, { L"1rbu9pnu7", "tall.png" }, { L"hizliresim", "wide.png" } };
    for (auto& m : M) if (url.find(m.part) != wstring::npos) {
        FILE* f = fopen((std::string(getenv("ISLAND_MOCK")) + "/" + m.file).c_str(), "rb"); if (!f) return false;
        char b[4096]; size_t n; out.clear(); while ((n = fread(b, 1, sizeof b, f))) out.append(b, n);
        fclose(f); return true;
    }
    return false;
}
#else
// Yalniz https. Adresleri data.cpp kurar; logolar icin sunucu orada denetlenir.
bool Net::get(const wstring& url, std::string& out, size_t cap, const wchar_t* agent) {
    out.clear(); code = 0;
    if (!session || url.compare(0, 8, L"https://")) return false;
    size_t s = url.find(L'/', 8); if (s == wstring::npos) return false;
    wstring h = url.substr(8, s - 8);
    if (h != host || !conn) {
        if (conn) WinHttpCloseHandle(conn);
        conn = WinHttpConnect(session, h.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0); host = h;
        if (!conn) return false;
    }
    HINTERNET r = WinHttpOpenRequest(conn, L"GET", url.c_str() + s, nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
    if (!r) return false;
    if (agent) WinHttpAddRequestHeaders(r, (wstring(L"User-Agent: ") + agent).c_str(), DWORD(-1), WINHTTP_ADDREQ_FLAG_ADD | WINHTTP_ADDREQ_FLAG_REPLACE);
    bool ok = false; DWORD n = sizeof code;
    if (WinHttpSendRequest(r, WINHTTP_NO_ADDITIONAL_HEADERS, 0, nullptr, 0, 0, 0) && WinHttpReceiveResponse(r, nullptr)
        && WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &code, &n, nullptr) && code == 200) {
        char buf[16384];
        for (;;) {
            DWORD got = 0;
            if (!WinHttpReadData(r, buf, sizeof buf, &got)) { code = GetLastError(); break; }
            if (!got) { ok = true; break; }
            if (out.size() + got > cap) break;
            out.append(buf, got);
        }
    } else if (!code) code = GetLastError();
    WinHttpCloseHandle(r);
    return ok;
}
#endif
