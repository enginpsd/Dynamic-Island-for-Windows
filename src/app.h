#pragma once
#ifndef UNICODE
#define UNICODE
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <string>
#include <vector>
#include <cstdint>
#define APP L"DynamicIsland"                  // klasor, exe ve kayit adi
#define TITLE L"Dynamic Island for Windows"     // gorunen ad
#define APP_VERSION L"0.19.1"

using std::wstring;

struct Goal { wstring min, who; bool us = false; };
struct Match {
    int64_t at = 0, loaded = 0;          // unix saniye
    wstring id, name, logo, slug, cup, venue, city, clock;
    bool home = true, tbd = false, half = false;
    int state = 0, period = 0;           // state: 0 baslamadi, 1 oynaniyor, 2 bitti
    int us = -1, them = -1;              // -1: skor yok
    int sofa = 0;                        // elle yazilan maclar icin SofaScore numarasi
    std::vector<Goal> goals;
};
struct Team { int id = 0, rank = 0, gp = 0, gd = 0, pts = 0; COLORREF zone = CLR_INVALID; wstring name, logo; };
struct Scorer { int rank = 0, goals = 0, gp = 0, team = 0; wstring name, teamName, logo; };
struct Data {
    std::vector<Match> next, past;
    std::vector<Team> table[2];          // 0: lig, 1: Sampiyonlar Ligi
    std::vector<Scorer> scorers[2];
    Match live; bool hasLive = false;    // bugunku mac (oynaniyor ya da yeni bitti)
    bool okFixture = false; int team = 0; // hangi takim icin alindi
};
struct Weather { bool ok = false, day = true; int temp = 0, code = 0, n = 0; int64_t at = 0; struct { int wday, code, hi, lo; } d[5] = {}; };
struct WeatherReply { wstring city; double lat = 0, lon = 0; bool lookup = false, reached = true, found = false; int error = 0; Weather w; };
struct Config { int team = 0 /* 0: daha secilmedi */, theme = 0, offset = 0, zoom = 125; bool livePill = false, react = true, wave = true, cover = true, shots = true, notes = true, downloads = true, updates = true, plainQr = false; int hide = 0, key = 1, lang = 0; /* hide: gizli sayfalar (bit), key: kisayol, lang: 0 Windows'unki, 1 Turkce, digerleri LNG_ listesi */ wstring city; double lat = 0, lon = 0; wstring league = L"tur.1", leagueName = L"Süper Lig", teamName; };
struct League { const wchar_t *slug, *name; }; extern const League LEAGUES[]; extern const int LEAGUE_COUNT;
struct TeamList { wstring slug; std::vector<Team> teams; };

extern Config cfg;
extern HWND gWnd;

// data.cpp
enum { WM_DATA = WM_APP + 1, WM_LIVE, WM_LOGOS, WM_WORK_DONE, WM_APPBAR, WM_WEATHER, WM_MEDIA, WM_WEB, WM_VIDEO, WM_VOLUME, WM_AUDIODEV, WM_APPLIST, WM_APPDRAG, WM_FRAME, WM_LYRICS, WM_SHOT, WM_NOTE, WM_TEAMS, WM_SEARCH, WM_SHELF, WM_UPDATE, WM_SEND };
int64_t nowSec();
SYSTEMTIME localTime(int64_t t);
int dayDiff(int64_t t);                  // bugune gore gun farki
int phaseOf(const Match& m);             // 0 siradaki, 1 canli, 2 bitti
int fotmobId(int espnId);
wstring teamLogo(int espnId);
wstring cupLogo(const Match& m);           // turnuva logosu: klasordeki PNG, yoksa adres
wstring logoFile(const wstring& url);
void startFull(const Data* old);         // hepsini yenile
void startTeams(const wstring& slug);    // takim secme ekraninin listesi
void startLive(const Match& m);          // yalniz canli maci yenile
extern bool working;

// net.cpp
struct Net {
    void* session = nullptr; void* conn = nullptr; wstring host; unsigned long code = 0; // son yanit: HTTP kodu ya da Windows ag hatasi
    Net(); ~Net();
    bool get(const wstring& url, std::string& out, size_t cap = 8u << 20, const wchar_t* agent = nullptr);
};

// weather.cpp
bool startWeather(const wstring& city, bool lookup);
const wchar_t* weatherText(int code);
wstring urlEncode(const wstring& s);
const wchar_t* agent();                  // update.cpp

// draw.cpp
void drawInit(); void drawEnd();
void freeListLogos();
void dropLogoMisses();

// setup.cpp
wstring dataDir();
bool loadConfig(); /* true: ilk acilis */ void saveConfig(); void saveTeam();
bool autoStart(); void setAutoStart(bool on);
enum { LNG_TR = 1, LNG_EN, LNG_DE, LNG_FR, LNG_ES, LNG_IT, LNG_PT, LNG_RU, LNG_AZ, LNG_COUNT }; // ayar.ini'deki dil; 0: Windows'unki
int lang(); const wchar_t* langCode(); wchar_t thousands(); wchar_t decimal(); const wchar_t* tr(const wchar_t* s); inline wstring tr(const wstring& s) { return tr(s.c_str()); } // lang.cpp
bool silentInstall(bool quiet = false);                    // guncelleme: sormadan yerine gecer
bool offerInstall();                     // true: kurulan kopya basladi, bu surec kapansin
void uninstall(bool quiet);
