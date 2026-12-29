// Sarki sozleri: LRCLIB (ucretsiz, anahtar istemez). Yalniz sozler ekrandayken ve sarki basina bir kez istek atilir; diske yazilmaz.
#include "ui.h"
#include "json.h"
#include <cwctype>

static wstring lower(wstring s) { if (!s.empty()) CharLowerW(&s[0]); return s; }
static wstring trim(wstring s) { while (!s.empty() && iswspace(s.back())) s.pop_back(); size_t i = 0; while (i < s.size() && iswspace(s[i])) ++i; return s.substr(i); }
// "(Official Video)", "[Lyrics]", "- Remastered 2011" gibi ekleri atar
static wstring clean(wstring s) {
    static const wchar_t* K[] = { L"official", L"video", L"audio", L"lyric", L"klip", L"clip", L"remaster", L"visualizer", L"4k", L" hd", L"feat", L"ft.", L"söz", L"version", L"mix" };
    for (size_t a = 0; (a = s.find_first_of(L"([", a)) != wstring::npos;) { size_t b = s.find_first_of(L")]", a); if (b == wstring::npos) break; wstring in = lower(L" " + s.substr(a + 1, b - a - 1)); bool cut = false; for (auto k : K) cut |= in.find(k) != wstring::npos; if (cut) s.erase(a, b - a + 1); else a = b; }
    size_t d = s.find(L" - "); if (d != wstring::npos) { wstring t = lower(s.substr(d)); for (auto k : { L"remaster", L"version", L"edit", L"live", L"mono", L"stereo" }) if (t.find(k) != wstring::npos) { s.erase(d); break; } }
    return trim(s);
}
static void parse(const wstring& s, Lyrics& l) { // [dk:sn.xx] soz
    for (size_t a = 0; a < s.size();) {
        size_t e = s.find(L'\n', a); if (e == wstring::npos) e = s.size(); wstring r = s.substr(a, e - a); a = e + 1; std::vector<int> at;
        while (r.size() > 5 && r[0] == L'[' && iswdigit(r[1])) { size_t q = r.find(L']'); if (q == wstring::npos) break; int m = _wtoi(r.c_str() + 1); size_t c = r.find(L':'); if (c > q) break; at.push_back(int((m * 60 + wcstod(r.c_str() + c + 1, nullptr)) * 1000)); r.erase(0, q + 1); }
        r = trim(r); if (l.synced) for (int t : at) l.lines.push_back({ t, r }); else l.lines.push_back({ 0, r }); if (l.lines.size() > 600) break;
    }
    if (l.synced) std::stable_sort(l.lines.begin(), l.lines.end(), [](const LyricLine& x, const LyricLine& y) { return x.ms < y.ms; });
}
struct Ask { wstring key, title, artist; int secs; };
static bool pick(Net& net, const wstring& url, int secs, Lyrics& l, bool& reached) {
    std::string b; if (!net.get(url, b, 4u << 20, agent())) { reached |= net.code == 404; return false; }
    reached = true; J best; double top = -1; bool quiet = false;
    for (J e = J(b.c_str()).first(); e; e = e.next()) {
        double gap = secs > 0 ? std::fabs(e["duration"].num() - secs) : 3; bool sync = bool(e["syncedLyrics"]) && e["syncedLyrics"].str().size() > 20, plain = bool(e["plainLyrics"]); if (gap > 20) continue; // baska bir kayit
        if (!sync && !plain) { quiet = true; continue; } double s = (sync ? 10 : 0) + 8 - std::min(gap, 8.0); if (s > top) { top = s; best = e; }
    }
    if (!best) { if (quiet) l.state = LYR_QUIET; return quiet; }
    wstring t = best["syncedLyrics"] ? best["syncedLyrics"].str() : L""; l.synced = t.size() > 20; if (!l.synced) t = best["plainLyrics"].str(); parse(t, l); l.state = l.lines.empty() ? LYR_NONE : LYR_OK; return !l.lines.empty();
}
static DWORD WINAPI run(void* a) {
    Ask* q = (Ask*)a; auto* l = new Lyrics; l->key = q->key; bool reached = false;
    { Net net; const wstring base = L"https://lrclib.net/api/search?"; if (!pick(net, base + L"track_name=" + urlEncode(q->title) + L"&artist_name=" + urlEncode(q->artist), q->secs, *l, reached) && reached) pick(net, base + L"q=" + urlEncode(q->title + L" " + q->artist), q->secs, *l, reached); }
    if (l->state == LYR_WAIT) l->state = reached ? LYR_NONE : LYR_ERROR;
    delete q; if (!PostMessageW(gWnd, WM_LYRICS, 0, LPARAM(l))) delete l;
    return 0;
}
wstring lyricsKey(const Media& m) { return m.ok ? m.title + L"\n" + m.artist : wstring(); }
void lyricsLoad(const Media& m) {
    Ask* q = new Ask{ lyricsKey(m), m.title, m.artist, int(m.end / 10000000) }; size_t d = q->title.find(L" - "); // tarayicida "Sanatci - Sarki"
    if (!m.spotify && d != wstring::npos) { q->artist = q->title.substr(0, d); q->title = q->title.substr(d + 3); }
    size_t c = q->artist.find(L", "); if (c != wstring::npos) q->artist.erase(c); q->title = clean(q->title); q->artist = clean(q->artist);
    HANDLE h = CreateThread(nullptr, 512 << 10, run, q, STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr); if (h) CloseHandle(h); else delete q;
}
int lyricAt(const Lyrics& l, int64_t pos) { int ms = int(pos / 10000) + 150, i = int(std::upper_bound(l.lines.begin(), l.lines.end(), ms, [](int v, const LyricLine& x) { return v < x.ms; }) - l.lines.begin()); return i - 1; }
