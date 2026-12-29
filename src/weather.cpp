// Hava durumu: Open-Meteo (anahtar istemez). Konum otomatik bulunmaz; kullanicinin yazdigi sehir kullanilir.
#include "app.h"
#include "json.h"
#include <cwchar>
#include <memory>

wstring urlEncode(const wstring& s) {
    int n = WideCharToMultiByte(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0, nullptr, nullptr); std::string u(n, 0); if (n) WideCharToMultiByte(CP_UTF8, 0, s.data(), int(s.size()), &u[0], n, nullptr, nullptr);
    wstring o; for (unsigned char c : u) if ((c >= '0' && c <= '9') || ((c | 32) >= 'a' && (c | 32) <= 'z') || strchr("-_.~", c)) o += wchar_t(c); else { wchar_t b[4]; swprintf(b, 4, L"%%%02X", c); o += b; }
    return o;
}
static int rnd(double v) { return int(v < 0 ? v - .5 : v + .5); }
static int weekday(int y, int m, int d) { SYSTEMTIME s{}; s.wYear = WORD(y); s.wMonth = WORD(m); s.wDay = WORD(d); FILETIME f; SystemTimeToFileTime(&s, &f); FileTimeToSystemTime(&f, &s); return s.wDayOfWeek; }
static bool openMeteo(Net& net, const wchar_t* at, Weather& w) {
    std::string b; if (!net.get(wstring(L"https://api.open-meteo.com/v1/forecast?latitude=") + at + L"&current=temperature_2m,weather_code,is_day&daily=weather_code,temperature_2m_max,temperature_2m_min&timezone=auto&forecast_days=5", b)) return false;
    J j(b.c_str()), c = j["current"], d = j["daily"]; if (!c["temperature_2m"] || !c["weather_code"]) return false;
    w.temp = rnd(c["temperature_2m"].num()); w.code = int(c["weather_code"].num()); w.day = c["is_day"].num(1) > 0;
    J t = d["time"].first(), k = d["weather_code"].first(), hi = d["temperature_2m_max"].first(), lo = d["temperature_2m_min"].first();
    for (; w.n < 5 && t && k && hi && lo; t = t.next(), k = k.next(), hi = hi.next(), lo = lo.next()) { int y, m, dd; if (swscanf(t.str().c_str(), L"%d-%d-%d", &y, &m, &dd) != 3) break; w.d[w.n++] = { weekday(y, m, dd), int(k.num()), rnd(hi.num()), rnd(lo.num()) }; }
    return true;
}
// Yedek kaynak: Norvec Meteoroloji Enstitusu (api.met.no). Istekte uygulamanin adini yazmak zorunlu.
static int symbolCode(const wstring& s) {
    auto has = [&](const wchar_t* k) { return s.find(k) != wstring::npos; };
    return has(L"thunder") ? 95 : has(L"snowshowers") ? 85 : has(L"snow") ? 73 : has(L"showers") ? 80 : has(L"rain") || has(L"sleet") ? 63 : has(L"fog") ? 45 : has(L"partlycloudy") ? 2 : has(L"cloudy") ? 3 : has(L"fair") ? 1 : 0;
}
static bool metNo(Net& net, const wchar_t* at, Weather& w) {
    std::string b; if (!net.get(wstring(L"https://api.met.no/weatherapi/locationforecast/2.0/compact?lat=") + at, b, 8u << 20, agent())) return false;
    int64_t now = nowSec(); bool have = false; int day = -99, near_ = 99; double hi = 0, lo = 0;
    for (J e = J(b.c_str())["properties"]["timeseries"].first(); e; e = e.next()) {
        int y, mo, dd, h, mi; if (swscanf(e["time"].str().c_str(), L"%d-%d-%dT%d:%d", &y, &mo, &dd, &h, &mi) != 5) continue;
        SYSTEMTIME s{}; s.wYear = WORD(y); s.wMonth = WORD(mo); s.wDay = WORD(dd); s.wHour = WORD(h); s.wMinute = WORD(mi); FILETIME f; if (!SystemTimeToFileTime(&s, &f)) continue;
        int64_t t = int64_t(((uint64_t(f.dwHighDateTime) << 32 | f.dwLowDateTime) - 116444736000000000ull) / 10000000); if (t + 3600 <= now) continue;
        J data = e["data"], temp = data["instant"]["details"]["air_temperature"]; if (!temp) continue;
        J sum = data["next_1_hours"] ? data["next_1_hours"]["summary"] : data["next_6_hours"]["summary"]; wstring sym = sum["symbol_code"].str(); double v = temp.num();
        if (!have) { have = true; w.temp = rnd(v); w.code = symbolCode(sym); SYSTEMTIME l = localTime(now); w.day = sym.find(L"_night") != wstring::npos ? false : sym.find(L"_day") != wstring::npos ? true : l.wHour >= 7 && l.wHour < 19; }
        int k = dayDiff(t); if (k < 0) continue;
        if (k > 4) break;
        SYSTEMTIME l = localTime(t); if (k != day) { while (w.n <= k) w.d[w.n++] = {}; day = k; near_ = 99; hi = lo = v; }
        hi = v > hi ? v : hi; lo = v < lo ? v : lo; auto& q = w.d[k]; q.wday = l.wDayOfWeek; q.hi = rnd(hi); q.lo = rnd(lo); int gap = abs(int(l.wHour) - 13); if (gap < near_ && !sym.empty()) { near_ = gap; q.code = symbolCode(sym); } // gunun havasi: ogleye en yakin saat
    }
    return have;
}
static DWORD WINAPI run(void* arg) {
    std::unique_ptr<WeatherReply> r((WeatherReply*)arg); static bool backup = false; // ayni anda tek istek calisir
    {
        Net net; std::string b;
        if (r->lookup) {
            r->found = false; r->reached = net.get(wstring(L"https://geocoding-api.open-meteo.com/v1/search?count=1&format=json&language=") + langCode() + L"&name=" + urlEncode(r->city), b); r->error = int(net.code);
            if (r->reached) if (J c = J(b.c_str())["results"].first()) { r->city = c["name"].str(); r->lat = c["latitude"].num(); r->lon = c["longitude"].num(); r->found = !r->city.empty(); }
        }
        if (r->found) for (int i = 0; i < 2 && !r->w.ok; ++i) { // biri yanit vermezse digeri; calisan kaynak bir sonraki sefere de ilk denenir
            wchar_t at[64]; Weather w; bool met = backup != (i == 1); swprintf(at, 64, met ? L"%.4f&lon=%.4f" : L"%.4f&longitude=%.4f", r->lat, r->lon);
            if (met ? metNo(net, at, w) : openMeteo(net, at, w)) { w.ok = true; w.at = nowSec(); r->w = w; backup = met; } else if (!i) r->error = int(net.code);
        }
    }
    WeatherReply* out = r.release(); if (!PostMessageW(gWnd, WM_WEATHER, 0, LPARAM(out))) delete out;
    return 0;
}
bool startWeather(const wstring& city, bool lookup) {
    auto* r = new WeatherReply; r->city = city; r->lookup = lookup; r->lat = cfg.lat; r->lon = cfg.lon; r->found = !lookup;
    HANDLE h = CreateThread(nullptr, 256 << 10, run, r, STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr); if (!h) { delete r; return false; }
    CloseHandle(h); return true;
}
const wchar_t* weatherText(int c) {
    return lang() == LNG_TR && c == 3 ? L"Kapalı" : tr(c == 0 ? L"Açık" : c == 1 ? L"Az bulutlu" : c == 2 ? L"Parçalı bulutlu" : c == 3 ? L"Bulutlu" : c <= 48 ? L"Sisli" : c <= 57 ? L"Çisenti" : c <= 67 ? L"Yağmurlu" : c <= 77 ? L"Karlı" : c <= 82 ? L"Sağanak" : c <= 86 ? L"Kar sağanağı" : L"Gök gürültülü");
}
