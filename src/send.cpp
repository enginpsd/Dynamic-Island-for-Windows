// Telefona gonder: secilen tek dosyayi yerel agdaki telefona verir. Bulut ve hesap yok.
// Sunucu yalniz QR ekrandayken calisir, yalniz yerel ag adresini dinler ve yalniz rastgele anahtari bilen adrese yanit verir.
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include "ui.h"
#include <bcrypt.h>
#include <atomic>

struct Job { SOCKET door = INVALID_SOCKET; wstring path, name; std::string key; int64_t size = 0; UINT id = 0; SRWLOCK lock = SRWLOCK_INIT; std::vector<SOCKET> open; std::atomic<bool> over{ false }; std::atomic<int> refs{ 1 }; };
static Job* job; static UINT serial;
static void release(Job* j) { if (!--j->refs) delete j; }
static void tell(Job* j, int what, int v = 0) { if (!j->over) PostMessageW(gWnd, WM_SEND, WPARAM(j->id << 8 | UINT(what)), v); }
static std::string utf8(const wstring& w) { int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), nullptr, 0, nullptr, nullptr); std::string s(size_t(n), 0); if (n) WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), &s[0], n, nullptr, nullptr); return s; }
static std::string html(const wstring& w) { std::string o; for (char c : utf8(w)) if (c == '&') o += "&amp;"; else if (c == '<') o += "&lt;"; else if (c == '>') o += "&gt;"; else if (c == '"') o += "&quot;"; else o += c; return o; }
wstring sizeText(int64_t n) { const wchar_t* U[] = { L" B", L" KB", L" MB", L" GB", L" TB" }; double d = double(n); int u = 0; while (d >= 1000 && u < 4) { d /= 1024; ++u; } wchar_t b[32]; swprintf(b, 32, u && d < 100 ? L"%.1f" : L"%.0f", d); for (wchar_t* c = b; *c; ++c) if (*c == L'.') *c = decimal(); return wstring(b) + U[u]; }
// Telefonda dogrudan gosterilebilen turler. Gerisi yalniz indirilir.
static const char* viewType(const wstring& name) { size_t d = name.rfind(L'.'); wstring e = d == wstring::npos ? L"" : name.substr(d + 1); if (!e.empty()) CharLowerW(&e[0]); static const struct { const wchar_t* e; const char* t; } K[] = { { L"jpg", "image/jpeg" }, { L"jpeg", "image/jpeg" }, { L"png", "image/png" }, { L"gif", "image/gif" }, { L"webp", "image/webp" }, { L"heic", "image/heic" }, { L"mp4", "video/mp4" }, { L"m4v", "video/mp4" }, { L"mov", "video/quicktime" }, { L"webm", "video/webm" } }; for (auto& k : K) if (e == k.e) return k.t; return nullptr; }

// Agin yerel adresi: ag gecidi olan, calisan kablolu ya da kablosuz bagdastirici. VPN ve sanal kartlar elenir.
static bool lanAddress(IN_ADDR& out) {
    ULONG n = 32768; std::vector<BYTE> b; ULONG r; do { b.resize(n); r = GetAdaptersAddresses(AF_INET, GAA_FLAG_INCLUDE_GATEWAYS | GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER, nullptr, (IP_ADAPTER_ADDRESSES*)b.data(), &n); } while (r == ERROR_BUFFER_OVERFLOW && n < (1u << 20)); if (r) return false;
    ULONG best = ULONG_MAX; for (auto* a = (IP_ADAPTER_ADDRESSES*)b.data(); a; a = a->Next) {
        if (a->OperStatus != IfOperStatusUp || (a->IfType != IF_TYPE_ETHERNET_CSMACD && a->IfType != IF_TYPE_IEEE80211) || !a->FirstGatewayAddress) continue;
        for (auto* u = a->FirstUnicastAddress; u; u = u->Next) { IN_ADDR ip = ((sockaddr_in*)u->Address.lpSockaddr)->sin_addr; ULONG h = ntohl(ip.s_addr); if (h >> 24 == 127 || h >> 16 == 0xA9FE || a->Ipv4Metric >= best) continue; best = a->Ipv4Metric; out = ip; }
    }
    return best != ULONG_MAX;
}
static bool put(SOCKET s, const char* p, size_t n) { while (n) { int k = send(s, p, int(std::min<size_t>(n, 1 << 20)), 0); if (k <= 0) return false; p += k; n -= size_t(k); } return true; }
static bool put(SOCKET s, const std::string& t) { return put(s, t.data(), t.size()); }
static const char* const COMMON = "Connection: close\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\nReferrer-Policy: no-referrer\r\n";

static std::string pageFor(Job* j) {
    const char* t = viewType(j->name); std::string view, k = "/" + j->key;
    if (t) view = *t == 'i' ? "<img src=\"" + k + "/v\" alt=\"\"><p>" + html(tr(L"Fotoğraflara kaydetmek için resme basılı tut")) + "</p>" : "<video src=\"" + k + "/v\" controls playsinline preload=\"metadata\"></video>";
    char lc[24] = {}; WideCharToMultiByte(CP_UTF8, 0, langCode(), -1, lc, 23, nullptr, nullptr);
    return std::string("<!doctype html><html lang=\"") + lc + "\"><meta charset=\"utf-8\"><meta name=\"viewport\" content=\"width=device-width,initial-scale=1\"><title>" + html(j->name) + "</title><style>*{box-sizing:border-box}body{margin:0;min-height:100vh;display:flex;flex-direction:column;align-items:center;justify-content:center;gap:14px;padding:24px;background:#000;color:#fff;font:16px/1.4 system-ui,sans-serif;text-align:center}"
        "h1{font-size:20px;margin:0;overflow-wrap:anywhere}p{margin:0;color:#a5a5ab;font-size:14px;max-width:34ch}a{display:block;width:100%;max-width:340px;padding:16px;border-radius:28px;background:#fff;color:#000;font-weight:600;font-size:18px;text-decoration:none}a:active{opacity:.7}img,video{max-width:100%;max-height:56vh;border-radius:20px}</style>" + view +
        "<h1>" + html(j->name) + "</h1><p>" + html(sizeText(j->size)) + "</p><a href=\"" + k + "/f\" download>" + html(tr(L"İndir")) + "</a><p>" + html(tr(L"Dosya doğrudan bilgisayarından gelir, bitene kadar bu sayfayı kapatma")) + "</p></html>";
}
static std::string lower(std::string s) { for (char& c : s) if (c >= 'A' && c <= 'Z') c = char(c + 32); return s; }
static std::string header(const std::string& req, const char* name) { std::string l = lower(req), k = std::string("\r\n") + name + ":"; size_t p = l.find(k); if (p == std::string::npos) return ""; p += k.size(); size_t e = l.find("\r\n", p); while (p < e && l[p] == ' ') ++p; return l.substr(p, e - p); }
static bool number(const std::string& s, int64_t& v) { if (s.empty() || s.size() > 18) return false; v = 0; for (char c : s) { if (c < '0' || c > '9') return false; v = v * 10 + (c - '0'); } return true; }

static void sendFile(Job* j, SOCKET s, const std::string& req, bool head, bool view) {
    HANDLE f = CreateFileW(j->path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr); LARGE_INTEGER z{};
    if (f == INVALID_HANDLE_VALUE || !GetFileSizeEx(f, &z)) { if (f != INVALID_HANDLE_VALUE) CloseHandle(f); put(s, std::string("HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\n") + COMMON + "\r\n"); tell(j, SEND_GONE); return; }
    int64_t size = z.QuadPart, a = 0, b = size - 1; bool part = false, bad = false; std::string r = header(req, "range"); // tek aralik: yarida kalan indirme ve iPhone'un video oynatmasi bunu ister
    if (r.compare(0, 6, "bytes=") == 0 && r.find(',') == std::string::npos) { size_t d = r.find('-', 6); if (d != std::string::npos) { std::string x = r.substr(6, d - 6), y = r.substr(d + 1); int64_t u = 0, v = 0; if (x.empty()) { if (number(y, v)) { part = true; bad = !v || !size; a = std::max<int64_t>(0, size - v); } } else if (number(x, u) && (y.empty() || number(y, v))) { part = true; a = u; if (!y.empty()) b = std::min(b, v); bad = a >= size || a > b; } } }
    if (bad) { put(s, "HTTP/1.1 416 Range Not Satisfiable\r\nContent-Range: bytes */" + std::to_string(size) + "\r\nContent-Length: 0\r\n" + COMMON + "\r\n"); CloseHandle(f); return; }
    std::string h = part ? "HTTP/1.1 206 Partial Content\r\nContent-Range: bytes " + std::to_string(a) + "-" + std::to_string(b) + "/" + std::to_string(size) + "\r\n" : "HTTP/1.1 200 OK\r\n"; const char* t = view ? viewType(j->name) : nullptr;
    h += std::string("Content-Type: ") + (t ? t : "application/octet-stream") + "\r\nAccept-Ranges: bytes\r\nContent-Length: " + std::to_string(b - a + 1) + "\r\n" + COMMON;
    if (!view) { std::string n, plain; for (char c : utf8(j->name)) { BYTE u = BYTE(c); if ((u >= '0' && u <= '9') || (u >= 'A' && u <= 'Z') || (u >= 'a' && u <= 'z') || u == '.' || u == '-' || u == '_') { n += c; plain += c; } else { char e[4]; snprintf(e, 4, "%%%02X", u); n += e; if (u < 0x80) plain += '_'; } } h += "Content-Disposition: attachment; filename=\"" + plain + "\"; filename*=UTF-8''" + n + "\r\n"; }
    bool ok = put(s, h + "\r\n"); if (!head && ok) {
        LARGE_INTEGER p; p.QuadPart = a; SetFilePointerEx(f, p, nullptr, FILE_BEGIN); std::vector<char> buf(256 << 10); int64_t left = b - a + 1; int last = -1; ULONGLONG awake = 0;
        while (ok && left > 0 && !j->over) { DWORD n = 0; if (!ReadFile(f, buf.data(), DWORD(std::min<int64_t>(left, int64_t(buf.size()))), &n, nullptr) || !n) { ok = false; break; } ok = put(s, buf.data(), n); left -= n; if (GetTickCount64() - awake > 20000) { awake = GetTickCount64(); SetThreadExecutionState(ES_SYSTEM_REQUIRED); } /* gonderirken bilgisayar uyumasin */ int pct = int((b + 1 - left) * 100 / std::max<int64_t>(1, size)); if (ok && !view && pct != last) tell(j, SEND_MOVE, last = pct); }
        if (ok && !left) { shutdown(s, SD_SEND); char c[512]; int k; while ((k = recv(s, c, sizeof c, 0)) > 0) {} ok = k == 0; } // karsi taraf kapatinca dosya gercekten varmistir
        if (!view) { if (ok && b == size - 1) tell(j, SEND_DONE); else if (!ok) tell(j, SEND_CUT); }
    }
    CloseHandle(f);
}
struct Caller { Job* j; SOCKET s; };
static DWORD WINAPI serve(void* p) {
    Caller c = *(Caller*)p; delete (Caller*)p; Job* j = c.j; SOCKET s = c.s; DWORD wait = 30000; setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (char*)&wait, sizeof wait); wait = 120000; setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, (char*)&wait, sizeof wait);
    std::string q; char b[2048]; while (q.size() < 16384 && q.find("\r\n\r\n") == std::string::npos) { int n = recv(s, b, sizeof b, 0); if (n <= 0) break; q.append(b, size_t(n)); }
    if (q.find("\r\n\r\n") != std::string::npos) {
        size_t x = q.find(' '), y = x == std::string::npos ? x : q.find(' ', x + 1); std::string how = q.substr(0, x), path = y == std::string::npos ? "" : q.substr(x + 1, y - x - 1), k = "/" + j->key; bool head = how == "HEAD";
        if (how != "GET" && !head) put(s, std::string("HTTP/1.1 405 Method Not Allowed\r\nAllow: GET, HEAD\r\nContent-Length: 0\r\n") + COMMON + "\r\n");
        else if (path == k) { std::string t = pageFor(j); if (put(s, "HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=utf-8\r\nContent-Security-Policy: default-src 'none'; img-src 'self'; media-src 'self'; style-src 'unsafe-inline'\r\nContent-Length: " + std::to_string(t.size()) + "\r\n" + COMMON + "\r\n" + (head ? "" : t)) && !head) tell(j, SEND_SEEN); }
        else if (path == k + "/f") sendFile(j, s, q, head, false); else if (path == k + "/v" && viewType(j->name)) sendFile(j, s, q, head, true);
        else put(s, std::string("HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\n") + COMMON + "\r\n");
    }
    AcquireSRWLockExclusive(&j->lock); j->open.erase(std::remove(j->open.begin(), j->open.end(), s), j->open.end()); closesocket(s); ReleaseSRWLockExclusive(&j->lock); release(j); return 0;
}
static DWORD WINAPI listenLoop(void* p) {
    Job* j = (Job*)p; for (;;) {
        SOCKET s = accept(j->door, nullptr, nullptr); if (j->over) { if (s != INVALID_SOCKET) closesocket(s); break; } if (s == INVALID_SOCKET) { Sleep(50); continue; }
        AcquireSRWLockExclusive(&j->lock); bool room = !j->over && j->open.size() < 12; if (room) j->open.push_back(s); ReleaseSRWLockExclusive(&j->lock); if (!room) { closesocket(s); continue; }
        ++j->refs; HANDLE h = CreateThread(nullptr, 256 << 10, serve, new Caller{ j, s }, STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr); if (h) CloseHandle(h); else { AcquireSRWLockExclusive(&j->lock); j->open.pop_back(); closesocket(s); ReleaseSRWLockExclusive(&j->lock); release(j); }
    }
    release(j); return 0;
}
void sendStop() {
    if (Job* j = job) { job = nullptr; AcquireSRWLockExclusive(&j->lock); j->over = true; for (SOCKET s : j->open) shutdown(s, SD_BOTH); ReleaseSRWLockExclusive(&j->lock); closesocket(j->door); release(j); }
    ui.send.on = false; // icerik kalir: sayfa kapanirken bos gorunmesin
}
bool sendBusy() { if (!job) return false; AcquireSRWLockShared(&job->lock); bool b = !job->open.empty(); ReleaseSRWLockShared(&job->lock); return b; }
bool sendMine(WPARAM w) { return job && job->id == UINT(w) >> 8; }
void sendStart(const wstring& path) {
    static bool up = [] { WSADATA d; return WSAStartup(MAKEWORD(2, 2), &d) == 0; }(); sendStop(); ui.send = Sending(); Sending& o = ui.send; o.on = true; o.since = GetTickCount64(); o.name = path.substr(path.find_last_of(L"\\/") + 1);
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr); LARGE_INTEGER z{}; bool ok = f != INVALID_HANDLE_VALUE && GetFileSizeEx(f, &z); if (f != INVALID_HANDLE_VALUE) CloseHandle(f); if (!ok) { o.state = SEND_GONE; return; } o.size = z.QuadPart;
    sockaddr_in a{}; a.sin_family = AF_INET; if (!up || !lanAddress(a.sin_addr)) { o.state = SEND_NONET; return; }
    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP); BOOL own = TRUE; if (s != INVALID_SOCKET) setsockopt(s, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (char*)&own, sizeof own); int n = sizeof a; BYTE r[12];
    if (s == INVALID_SOCKET || bind(s, (sockaddr*)&a, sizeof a) || listen(s, 8) || getsockname(s, (sockaddr*)&a, &n) || BCryptGenRandom(nullptr, r, sizeof r, BCRYPT_USE_SYSTEM_PREFERRED_RNG)) { if (s != INVALID_SOCKET) closesocket(s); o.state = SEND_NONET; return; }
    Job* j = new Job; j->door = s; j->path = path; j->name = o.name; j->size = o.size; j->id = ++serial & 0xFFFF; for (BYTE b : r) j->key += "abcdefghijkmnpqrstuvwxyz23456789"[b & 31]; ULONG ip = ntohl(a.sin_addr.s_addr); char url[80]; snprintf(url, sizeof url, "http://%lu.%lu.%lu.%lu:%u/%s", ip >> 24, ip >> 16 & 255, ip >> 8 & 255, ip & 255, unsigned(ntohs(a.sin_port)), j->key.c_str());
#ifdef ISLAND_TEST
    if (FILE* t = fopen("Z:\\home\\claude\\mock\\adres", "w")) { fputs(url, t); fclose(t); }
#endif
    o.side = qrMake(url, o.code); job = j; ++j->refs; HANDLE h = CreateThread(nullptr, 128 << 10, listenLoop, j, STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr); if (h) CloseHandle(h); else { release(j); sendStop(); ui.send.on = true; ui.send.state = SEND_NONET; return; } o.state = SEND_WAIT;
}
