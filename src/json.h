// Bellek ayirmayan JSON okuyucu: agac kurmaz, metnin ustunde gezer.
// Metin NUL ile bitmeli ve J nesnelerinden uzun yasamali. Bozuk metinde bos J doner.
#pragma once
#include <string>
#include <cstring>
#include <cstdlib>

class J {
    const char* p;
    static const char* ws(const char* c) { while (*c == ' ' || *c == '\n' || *c == '\r' || *c == '\t') ++c; return c; }
    static const char* skipStr(const char* c) { // c, acilis tirnaginda
        for (++c; *c && *c != '"'; ++c) if (*c == '\\' && c[1]) ++c;
        return *c ? c + 1 : c;
    }
    static const char* skip(const char* c) {
        if (*c == '"') return skipStr(c);
        if (*c == '{' || *c == '[') {
            int depth = 0;
            while (*c) {
                if (*c == '"') { c = skipStr(c); continue; }
                if (*c == '{' || *c == '[') ++depth;
                else if ((*c == '}' || *c == ']') && --depth == 0) return c + 1;
                ++c;
            }
            return c;
        }
        while (*c && !strchr(",]} \n\r\t", *c)) ++c;
        return c;
    }
    static int hex4(const char* c) {
        int v = 0;
        for (int i = 0; i < 4; ++i) {
            char h = c[i]; int d = h >= '0' && h <= '9' ? h - '0' : (h | 32) >= 'a' && (h | 32) <= 'f' ? (h | 32) - 'a' + 10 : -1;
            if (d < 0) return -1;
            v = v * 16 + d;
        }
        return v;
    }
public:
    J(const char* c = nullptr) : p(c ? ws(c) : nullptr) { if (p && !*p) p = nullptr; }
    explicit operator bool() const { return p && *p != 'n'; } // null da "yok" sayilir
    J operator[](const char* key) const {
        if (!p || *p != '{') return {};
        size_t n = strlen(key);
        for (const char* c = ws(p + 1); *c == '"';) {
            const char* k = c + 1; c = skipStr(c);
            bool hit = size_t(c - k) == n + 1 && !memcmp(k, key, n);
            c = ws(c); if (*c != ':') return {};
            c = ws(c + 1);
            if (hit) return J(c);
            c = ws(skip(c)); if (*c != ',') return {};
            c = ws(c + 1);
        }
        return {};
    }
    J first() const { if (!p || *p != '[') return {}; const char* c = ws(p + 1); return *c == ']' ? J() : J(c); }
    J next() const { if (!p) return {}; const char* c = ws(skip(p)); return *c == ',' ? J(c + 1) : J(); }
    bool at_end() const { return !p; }
    bool isArray() const { return p && *p == '['; }
    bool isObject() const { return p && *p == '{'; }
    bool yes() const { return p && *p == 't'; }
    bool no() const { return p && *p == 'f'; }
    // Sayi ya da "3" gibi yazilmis sayi
    double num(double other = 0) const {
        if (!p) return other;
        const char* c = *p == '"' ? p + 1 : p; char* e; double v = strtod(c, &e);
        return e == c ? other : v;
    }
    std::wstring str() const {
        std::wstring o;
        if (!p) return o;
        if (*p != '"') { if (*p != '{' && *p != '[' && *p != 'n') for (const char* e = skip(p), *c = p; c < e; ++c) o += wchar_t(*c); return o; }
        for (const char* c = p + 1; *c && *c != '"';) {
            unsigned char b = *c;
            if (b == '\\') {
                char x = c[1]; if (!x) break;
                if (x == 'u') { int v = hex4(c + 2); if (v < 0) break; o += wchar_t(v); c += 6; continue; }
                o += x == 'n' ? L'\n' : x == 't' ? L'\t' : wchar_t((unsigned char)x); c += 2; continue;
            }
            unsigned v; int more;
            if (b < 0x80) v = b, more = 0; else if (b >= 0xF0) v = b & 7, more = 3; else if (b >= 0xE0) v = b & 15, more = 2; else v = b & 31, more = 1;
            ++c;
            while (more-- && (*c & 0xC0) == 0x80) v = v << 6 | (*c++ & 63);
            if (v > 0xFFFF) { v -= 0x10000; o += wchar_t(0xD800 + (v >> 10)); o += wchar_t(0xDC00 + (v & 0x3FF)); } else o += wchar_t(v);
        }
        return o;
    }
};
