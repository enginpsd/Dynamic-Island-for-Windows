// Ses: ana ses degisimi, calan sesin yuksekligi ve uygulama sesleri (Windows Core Audio).
// Hepsi ana is parcacigindan cagrilir; Windows'un haber verdigi yerlerden yalniz mesaj gonderilir.
#include "ui.h"
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <audiopolicy.h>

// MinGW basliginda eksik: IAudioMeterInformation
struct Meter : IUnknown { virtual HRESULT STDMETHODCALLTYPE GetPeakValue(float*) = 0; };
static const GUID IID_Meter = { 0xc02216f6, 0x8c67, 0x4b5b, { 0x9d, 0x00, 0xd0, 0x08, 0xe7, 0x3e, 0x00, 0x64 } };
static const GUID OURS = { 0x6b0c1f52, 0x4c1e, 0x4d5b, { 0x9a, 0x51, 0x53, 0x6b, 0x41, 0x64, 0x61, 0x01 } }; // kendi degisikligimizi tanimak icin
template <class T> static void drop(T*& p) { if (p) { p->Release(); p = nullptr; } }

static LONG hrVolume = -1, hrMeter = -1; static volatile LONG volumeNews;
struct VolumeSink final : IAudioEndpointVolumeCallback {
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID r, void** o) override { if (r == __uuidof(IUnknown) || r == __uuidof(IAudioEndpointVolumeCallback)) { *o = this; return S_OK; } *o = nullptr; return E_NOINTERFACE; }
    ULONG STDMETHODCALLTYPE AddRef() override { return 2; } ULONG STDMETHODCALLTYPE Release() override { return 1; } // surec boyunca yasar
    HRESULT STDMETHODCALLTYPE OnNotify(PAUDIO_VOLUME_NOTIFICATION_DATA d) override { InterlockedIncrement(&volumeNews); if (d && d->guidEventContext != OURS) PostMessageW(gWnd, WM_VOLUME, WPARAM(d->fMasterVolume * 100 + .5f), d->bMuted); return S_OK; }
};
struct DeviceSink final : IMMNotificationClient {
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID r, void** o) override { if (r == __uuidof(IUnknown) || r == __uuidof(IMMNotificationClient)) { *o = this; return S_OK; } *o = nullptr; return E_NOINTERFACE; }
    ULONG STDMETHODCALLTYPE AddRef() override { return 2; } ULONG STDMETHODCALLTYPE Release() override { return 1; }
    HRESULT STDMETHODCALLTYPE OnDefaultDeviceChanged(EDataFlow f, ERole r, LPCWSTR) override { if (f == eRender && r == eMultimedia) PostMessageW(gWnd, WM_AUDIODEV, 0, 0); return S_OK; }
    HRESULT STDMETHODCALLTYPE OnDeviceStateChanged(LPCWSTR, DWORD) override { return S_OK; } HRESULT STDMETHODCALLTYPE OnDeviceAdded(LPCWSTR) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE OnDeviceRemoved(LPCWSTR) override { return S_OK; } HRESULT STDMETHODCALLTYPE OnPropertyValueChanged(LPCWSTR, const PROPERTYKEY) override { return S_OK; }
};
static VolumeSink volumeSink; static DeviceSink deviceSink;
static IMMDeviceEnumerator* devices; static IMMDevice* device; static IAudioEndpointVolume* master; static Meter* meter; static IAudioSessionManager2* sessions;
static Meter* other; static bool quiet; // ses varsayilan cikistan gelmiyorsa calan cikisin olceri
static std::vector<std::vector<ISimpleAudioVolume*>> controls; // ui.apps ile ayni sira; 0: ana ses

static void clearControls() { for (auto& v : controls) for (auto* c : v) c->Release(); controls.clear(); }
static void unbind() { clearControls(); if (master) master->UnregisterControlChangeNotify(&volumeSink); drop(sessions); drop(other); drop(meter); drop(master); drop(device); }
void audioBind() {
    unbind(); if (!devices || FAILED(devices->GetDefaultAudioEndpoint(eRender, eMultimedia, &device))) { device = nullptr; return; }
    if (SUCCEEDED(device->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_ALL, nullptr, (void**)&master)) && master) hrVolume = master->RegisterControlChangeNotify(&volumeSink);
    hrMeter = device->Activate(IID_Meter, CLSCTX_ALL, nullptr, (void**)&meter);
}
void audioStart() { if (devices) return; if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), (void**)&devices))) { devices = nullptr; return; } devices->RegisterEndpointNotificationCallback(&deviceSink); audioBind(); }
void audioEnd() { unbind(); if (devices) devices->UnregisterEndpointNotificationCallback(&deviceSink); drop(devices); }

#ifdef ISLAND_TEST
static bool pretend() { static bool b = getenv("ISLAND_MEDIA") != nullptr; return b; }
static std::vector<AppSound> made = { { tr(L"Genel ses"), 62, false, true }, { L"Spotify", 80, false, true }, { L"Discord", 45, false, true }, { L"Uzun Adlı Bir Oyun Programı", 100, true, false }, { L"Chrome", 30, false, false } };
#endif
// Varsayilan cikis sessizse calan baska bir cikis (kulaklik, HDMI, sanal kart) aranir.
static void findMeter() {
    IMMDeviceCollection* c = nullptr; UINT n = 0; if (!devices || FAILED(devices->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, &c)) || !c) return;
    c->GetCount(&n); for (UINT i = 0; i < n && i < 12; ++i) {
        IMMDevice* d = nullptr; Meter* m = nullptr; float p = 0; if (SUCCEEDED(c->Item(i, &d)) && d && SUCCEEDED(d->Activate(IID_Meter, CLSCTX_ALL, nullptr, (void**)&m)) && m && SUCCEEDED(m->GetPeakValue(&p)) && p > .0001f) { drop(other); other = m; m = nullptr; }
        drop(m); drop(d);
    }
    c->Release();
}
wstring audioInfo() { std::vector<AppSound> a; audioApps(a); wchar_t b[200]; swprintf(b, 200, tr(L"aygıt %ls, ses haberi 0x%08X (%d kez), ölçer 0x%08X%ls, seviye %.4f, %d uygulama"), device ? tr(L"var") : tr(L"yok"), unsigned(hrVolume), int(volumeNews), unsigned(hrMeter), other ? tr(L" (başka çıkış)") : quiet ? tr(L" (ses ölçülemiyor)") : L"", double(audioPeak()), int(a.empty() ? 0 : a.size() - 1)); return b; }
float audioPeak() {
#ifdef ISLAND_TEST
    static const float gain = getenv("ISLAND_PEAK") ? float(atof(getenv("ISLAND_PEAK"))) : 1; if (pretend() && gain > 0) return gain * (.45f + .4f * std::sin(float(GetTickCount64() % 100000) / 170.f));
#endif
    static ULONGLONG heard, scanned; ULONGLONG n = GetTickCount64(); float p = 0, q = 0;
    if (meter && FAILED(meter->GetPeakValue(&p))) p = 0;
    if (other && SUCCEEDED(other->GetPeakValue(&q))) p = std::max(p, q);
    if (p > .0001f) { heard = n; quiet = false; return p; }
    if (n - heard > 1500) quiet = true;
    if (quiet && n - scanned > 3000) { scanned = n; findMeter(); }
    return 0;
}
bool audioQuiet() { return quiet; }

static wstring processName(DWORD pid) {
    wstring s; HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid); if (!h) return s;
    wchar_t b[1024]; DWORD n = 1024; if (QueryFullProcessImageNameW(h, 0, b, &n)) { s.assign(b, n); size_t p = s.rfind(L'\\'); if (p != wstring::npos) s.erase(0, p + 1); } CloseHandle(h); return s;
}
// Ayni programin birden cok ses oturumu tek satirda toplanir. Sira: ana ses, Spotify, ses cikaranlar, digerleri.
void audioApps(std::vector<AppSound>& out) {
#ifdef ISLAND_TEST
    if (pretend()) { out = made; return; }
#endif
    clearControls(); out.clear(); float v = 0; BOOL mute = FALSE; if (master) { master->GetMasterVolumeLevelScalar(&v); master->GetMute(&mute); }
    if (!master) return;
    struct Row { AppSound a; std::vector<ISimpleAudioVolume*> c; int rank; }; std::vector<Row> rows;
    if (!sessions && device) device->Activate(__uuidof(IAudioSessionManager2), CLSCTX_ALL, nullptr, (void**)&sessions);
    IAudioSessionEnumerator* e = nullptr; int n = 0; if (sessions && SUCCEEDED(sessions->GetSessionEnumerator(&e)) && e) e->GetCount(&n);
    for (int i = 0; i < n && rows.size() < 24; ++i) {
        IAudioSessionControl* c = nullptr; IAudioSessionControl2* c2 = nullptr; ISimpleAudioVolume* s = nullptr; AudioSessionState st = AudioSessionStateExpired; DWORD pid = 0;
        if (SUCCEEDED(e->GetSession(i, &c)) && c && SUCCEEDED(c->GetState(&st)) && st != AudioSessionStateExpired && SUCCEEDED(c->QueryInterface(__uuidof(IAudioSessionControl2), (void**)&c2)) && c2 && c2->IsSystemSoundsSession() != S_OK && SUCCEEDED(c2->GetProcessId(&pid)) && pid && SUCCEEDED(c->QueryInterface(__uuidof(ISimpleAudioVolume), (void**)&s)) && s) {
            wstring exe = processName(pid); if (!exe.empty()) {
                AppSound a; a.name = sourceName(exe); float l = 0; BOOL m = FALSE; s->GetMasterVolume(&l); s->GetMute(&m); a.level = int(l * 100 + .5f); a.mute = m; a.active = st == AudioSessionStateActive;
                auto r = std::find_if(rows.begin(), rows.end(), [&](const Row& q) { return q.a.name == a.name; }); s->AddRef();
                if (r == rows.end()) rows.push_back({ a, { s }, 0 }); else { r->c.push_back(s); r->a.active |= a.active; r->a.mute &= a.mute; }
            }
        }
        drop(s); drop(c2); drop(c);
    }
    drop(e); for (auto& r : rows) r.rank = r.a.name == L"Spotify" ? 0 : r.a.active ? 1 : 2;
    std::stable_sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) { return a.rank < b.rank; });
    out.push_back({ tr(L"Genel ses"), int(v * 100 + .5f), mute != FALSE, true }); controls.emplace_back(); for (auto& r : rows) { out.push_back(r.a); controls.push_back(std::move(r.c)); }
}
void audioSet(int i, int level) {
#ifdef ISLAND_TEST
    if (pretend()) { made[i].level = level; made[i].mute = false; return; }
#endif
    float v = float(level) / 100; if (i == 0) { if (master) { master->SetMasterVolumeLevelScalar(v, &OURS); master->SetMute(FALSE, &OURS); } return; }
    if (i < int(controls.size())) for (auto* c : controls[i]) { c->SetMasterVolume(v, &OURS); c->SetMute(FALSE, &OURS); }
}
void audioMute(int i, bool on) {
#ifdef ISLAND_TEST
    if (pretend()) { made[i].mute = on; return; }
#endif
    if (i == 0) { if (master) master->SetMute(on, &OURS); return; }
    if (i < int(controls.size())) for (auto* c : controls[i]) c->SetMute(on, &OURS);
}
