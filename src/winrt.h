// WinRT arayuzlerini baslik olmadan, sira numarasiyla cagirmak icin kucuk yardimcilar. Numaralar Windows SDK tanimindaki siradir (IInspectable ilk 6 yeri tutar).
#pragma once
#include "ui.h"
#include <roapi.h>
#include <winstring.h>

template <class... A> static HRESULT call(IUnknown* o, int slot, A... a) { return ((HRESULT(STDMETHODCALLTYPE*)(void*, A...))(*(void***)o)[slot])(o, a...); }
struct Ref { // kucuk COM sahibi
    IUnknown* p = nullptr; Ref() {} explicit Ref(IUnknown* q) : p(q) {} Ref(Ref&& o) : p(o.p) { o.p = nullptr; } Ref& operator=(Ref&& o) { std::swap(p, o.p); return *this; }
    ~Ref() { if (p) p->Release(); } explicit operator bool() const { return p; }
};
enum { ASYNC_RESULT = 8, ASYNCINFO_STATUS = 7, VEC_AT = 6, VEC_SIZE };
static const GUID IID_AsyncInfo_ = { 0x36, 0, 0, { 0xc0, 0, 0, 0, 0, 0, 0, 0x46 } };
static inline wstring hex(LONG v) { wchar_t b[16]; swprintf(b, 16, L"0x%08X", unsigned(v)); return b; }
static inline Ref get(const Ref& o, int slot) { Ref r; if (o && FAILED(call(o.p, slot, &r.p))) r.p = nullptr; return r; }
static inline wstring getStr(const Ref& o, int slot) { HSTRING h = nullptr; wstring s; if (o && SUCCEEDED(call(o.p, slot, &h)) && h) { UINT32 n; const wchar_t* c = WindowsGetStringRawBuffer(h, &n); s.assign(c, n); WindowsDeleteString(h); } return s; }
static inline bool getBool(const Ref& o, int slot) { BYTE b = 0; return o && SUCCEEDED(call(o.p, slot, &b)) && b; }
static inline int64_t getTime(const Ref& o, int slot) { int64_t v = 0; return o && SUCCEEDED(call(o.p, slot, &v)) ? v : 0; }
static inline bool finish(const Ref& op) { // IAsyncInfo.Status: 0 suruyor, 1 bitti
    Ref info; if (!op || FAILED(op.p->QueryInterface(IID_AsyncInfo_, (void**)&info.p))) return false;
    for (int i = 0; i < 1000; ++i) { int s = 0; if (FAILED(call(info.p, ASYNCINFO_STATUS, &s))) return false; if (s) return s == 1; Sleep(i < 20 ? 2 : 10); }
    return false;
}
static inline Ref await(const Ref& op) { return finish(op) ? get(op, ASYNC_RESULT) : Ref(); }

