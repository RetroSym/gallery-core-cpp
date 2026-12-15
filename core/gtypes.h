// gtypes: fixed-size integer types and tiny helpers for the portable core.
// Plain C++98: builds with host g++ (tests) and the old GCCE of the S60 3.2 SDK.
// No STL, no exceptions, no Symbian headers anywhere in core/.
#ifndef GL_GTYPES_H
#define GL_GTYPES_H
#include <stddef.h>
#include <string.h>
#include <stdlib.h>

namespace gl {
typedef unsigned char u8;
typedef signed char i8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef signed int i32;
typedef long long i64;
typedef unsigned long long u64;

inline u16 rd16be(const u8* p) { return (u16)((p[0] << 8) | p[1]); }
inline u32 rd32be(const u8* p) { return ((u32)p[0] << 24) | ((u32)p[1] << 16) | ((u32)p[2] << 8) | p[3]; }
inline u16 rd16le(const u8* p) { return (u16)(p[0] | (p[1] << 8)); }
inline u32 rd32le(const u8* p) { return p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24); }
inline u64 rd64be(const u8* p) { return ((u64)rd32be(p) << 32) | rd32be(p + 4); }
inline void wr16le(u8* p, u32 v) { p[0] = (u8)v; p[1] = (u8)(v >> 8); }
inline void wr32le(u8* p, u32 v) { p[0] = (u8)v; p[1] = (u8)(v >> 8); p[2] = (u8)(v >> 16); p[3] = (u8)(v >> 24); }
inline void wr64le(u8* p, u64 v) { wr32le(p, (u32)v); wr32le(p + 4, (u32)(v >> 32)); }
inline u64 rd64le(const u8* p) { return (u64)rd32le(p) | ((u64)rd32le(p + 4) << 32); }

// random access to a file (host: FILE*, phone: RFile). Returns bytes read (0 at the end, <0 error).
class Reader
{
public:
    virtual ~Reader() {}
    virtual int read(u64 aOff, u8* aBuf, int aLen) = 0;
    virtual u64 size() = 0;
};

// 64-bit FNV-1a
inline u64 fnv64(const void* aData, size_t aLen, u64 aSeed = 0xcbf29ce484222325ULL)
{
    const u8* p = (const u8*)aData;
    u64 h = aSeed;
    for (size_t i = 0; i < aLen; i++) { h ^= p[i]; h *= 0x100000001b3ULL; }
    return h;
}

// growable array of plain old data (memcpy-able) values
template <class T> class Vec
{
public:
    Vec() : m_p(0), m_n(0), m_cap(0) {}
    ~Vec() { free_(); }
    int size() const { return m_n; }
    T& operator[](int i) { return m_p[i]; }
    const T& operator[](int i) const { return m_p[i]; }
    T* data() { return m_p; }
    const T* data() const { return m_p; }
    bool reserve(int aCap)
    {
        if (aCap <= m_cap) return true;
        T* p = (T*)malloc(sizeof(T) * aCap);
        if (!p) return false;
        if (m_n) memcpy(p, m_p, sizeof(T) * m_n);
        free(m_p);
        m_p = p;
        m_cap = aCap;
        return true;
    }
    bool push(const T& v)
    {
        if (m_n == m_cap && !reserve(m_cap ? m_cap * 2 : 16)) return false;
        m_p[m_n++] = v;
        return true;
    }
    bool resize(int n) { if (!reserve(n)) return false; m_n = n; return true; }
    void clear() { m_n = 0; }
    void reset() { free_(); }
    void removeAt(int i) { if (i < 0 || i >= m_n) return; memmove(m_p + i, m_p + i + 1, sizeof(T) * (m_n - i - 1)); m_n--; }
    void swap(Vec& o)
    {
        T* p = m_p; int n = m_n; int c = m_cap;
        m_p = o.m_p; m_n = o.m_n; m_cap = o.m_cap;
        o.m_p = p; o.m_n = n; o.m_cap = c;
    }
private:
    Vec(const Vec&);
    Vec& operator=(const Vec&);
    void free_() { free(m_p); m_p = 0; m_n = 0; m_cap = 0; }
    T* m_p;
    int m_n;
    int m_cap;
};
} // namespace gl
#endif
