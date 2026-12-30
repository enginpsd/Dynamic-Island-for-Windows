#pragma once
#include "app.h"
#include <objidl.h>
#include <algorithm>
#include <cmath>
using std::min; using std::max; // gdiplus.h bunlari bekliyor
#include <gdiplus.h>
using namespace Gdiplus;

enum { P_TODAY, P_MUSIC, P_YOUTUBE, P_APPS, P_MATCH, P_FIXTURE, P_TABLE, P_SCORERS, P_SETTINGS, P_SEARCH, P_SEND, PAGES }; inline bool matchPage(int p) { return p >= P_MATCH && p <= P_SCORERS; }
inline bool tabOn(int p) { return p == P_TODAY || !(cfg.hide >> p & 1); } // ayarlardan gizlenen sayfalar
const int TABS = P_MATCH + 1; // sagda 5 simge; mac sekmesinin icinde P_MATCH..P_SCORERS alt sayfalari var
enum { IN_NONE, IN_CITY, IN_YOUTUBE, IN_SEARCH };
enum { MEDIA_TOGGLE, MEDIA_NEXT, MEDIA_PREV, MEDIA_SEEK };
enum { HIT_NONE, HIT_LINK, HIT_SEG, HIT_CITY, HIT_YOUTUBE, HIT_BROWSER, HIT_GO, HIT_SPOTIFY, HIT_TOGGLE, HIT_NEXT, HIT_PREV, HIT_SEEK, HIT_MIXER, HIT_LYRICS, HIT_VOL = 20, HIT_MUTE = 25, HIT_TAB = 30, HIT_SUB = 40, HIT_APP = 50, HIT_TEAM = 70, HIT_LEAGUE = 80, HIT_RETRY, HIT_ASEG = 90, HIT_CLEAR = 92, HIT_SET = 100, HIT_STAB = 110, HIT_RES = 120, HIT_SEARCH = 130, HIT_SENDSTOP, HIT_QR };
// ---- izgara ---- Butun ekranlar bu olculeri kullanir; yeni bir sey eklerken de bunlara uy.
// Ada > kart > kart icindeki parca. Ic kose = dis kose - aradaki bosluk.
const float P = 12, GAP = 8, CW = 328, CH = 232, X0 = P, Y0 = P, X1 = X0 + CW, INSET = 16, T0 = X0 + INSET, T1 = X1 - INSET, TW = T1 - T0; // kartlar X0..X1, yazilar T0..T1
const float RAIL = 40, RAIL_ITEM = 32, OPEN_W = X1 + GAP + RAIL + P, OPEN_H = CH + 2 * P;
const float PILL_H = 32, R_PILL = PILL_H / 2, R_OUT = 32, R_CARD = R_OUT - P;
const float BAR_H = 36, HEAD_H = 28, LIST_Y = Y0 + HEAD_H + GAP, ROW_H = 38, WEB_Y = Y0 + BAR_H + GAP, WEB_H = 404; const int ROWS = 5, APP_COLS = 4, APP_ROWS = 2, ART_PX = 200;
inline float openHeight(int page) { return page == P_YOUTUBE ? WEB_Y + WEB_H + P : OPEN_H; } // YouTube disinda butun ekranlar ayni boydadir
struct Hit { RectF r; int id; };
struct Palette { DWORD ground, ink, accent; bool pale() const { return ink != 0xFFFFFF; } }; // zemin, yazi, vurgu
enum { THEME_BLACK, THEME_WHITE, THEME_TEAM, THEME_GLASS, THEME_COUNT }; extern const wchar_t* const THEME_NAMES[THEME_COUNT];
Palette palette(); void teamPalette(); float contrast(DWORD a, DWORD b); DWORD mainColor(Gdiplus::Bitmap* b);
void glassDraw(BYTE* bits, int w, int h, int stride, const RECT& at, HWND wnd, float radius, float scale); bool glassTick(HWND wnd, const RECT& a, const BYTE* bits, int stride, float scale); int glassMode(); void glassFree();
extern std::vector<Hit> hits;

struct Media {
    bool ok = false, spotify = false, playing = false, next = false, prev = false, toggle = false, seek = false; wstring title, artist, source; int64_t pos = 0, end = 0, stamp = 0; // 100 ns
    bool same(const Media& o) const { return ok == o.ok && playing == o.playing && next == o.next && prev == o.prev && toggle == o.toggle && seek == o.seek && title == o.title && artist == o.artist && source == o.source && pos == o.pos && end == o.end; }
};
struct MediaReply { Media m; Bitmap* art; bool artNew; DWORD color; };
wstring sourceName(const wstring& id); void mediaFast(bool on);
struct ShelfItem { wstring path, name; Bitmap* icon = nullptr; bool down = false; }; // down: yeni indirilen
void shelfLoad(int px = 0); void shelfAdd(const wstring& p); void shelfDrop(const wstring& p); void downloadsWatch(bool on, int px); bool runnable(const wstring& p); void fileReveal(const wstring& p); Bitmap* fileIcon(const wstring& path, int px);
// Telefona gonder
enum { SEND_WAIT, SEND_SEEN, SEND_MOVE, SEND_DONE, SEND_CUT, SEND_GONE, SEND_NONET };
struct Sending { bool on = false; int state = SEND_WAIT, side = 0, pct = 0; int64_t size = 0; ULONGLONG since = 0; wstring name; std::vector<char> code; }; // code: QR kareleri, side x side
void sendStart(const wstring& path); void sendStop(); bool sendBusy(); bool sendMine(WPARAM w); wstring sizeText(int64_t n); int qrMake(const std::string& s, std::vector<char>& out);
enum { RES_APP, RES_COPY, RES_NOTE, RES_YOUTUBE, RES_WEB };
struct Result { int kind; wstring title, sub, target; };
void searchOpen(); void searchClose(); void searchUpdate(int px); void searchReply(int kind, void* p, int px); Bitmap* searchIcon(const wstring& target);
enum { UPD_NONE, UPD_READY, UPD_ERROR, UPD_FAILED, UPD_BUSY, UPD_IDLE };
bool updatesOn(); wstring updatePage(); bool updateCheck(); bool updateInstall(); void updateClean();
struct SetRow { int id; wstring text, value; int kind; bool on; }; // kind: 0 anahtar, 1 secim, 2 is, 3 yalniz bilgi
std::vector<SetRow> settingsRows(int tab);
struct LyricLine { int ms; wstring text; };
enum { LYR_WAIT, LYR_OK, LYR_NONE, LYR_QUIET, LYR_ERROR };
struct Lyrics { wstring key; bool synced = false; int state = LYR_WAIT; std::vector<LyricLine> lines; };
wstring lyricsKey(const Media& m); void lyricsLoad(const Media& m); int lyricAt(const Lyrics& l, int64_t pos);
const int SHOT_W = 72, SHOT_H = 44; struct Shot { wstring path; Bitmap* thumb; int w, h; };
extern bool ownDrag; void shotWatch(bool on); void shotCheck(int px); void shotDrag(const wstring& path); wstring shotInfo();
struct Note { wstring title, body, target; Bitmap* icon = nullptr; };
void notesWatch(bool on, int px); wstring noteInfo(); Bitmap* appIcon(const wstring& target, int px);
struct AppItem { wstring name, target; bool pinned = false; Bitmap* icon = nullptr; };
void appsLoad(int px = 0); void appMark(const wstring& target, const wstring& name, int how); void appRun(const wstring& target); void appPick(); void appsDrop(bool on);
struct AppSound { wstring name; int level = 0; bool mute = false, active = false; };
wstring mediaInfo(); wstring audioInfo(); void audioStart(); void audioBind(); void audioEnd(); float audioPeak(); bool audioQuiet(); void audioApps(std::vector<AppSound>& out); void audioSet(int i, int level); void audioMute(int i, bool on);
// Kapaliyken kisa sureligine beliren haberler
enum { TOAST_SONG, TOAST_VOLUME, TOAST_POWER, TOAST_SHOT, TOAST_NOTE, TOAST_FILE, TOAST_UPDATE }; // son ikisi tiklanabilir
const float MIX_X = T0 + 104, MIX_W = TW - 104 - 48; const int MIX_ROWS = 3;
void mediaStart(); void mediaStop(); void mediaCommand(int what, int64_t value = 0); int64_t mediaPos(const Media& m);

enum { WEB_OFF, WEB_LOADING, WEB_READY, WEB_MISSING };
struct WebState { int state = WEB_OFF; bool shown = false, home = true, login = false; };
extern WebState web;
void webShow(const RECT& r, int radius); void webMove(const RECT& r); void webHide(); void webClose(); void webFail(); void webGo(const wstring& query); bool webTyping();

struct Ui {
    Weather weather; Media media; Bitmap* art = nullptr; int input = IN_NONE, home = P_TODAY, sub = P_MATCH, from = P_TODAY, fromScroll = 0, dir = 1; float slide = 1; // slide: sayfa gecisi, 0'dan 1'e
    int toast = TOAST_SONG, volume = 0, battery = 0; bool muted = false, charging = false, mixer = false; ULONGLONG toastUntil = 0; float toastA = 0, bars[4] = {}, tint[3] = {}, tintA = 0; DWORD color = 0; std::vector<AppSound> apps; std::vector<AppItem> launch; bool launchOk = false, drop = false, lyrics = false; Lyrics words; Shot shot = {}; Note mail;
    bool raf = false; int side = 0, setTab = 0, sel = 0, update = UPD_IDLE; wstring newVersion; std::vector<ShelfItem> shelf; ShelfItem got; std::vector<Result> results; Sending send;
    bool waving() const { return cfg.wave && media.ok && media.playing; }
    float toastW() const { return toast >= TOAST_NOTE ? 336.f : toast == TOAST_SONG ? 300.f : toast == TOAST_SHOT ? 276.f : 232.f; } float toastH() const { return toast >= TOAST_SHOT ? 64.f : toast == TOAST_SONG ? 60.f : 40.f; }
    int rows(int p) const { return matchPage(p) && picking() ? APP_ROWS : p == P_MUSIC ? lyrics ? 5 : MIX_ROWS : p == P_APPS ? APP_ROWS : ROWS; }
    wstring typed, note; int weatherError = 0, weatherFails = 0;
    Data data; int page = P_TODAY, scroll = 0; bool seg[PAGES] = {}; bool failed = false;
    wstring teamName, goalText; ULONGLONG goalUntil = 0;
    bool pick = false, welcome = false; int pending = -1; wstring pickLeague, pickLoaded; std::vector<Team> pickTeams; // takim secme ekrani
    bool picking() const { return pick || !cfg.team; }
    int listSize(int p) const { return p == P_SETTINGS ? int(settingsRows(setTab).size()) : p == P_SEARCH || p == P_SEND ? 0 : p == P_APPS && raf ? (int(shelf.size()) + APP_COLS - 1) / APP_COLS : matchPage(p) && picking() ? (int(pickTeams.size()) + APP_COLS - 1) / APP_COLS : p == P_APPS ? int(launch.size()) / APP_COLS + 1 : p == P_MUSIC && lyrics ? (words.synced ? 0 : int(words.lines.size())) : p == P_MUSIC ? (mixer ? int(apps.size()) : 0) : p == P_FIXTURE ? int((seg[p] ? data.past : data.next).size()) : p == P_TABLE ? int(data.table[seg[p]].size()) : p == P_SCORERS ? int(data.scorers[seg[p]].size()) : 0; }
    int clampScroll(int total) { return scroll = std::clamp(scroll, 0, std::max(0, total - rows(page))); }
    const Match* current() const {
        const Match* n = nullptr; for (auto& m : data.next) if (phaseOf(m) != 2) { n = &m; break; }
        if (data.hasLive && nowSec() < data.live.at + 5 * 3600) return &data.live; // biten mac bir sure daha gorunur
        return n;
    }
};
extern Ui ui;
// Sag tik menusu
struct MenuItem { int id = 0; wstring text; bool check = false; std::vector<MenuItem> sub; wstring note; int64_t dot = -1; bool line = false; }; // note: sagda soluk yazi, dot: renk ornegi, line: ayirma cizgisi
const float MENU_R = 20; int popupMenu(const std::vector<MenuItem>& items, float scale);
SizeF menuSize(const std::vector<MenuItem>& items, const wstring& title); int menuHit(const std::vector<MenuItem>& items, const wstring& title, float x, float y); void drawMenu(BYTE* bits, int w, int h, float scale, const std::vector<MenuItem>& items, const wstring& title, int hot);
Bitmap* roundIcon(Bitmap* icon, int px);
// Animasyon katmanlari: her parca bir kez cizilir, kareler yalniz bunlari kaydirir
struct Layer { std::vector<DWORD> px; int w = 0, h = 0; };
void layerOver(BYTE* bits, int w, int h, int stride, const Layer& l, int x, int y, float a, float radius, int inset, int left, int right); void islandGround(BYTE* bits, int w, int h, int stride, const float* rgb, float radius, float scale);
void layersStale(); void layersNext(); void layersFree(); void layersBuild(float scale, bool open, bool shut); void drawFrame(BYTE* bits, int w, int h, int stride, float scale, float open, const RECT& at, const RECT& want);
void drawIsland(BYTE* bits, int w, int h, int stride, float scale, float open, const RECT& at, const RECT& want);
float pillWidth(HDC dc); bool drawWave(BYTE* bits, int w, int h, int stride, float scale);
