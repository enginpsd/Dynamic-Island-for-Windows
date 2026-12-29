// Ekran goruntusu: Windows pano degisince haber verir, bosta hicbir sey calismaz. Goruntu kucuk bir PNG olarak saklanir ki adadan suruklenebilsin.
#include "ui.h"
#include <shlobj.h>
#include <shobjidl.h>

static volatile LONG busy; static wstring source = tr(L"henüz yok"); static ULONGLONG lastAt; static size_t lastHash; bool ownDrag;
static wstring folder() { return dataDir() + L"\\ekran"; }
static wstring ownerName() {
    HWND o = GetClipboardOwner(); DWORD pid = 0; if (o) GetWindowThreadProcessId(o, &pid); if (!pid) return L""; HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid); if (!h) return L"?";
    wchar_t b[1024]; DWORD n = 1024; wstring s = QueryFullProcessImageNameW(h, 0, b, &n) ? wstring(b, n) : L"?"; CloseHandle(h); s.erase(0, s.rfind(L'\\') + 1); if (!s.empty()) CharLowerW(&s[0]); return s;
}
// Tarayicidan ya da Paint'ten kopyalanan resim ekran goruntusu degildir: yalniz bilinen araclar ve sahipsiz pano (PrtSc) kabul edilir.
static bool isShot() {
    if (!IsClipboardFormatAvailable(CF_DIB) || IsClipboardFormatAvailable(CF_HDROP)) return false;
    wstring o = ownerName(); source = o.empty() ? L"PrtSc" : o; if (o.empty()) return !IsClipboardFormatAvailable(RegisterClipboardFormatW(L"HTML Format"));
    static const wchar_t* K[] = { L"snippingtool", L"screenclipping", L"screensketch", L"sharex", L"lightshot", L"greenshot", L"flameshot", L"picpick", L"gamebar", L"explorer.exe", L"svchost.exe" }; for (auto k : K) if (o.find(k) != wstring::npos) return true; return false;
}
static void prune() { // son 10 goruntu kalir
    std::vector<wstring> all; WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((folder() + L"\\*.png").c_str(), &f); if (h == INVALID_HANDLE_VALUE) return; do all.push_back(f.cFileName); while (FindNextFileW(h, &f)); FindClose(h);
    std::sort(all.begin(), all.end()); for (size_t i = 0; i + 10 < all.size(); ++i) DeleteFileW((folder() + L"\\" + all[i]).c_str());
}
static DWORD WINAPI run(void* a) {
    int px = int(INT_PTR(a)); std::vector<BYTE> raw; for (int i = 0; i < 20 && raw.empty(); ++i) { if (OpenClipboard(nullptr)) { if (HANDLE h = GetClipboardData(CF_DIB)) { size_t n = GlobalSize(h); if (const void* p = n > sizeof(BITMAPINFOHEADER) && n < (400u << 20) ? GlobalLock(h) : nullptr) { raw.assign((const BYTE*)p, (const BYTE*)p + n); GlobalUnlock(h); } } CloseClipboard(); if (raw.empty()) break; } else Sleep(40); }
    Shot* s = nullptr;
    if (!raw.empty()) {
        auto* b = (BITMAPINFO*)raw.data(); const auto& k = b->bmiHeader; size_t colors = k.biBitCount <= 8 ? (k.biClrUsed ? k.biClrUsed : size_t(1) << k.biBitCount) * 4 : 0, off = k.biSize + colors + (k.biCompression == BI_BITFIELDS && k.biSize == sizeof(BITMAPINFOHEADER) ? 12 : 0), hash = raw.size();
        size_t need = off + size_t((k.biWidth * k.biBitCount + 31) / 32 * 4) * size_t(std::abs(k.biHeight)); for (size_t i = off; i < raw.size(); i += 4093) hash = hash * 31 + raw[i];
        bool same = hash == lastHash && GetTickCount64() - lastAt < 10000; // bazi araclar panoyu iki kez yazar
        if (!same && k.biWidth > 0 && need <= raw.size() + 4) {
            lastHash = hash; lastAt = GetTickCount64(); Bitmap src(b, raw.data() + off); int w = int(src.GetWidth()), h = int(src.GetHeight());
            if (src.GetLastStatus() == Ok && w > 8 && h > 8) {
                CreateDirectoryW(folder().c_str(), nullptr); SYSTEMTIME t; GetLocalTime(&t); wchar_t n[80]; swprintf(n, 80, L"\\Ekran görüntüsü %04d-%02d-%02d %02d.%02d.%02d.png", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
                static const CLSID PNG = { 0x557cf406, 0x1a04, 0x11d3, { 0x9a, 0x73, 0, 0, 0xf8, 0x1e, 0xf3, 0x2e } }; s = new Shot{ folder() + n, nullptr, w, h };
                int tw = px, th = px * SHOT_H / SHOT_W; s->thumb = new Bitmap(tw, th, PixelFormat32bppPARGB); { Graphics q(s->thumb); q.SetInterpolationMode(InterpolationModeHighQualityBicubic); q.SetPixelOffsetMode(PixelOffsetModeHalf); float z = std::min(float(w) / float(tw), float(h) / float(th)), cw = float(tw) * z, ch = float(th) * z; ImageAttributes ia; ia.SetWrapMode(WrapModeTileFlipXY); q.DrawImage(&src, RectF(0, 0, float(tw), float(th)), (float(w) - cw) / 2, (float(h) - ch) / 2, cw, ch, UnitPixel, &ia); }
                if (src.Save(s->path.c_str(), &PNG, nullptr) != Ok) { delete s->thumb; delete s; s = nullptr; } else prune();
            }
        }
    }
    raw = std::vector<BYTE>(); InterlockedExchange(&busy, 0); HeapCompact(GetProcessHeap(), 0); if (s && !PostMessageW(gWnd, WM_SHOT, 0, LPARAM(s))) { delete s->thumb; delete s; }
    return 0;
}
void shotCheck(int px) { if (!isShot() || InterlockedCompareExchange(&busy, 1, 0)) return; HANDLE h = CreateThread(nullptr, 512 << 10, run, (void*)INT_PTR(px), STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr); if (h) CloseHandle(h); else InterlockedExchange(&busy, 0); }
void shotWatch(bool on) { static bool was; if (on == was) return; was = on; if (on) AddClipboardFormatListener(gWnd); else RemoveClipboardFormatListener(gWnd); }
wstring shotInfo() { return tr(L"panoya son yazan: ") + source; }
struct DragSource final : IDropSource {
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID r, void** o) override { if (r == __uuidof(IUnknown) || r == __uuidof(IDropSource)) { *o = this; return S_OK; } *o = nullptr; return E_NOINTERFACE; }
    ULONG STDMETHODCALLTYPE AddRef() override { return 2; } ULONG STDMETHODCALLTYPE Release() override { return 1; }
    HRESULT STDMETHODCALLTYPE QueryContinueDrag(BOOL esc, DWORD keys) override { return esc || (keys & MK_RBUTTON) ? DRAGDROP_S_CANCEL : keys & MK_LBUTTON ? S_OK : DRAGDROP_S_DROP; }
    HRESULT STDMETHODCALLTYPE GiveFeedback(DWORD) override { return DRAGDROP_S_USEDEFAULTCURSORS; }
};
static DragSource dragSource;
void shotDrag(const wstring& path) { // dosyanin kopyasi verilir, asli kalir
    IShellItem* it = nullptr; IDataObject* d = nullptr; if (FAILED(SHCreateItemFromParsingName(path.c_str(), nullptr, __uuidof(IShellItem), (void**)&it)) || !it) return;
    if (SUCCEEDED(it->BindToHandler(nullptr, BHID_DataObject, __uuidof(IDataObject), (void**)&d)) && d) { DWORD e = 0; ownDrag = true; HRESULT r = DoDragDrop(d, &dragSource, DROPEFFECT_COPY, &e); (void)r; ownDrag = false;
#ifdef ISLAND_TEST
        fprintf(stderr, "SURUKLE %lx etki %lu\n", r, e); fflush(stderr);
#endif
        d->Release(); }
    it->Release();
}
