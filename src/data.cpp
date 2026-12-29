#include "app.h"
#include "json.h"
#include <algorithm>
#include <cwchar>
#include <memory>
#include <set>

bool working = false;

// ---- zaman ----
int64_t nowSec() { FILETIME f; GetSystemTimeAsFileTime(&f); return int64_t(((uint64_t(f.dwHighDateTime) << 32 | f.dwLowDateTime) - 116444736000000000ull) / 10000000); }
static int64_t civil(int y, int m, int d) { y -= m <= 2; int64_t era = (y >= 0 ? y : y - 399) / 400; unsigned yoe = unsigned(y - era * 400), doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1, doe = yoe * 365 + yoe / 4 - yoe / 100 + doy; return era * 146097 + int64_t(doe) - 719468; }
SYSTEMTIME localTime(int64_t t) {
    uint64_t v = uint64_t(t) * 10000000 + 116444736000000000ull; FILETIME f = { DWORD(v), DWORD(v >> 32) }; SYSTEMTIME u{}, l{};
    FileTimeToSystemTime(&f, &u); SystemTimeToTzSpecificLocalTime(nullptr, &u, &l); return l;
}
int dayDiff(int64_t t) { SYSTEMTIME a = localTime(t), b = localTime(nowSec()); return int(civil(a.wYear, a.wMonth, a.wDay) - civil(b.wYear, b.wMonth, b.wDay)); }
static int64_t parseIso(const wstring& s) { int y, mo, d, h = 0, mi = 0; return swscanf(s.c_str(), L"%d-%d-%dT%d:%d", &y, &mo, &d, &h, &mi) >= 3 ? civil(y, mo, d) * 86400 + h * 3600 + mi * 60 : 0; }
int phaseOf(const Match& m) {
    if (m.state == 1) return 1;
    if (m.state == 2) return 2;
    int64_t n = nowSec();
    return n >= m.at + 2 * 3600 + 900 ? 2 : n >= m.at && !m.tbd ? 1 : 0;
}

// ---- adlar ve logolar ----
static const struct { int espn, fm; } FM[] = { {432,8637},{1895,10188},{997,9752},{132335,96498},{995,1569},{436,8695},{6870,4685},{7914,1933},{7656,2166},{789,1925},{996,7800},{7648,8622},{132334,357274},{19267,281467},{9078,4678},{11429,9750},{20070,4081},{20729,4681},
    {86,8633},{83,8634},{160,9847},{2572,10171},{244,8603},{124,9789},{364,8650},{2250,9768},{359,9825},{362,10252},{382,8456},{110,8636},{437,9773},{570,8342},{102,10205},{132,9823},{1068,9906},{360,10260},{493,9728},{4411,9977},{134,10269},{510,8478},{114,9875},{11420,178475},{166,8639},{2980,8402},{104,8686},{175,8588},{148,8640},{494,7787},{887,8563},{142,10235},{21922,951893},{521,6019} };
int fotmobId(int id) { for (auto& x : FM) if (x.espn == id) return x.fm; return 0; }
static wstring fmLogo(int id) { return L"https://images.fotmob.com/image_resources/logo/teamlogo/" + std::to_wstring(id) + L".png"; }
wstring teamLogo(int id) { int f = fotmobId(id); return f ? fmLogo(f) : L"https://a.espncdn.com/i/teamlogos/soccer/500/" + std::to_wstring(id) + L".png"; }
static const wchar_t* TR[][2] = { {L"Besiktas",L"Beşiktaş"},{L"Fenerbahce",L"Fenerbahçe"},{L"Istanbul Basaksehir",L"Başakşehir"},{L"Kasimpasa",L"Kasımpaşa"},{L"Goztepe",L"Göztepe"},{L"Eyupspor",L"Eyüpspor"},{L"Genclerbirligi",L"Gençlerbirliği"},{L"Fatih Karagumruk",L"Karagümrük"},{L"Caykur Rizespor",L"Rizespor"},{L"Amed SFK",L"Amed SF"},{L"Amed SK",L"Amed SF"},{L"Gaziantep FK",L"Gaziantep"},{L"Erzurum BB",L"Erzurumspor"},{L"Feyenoord Rotterdam",L"Feyenoord"},
    {L"Paris Saint-Germain",L"PSG"},{L"VfB Stuttgart",L"Stuttgart"},{L"AEK Athens",L"AEK"},{L"Bayern Munich",L"Bayern Münih"},{L"Atlético Madrid",L"Atlético"},{L"Manchester United",L"Man United"},{L"Manchester City",L"Man City"},{L"Borussia Dortmund",L"Dortmund"} };
static wstring nameOf(J t) {
    wstring d = t["displayName"].str(), n = t["name"].str(), s = t["shortDisplayName"].str();
    for (auto& x : TR) if (d == x[0] || n == x[0]) return lang() != LNG_TR && !wcscmp(x[1], L"Bayern Münih") ? L"Bayern" : x[1];
    return !s.empty() ? s : !d.empty() ? d : !n.empty() ? n : L"Rakip";
}
static wstring logoOf(J t) { int id = int(t["id"].num()); return id ? teamLogo(id) : L""; }
static wstring cupOf(const wstring& slug, const wstring& other) {
    if (slug == cfg.league) return cfg.leagueName;
    if (slug == L"uefa.champions") return L"Şampiyonlar Ligi";
    if (slug == L"uefa.europa") return L"Avrupa Ligi";
    if (slug == L"uefa.europa.conf") return L"Konferans Ligi";
    if (slug == L"tur.cup") return L"Türkiye Kupası";
    if (slug == L"tur.supercup") return L"Süper Kupa";
    return other.empty() ? L"Maç" : other;
}
// Turnuva logolari. Kullanicinin turnuva klasorune koydugu PNG her zaman onceliklidir.
static const struct { const wchar_t *slug, *cup, *file, *url; } CUPS[] = {
    { L"tur.1", L"Süper Lig", L"super-lig", L"https://i.hizliresim.com/2ejpr4fh6.png" },
    { L"uefa.champions", L"Şampiyonlar Ligi", L"sampiyonlar-ligi", L"https://i.hizliresim.com/lou2fziad.png" },
    { L"tur.cup", L"Türkiye Kupası", L"turkiye-kupasi", L"https://i.hizliresim.com/8n04n8saf.png" },
    { L"tur.supercup", L"Süper Kupa", L"super-kupa", L"https://i.hizliresim.com/1rbu9pnu7.png" },
    { L"uefa.europa", L"Avrupa Ligi", L"avrupa-ligi", L"" }, { L"uefa.europa.conf", L"Konferans Ligi", L"konferans-ligi", L"" } };
wstring cupLogo(const Match& m) {
    for (auto& c : CUPS) if (m.slug.empty() ? m.cup == c.cup : m.slug == c.slug) {
        wstring f = dataDir() + L"\\turnuva\\" + c.file + L".png"; return GetFileAttributesW(f.c_str()) != INVALID_FILE_ATTRIBUTES ? L"file:" + f : c.url;
    }
    return L"";
}
wstring logoFile(const wstring& url) {
    if (!url.compare(0, 5, L"file:")) return url.substr(5);
    uint64_t h = 1469598103934665603ull; for (wchar_t c : url) h = (h ^ c) * 1099511628211ull;
    wchar_t b[32]; swprintf(b, 32, L"%08x%08x", unsigned(h >> 32), unsigned(h)); return dataDir() + L"\\logo\\" + b + L".png";
}

// ---- mac ----
static int scoreOf(J s) { if (s.isObject()) { J v = s["value"]; return v ? int(v.num(-1) + .5) : int(s["displayValue"].num(-1)); } return s ? int(s.num(-1)) : -1; }
static int stateNum(const wstring& s) { return s == L"in" ? 1 : s == L"post" ? 2 : 0; }
static bool readMatch(J e, const wstring& slug, Match& m) {
    J c = e["competitions"].first(), us, them;
    for (J x = c["competitors"].first(); x; x = x.next()) { J id = x["team"]["id"]; (int((id ? id : x["id"]).num()) == cfg.team ? us : them) = x; }
    m.at = parseIso(e["date"].str());
    if (!us || !them["team"] || !m.at) return false;
    J st = c["status"] ? c["status"] : e["status"], tv = e["timeValid"] ? e["timeValid"] : c["timeValid"];
    m.id = e["id"].str(); m.home = us["homeAway"].str() == L"home"; m.name = nameOf(them["team"]); m.logo = logoOf(them["team"]);
    m.slug = e["league"]["slug"].str(); if (m.slug.empty()) m.slug = slug;
    m.cup = cupOf(m.slug, e["league"]["shortName"] ? e["league"]["shortName"].str() : e["league"]["name"].str());
    m.tbd = tv.no(); m.state = stateNum(st["type"]["state"].str()); m.half = st["type"]["name"].str().find(L"HALFTIME") != wstring::npos;
    m.clock = st["displayClock"].str(); m.period = int(st["period"].num());
    m.us = scoreOf(us["score"]); m.them = scoreOf(them["score"]);
    m.venue = c["venue"]["fullName"].str(); m.city = c["venue"]["address"]["city"].str(); m.loaded = nowSec();
    for (J d = c["details"].first(); d; d = d.next()) if (d["scoringPlay"].yes()) {
        Goal g; g.min = d["clock"]["displayValue"].str(); g.who = d["athletesInvolved"].first()["displayName"].str(); if (g.who.empty()) g.who = L"Gol";
        g.us = int(d["team"]["id"].num()) == cfg.team;
        if (d["ownGoal"].yes()) g.who += tr(L" (K.K.)"); else if (d["penaltyKick"].yes()) g.who += L" (P)";
        m.goals.push_back(g);
    }
    return true;
}
static const wchar_t* SOC = L"https://site.api.espn.com/apis/site/v2/sports/soccer/";
static bool board(Net& net, const wstring& slug, int64_t day, Match& m) {
    uint64_t v = uint64_t(day) * 10000000 + 116444736000000000ull; FILETIME f = { DWORD(v), DWORD(v >> 32) }; SYSTEMTIME u; FileTimeToSystemTime(&f, &u);
    wchar_t d[16]; swprintf(d, 16, L"%04d%02d%02d", u.wYear, u.wMonth, u.wDay);
    std::string b; if (!net.get(SOC + slug + L"/scoreboard?dates=" + d, b)) return false;
    for (J e = J(b.c_str())["events"].first(); e; e = e.next()) { Match x; if (readMatch(e, slug, x)) { m = x; return true; } }
    return false;
}

// ---- ek-maclar.txt: kaynagin vermedigi kupa maclari ----
static const char* EXTRA_DEFAULT =
    "# ESPN'in vermedigi maclar. Her satir:  tarih saat | rakip | turnuva | sehir | E ya da D | FotMob takim no | SofaScore mac no | skor (biz-onlar)\r\n"
    "# Saatler Turkiye saatidir. Son iki alan bos kalabilir.\r\n"
    "2026-12-23 20:30 | Muşspor | Türkiye Kupası | | E | 874731 | 17695611 | 7-0\r\n"
    "2027-01-04 20:30 | Konyaspor | Süper Kupa | Adana | E | 8622 | 17755000 |\r\n";
static std::vector<Match> readExtra() {
    std::vector<Match> out; wstring path = dataDir() + (cfg.team == 432 ? wstring(L"\\ek-maclar.txt") : L"\\ek-maclar-" + std::to_wstring(cfg.team) + L".txt"); /* her takimin kendi dosyasi */ std::string s;
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr); DWORD n;
    if (f == INVALID_HANDLE_VALUE) {
        if (GetLastError() != ERROR_FILE_NOT_FOUND || cfg.team != 432) return out;
        s = EXTRA_DEFAULT; f = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, 0, nullptr);
        if (f != INVALID_HANDLE_VALUE) { WriteFile(f, s.data(), DWORD(s.size()), &n, nullptr); CloseHandle(f); }
    } else { char b[4096]; while (s.size() < 65536 && ReadFile(f, b, sizeof b, &n, nullptr) && n) s.append(b, n); CloseHandle(f); }
    int len = MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0); wstring w(len, 0); MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), &w[0], len);
    for (size_t a = 0; a < w.size();) {
        size_t z = w.find(L'\n', a); if (z == wstring::npos) z = w.size();
        wstring line = w.substr(a, z - a), p[8]; a = z + 1;
        for (size_t i = 0, b = 0; i < 8 && b <= line.size(); ++i) { size_t c = line.find(L'|', b); if (c == wstring::npos) c = line.size(); wstring t = line.substr(b, c - b); size_t x = t.find_first_not_of(L" \t\r\xFEFF"), y = t.find_last_not_of(L" \t\r"); p[i] = x == wstring::npos ? L"" : t.substr(x, y - x + 1); b = c + 1; }
        int y, mo, d, h, mi; if (swscanf(p[0].c_str(), L"%d-%d-%d %d:%d", &y, &mo, &d, &h, &mi) != 5 || p[1].empty()) continue;
        Match m; m.at = civil(y, mo, d) * 86400 + (h - 3) * 3600 + mi * 60; m.name = p[1]; m.cup = p[2]; m.city = p[3]; m.home = p[4] != L"D"; m.sofa = _wtoi(p[6].c_str());
        if (int id = _wtoi(p[5].c_str())) m.logo = fmLogo(id);
        if (swscanf(p[7].c_str(), L"%d-%d", &m.us, &m.them) == 2) m.state = 2; else m.us = m.them = -1;
        out.push_back(m);
    }
    return out;
}
static bool sofaLive(Net& net, Match& m) {
    std::string b; if (!m.sofa || !net.get(L"https://api.sofascore.com/api/v1/event/" + std::to_wstring(m.sofa), b)) return false;
    J e = J(b.c_str())["event"]; if (!e) return false;
    wstring t = e["status"]["type"].str(); int code = int(e["status"]["code"].num()), h = int(e["homeScore"]["current"].num(-1)), a = int(e["awayScore"]["current"].num(-1));
    m.state = t == L"inprogress" ? 1 : t == L"finished" ? 2 : 0; m.half = code == 31; m.period = code == 6 ? 1 : code == 7 ? 2 : code == 41 ? 3 : code == 42 ? 4 : 0;
    m.us = m.home ? h : a; m.them = m.home ? a : h; m.loaded = nowSec();
    int64_t s = int64_t(e["time"]["currentPeriodStartTimestamp"].num()); m.clock = s ? std::to_wstring(std::max<int64_t>(1, (nowSec() - s) / 60 + 1 + int(e["time"]["initial"].num()) / 60)) + L"'" : L"";
    return true;
}

// ---- tablolar ----
const League LEAGUES[] = { { L"tur.1", L"Süper Lig" }, { L"eng.1", L"Premier Lig" }, { L"esp.1", L"La Liga" }, { L"ger.1", L"Bundesliga" }, { L"ita.1", L"Serie A" }, { L"fra.1", L"Ligue 1" }, { L"ned.1", L"Eredivisie" }, { L"por.1", L"Portekiz" }, { L"bel.1", L"Belçika" }, { L"gre.1", L"Yunanistan" }, { L"sco.1", L"İskoçya" }, { L"ksa.1", L"Suudi Arabistan" }, { L"usa.1", L"MLS" }, { L"bra.1", L"Brezilya" }, { L"arg.1", L"Arjantin" } };
const int LEAGUE_COUNT = int(sizeof LEAGUES / sizeof *LEAGUES);
// Bazi ligler gruplara ayrilir (MLS, Arjantin): puan sayfasi takimin kendi grubunu, secme ekrani (all) hepsini alir.
static void readTable(Net& net, const wstring& slug, std::vector<Team>& out, bool all = false) {
    std::string b; if (!net.get(L"https://site.api.espn.com/apis/v2/sports/soccer/" + slug + L"/standings", b)) return;
    std::vector<Team> v;
    for (J c = J(b.c_str())["children"].first(); c; c = c.next()) {
      std::vector<Team> part; bool mine = false;
      for (J e = c["standings"]["entries"].first(); e; e = e.next()) {
        Team t; t.id = int(e["team"]["id"].num()); t.name = nameOf(e["team"]); t.logo = logoOf(e["team"]);
        for (J s = e["stats"].first(); s; s = s.next()) { wstring n = s["name"].str(); int x = int(s["value"].num());
            if (n == L"rank") t.rank = x; else if (n == L"gamesPlayed") t.gp = x; else if (n == L"pointDifferential") t.gd = x; else if (n == L"points") t.pts = x; }
        wstring q = e["note"]["color"].str(); unsigned rgb; if (swscanf(q.c_str() + (q[0] == L'#'), L"%6x", &rgb) == 1) t.zone = rgb;
        mine |= t.id == cfg.team; part.push_back(t);
      }
      if (all) v.insert(v.end(), part.begin(), part.end()); else if (v.empty() || mine) v.swap(part);
    }
    std::stable_sort(v.begin(), v.end(), [](const Team& a, const Team& b) { return a.rank < b.rank; });
    if (!v.empty()) out.swap(v);
}
static void readScorers(Net& net, const wstring& slug, std::vector<Scorer>& out) {
    std::string b; if (!net.get(SOC + slug + L"/statistics", b)) return;
    std::vector<Scorer> v;
    for (J s = J(b.c_str())["stats"].first(); s; s = s.next()) if (s["name"].str() == L"goalsLeaders") {
        for (J x = s["leaders"].first(); x && v.size() < 30; x = x.next()) {
            J a = x["athlete"], t = x["team"] ? x["team"] : a["team"]; Scorer g; g.name = a["displayName"].str(); g.goals = int(x["value"].num() + .5);
            g.team = int(t["id"].num()); g.teamName = nameOf(t); g.logo = logoOf(t);
            wstring d = x["displayValue"].str(); size_t q = d.find(L"Matches:"); if (q != wstring::npos) g.gp = _wtoi(d.c_str() + q + 8);
            if (!g.name.empty() && g.goals > 0) v.push_back(g);
        }
        break;
    }
    std::stable_sort(v.begin(), v.end(), [](const Scorer& a, const Scorer& b) { return a.goals != b.goals ? a.goals > b.goals : (a.gp ? a.gp : 99) < (b.gp ? b.gp : 99); });
    for (size_t i = 0; i < v.size(); ++i) v[i].rank = i && v[i].goals == v[i - 1].goals ? v[i - 1].rank : int(i) + 1;
    if (!v.empty()) out.swap(v);
}

// ---- is parcacigi: yalniz yenileme surerken yasar ----
static void saveLogos(Net& net, const std::set<wstring>& urls);
static void fetchLogos(Net& net, const Data& d) {
    std::set<wstring> urls{ teamLogo(cfg.team) };
    for (auto* l : { &d.next, &d.past }) for (auto& m : *l) urls.insert(m.logo);
    if (d.hasLive) { urls.insert(d.live.logo); urls.insert(cupLogo(d.live)); }
    for (auto& m : d.next) urls.insert(cupLogo(m));
    for (int i = 0; i < 2; ++i) { for (auto& t : d.table[i]) urls.insert(t.logo); for (auto& s : d.scorers[i]) urls.insert(s.logo); }
    saveLogos(net, urls);
}
static void saveLogos(Net& net, const std::set<wstring>& urls) {
    static SRWLOCK one = SRWLOCK_INIT; struct Hold { Hold() { AcquireSRWLockExclusive(&one); } ~Hold() { ReleaseSRWLockExclusive(&one); } } hold; // iki is parcacigi ayni dosyaya yazmasin
    int fresh = 0; std::string b; wstring part = dataDir() + L"\\logo\\indirilen.part";
    for (auto& u : urls) {
        if (u.empty() || !u.compare(0, 5, L"file:")) continue;
        wstring f = logoFile(u); if (GetFileAttributesW(f.c_str()) != INVALID_FILE_ATTRIBUTES) continue;
        if (!net.get(u, b, 2u << 20) || b.compare(0, 4, "\x89PNG")) continue;
        HANDLE h = CreateFileW(part.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr); if (h == INVALID_HANDLE_VALUE) return;
        DWORD n = 0; bool ok = WriteFile(h, b.data(), DWORD(b.size()), &n, nullptr) && n == b.size(); CloseHandle(h);
        if (ok && MoveFileExW(part.c_str(), f.c_str(), MOVEFILE_REPLACE_EXISTING) && ++fresh % 8 == 0) PostMessageW(gWnd, WM_LOGOS, 0, 0);
    }
    if (fresh) PostMessageW(gWnd, WM_LOGOS, 0, 0);
}
static DWORD WINAPI fullThread(void* arg) {
    std::unique_ptr<Data> d((Data*)arg); int64_t now = nowSec();
    {
        Net net; std::string a; const wstring sch = SOC + wstring(L"all/teams/") + std::to_wstring(cfg.team) + L"/schedule";
        std::vector<Match> next, past; bool okN = false, okP = false;
        auto read = [&](const wstring& url, bool post, std::vector<Match>& out) {
            if (!net.get(url, a)) return false;
            J ev = J(a.c_str())["events"]; if (!ev.isArray()) return false;
            for (J e = ev.first(); e; e = e.next()) { Match m; if (readMatch(e, L"", m) && (post ? m.state == 2 && m.us >= 0 && m.them >= 0 : m.state != 2 && m.at + 3 * 3600 > now)) { m.goals.clear(); out.push_back(m); } }
            return true;
        };
        okN = read(sch + L"?fixture=true", false, next); okP = read(sch, true, past);
        for (auto& x : readExtra()) {
            auto& l = x.state == 2 ? past : next; if (x.state != 2 && x.at + 3 * 3600 < now) continue;
            if (std::none_of(l.begin(), l.end(), [&](const Match& m) { return std::llabs(m.at - x.at) < 12 * 3600; })) l.push_back(x);
        }
        std::sort(next.begin(), next.end(), [](const Match& x, const Match& y) { return x.at < y.at; });
        std::sort(past.begin(), past.end(), [](const Match& x, const Match& y) { return x.at > y.at; });
        if (next.size() > 20) next.resize(20);
        if (past.size() > 12) past.resize(12);
        if (okN) d->next.swap(next);
        if (okP) d->past.swap(past);
        d->okFixture = okN && okP; d->team = cfg.team;
        // Bugun oynanan ya da yeni biten mac: fikstur listesi canli skoru tasimaz.
        d->hasLive = false; Match m;
        std::vector<wstring> where = { cfg.league, L"uefa.champions", L"uefa.europa" }; for (auto& x : d->next) if (!x.slug.empty() && std::llabs(x.at - now) < 5 * 3600 && std::find(where.begin(), where.end(), x.slug) == where.end()) where.insert(where.begin(), x.slug); // bugunku kupa maci
        for (const wstring& s : where)
            if (board(net, s, now, m) && (m.state == 1 || (m.state == 2 && now < m.at + 5 * 3600))) { d->live = m; d->hasLive = true; break; }
        std::string().swap(a);
        readTable(net, cfg.league, d->table[0]); readTable(net, L"uefa.champions", d->table[1]);
        readScorers(net, cfg.league, d->scorers[0]); readScorers(net, L"uefa.champions", d->scorers[1]);
        Data* out = new Data(*d);
        if (!PostMessageW(gWnd, WM_DATA, 0, LPARAM(out))) delete out;
        fetchLogos(net, *d);
    }
    PostMessageW(gWnd, WM_WORK_DONE, 0, 0); return 0;
}
static DWORD WINAPI teamsThread(void* arg) {
    std::unique_ptr<TeamList> l((TeamList*)arg); Net net; readTable(net, l->slug, l->teams, true); std::set<wstring> urls; for (auto& t : l->teams) urls.insert(t.logo);
    const wchar_t* order = L"tr-TR"; std::sort(l->teams.begin(), l->teams.end(), [&](const Team& a, const Team& b) { return CompareStringEx(order, LINGUISTIC_IGNORECASE, a.name.c_str(), -1, b.name.c_str(), -1, nullptr, nullptr, 0) == CSTR_LESS_THAN; });
    TeamList* out = l.release(); if (!PostMessageW(gWnd, WM_TEAMS, 0, LPARAM(out))) delete out;
    saveLogos(net, urls); return 0;
}
void startTeams(const wstring& slug) { auto* l = new TeamList; l->slug = slug; HANDLE h = CreateThread(nullptr, 256 << 10, teamsThread, l, STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr); if (h) CloseHandle(h); else delete l; }
static DWORD WINAPI liveThread(void* arg) {
    std::unique_ptr<Match> m((Match*)arg);
    {
        Net net; Match x; bool ok;
        if (m->sofa) { x = *m; ok = sofaLive(net, x); }
        else { ok = board(net, m->slug, m->at, x) && (m->id.empty() || x.id == m->id); }
        if (ok) { Match* out = new Match(x); if (!PostMessageW(gWnd, WM_LIVE, 0, LPARAM(out))) delete out; }
    }
    PostMessageW(gWnd, WM_WORK_DONE, 0, 0); return 0;
}
template <class T> static void launch(LPTHREAD_START_ROUTINE f, T* arg) {
    working = true; HANDLE h = CreateThread(nullptr, 256 << 10, f, arg, STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr);
    if (h) CloseHandle(h); else { delete arg; working = false; }
}
void startFull(const Data* old) { if (!working && cfg.team) launch(fullThread, new Data(*old)); }
void startLive(const Match& m) { if (!working) launch(liveThread, new Match(m)); }
