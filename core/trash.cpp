#include "trash.h"
#include <stdio.h>

namespace gl {

const char* pathName(const char* p)
{
    const char* n = p;
    for (; *p; p++) if (*p == '\\' || *p == '/') n = p + 1;
    return n;
}

static void copyStr(char* d, const char* s, int cap)
{
    int i = 0;
    for (; s[i] && i < cap - 1; i++) d[i] = s[i];
    d[i] = 0;
}

void Trash::storedName(const char* orig, char* out)
{
    char pre[16];
    // m_next only grows, also past loaded entries
    for (int i = 0; i < m_e.size(); i++)
    {
        u32 n = (u32)atoi(m_e[i].stored);
        if (n >= m_next) m_next = n + 1;
    }
    int pl = sprintf(pre, "%u_", (unsigned)m_next++);
    const char* name = pathName(orig);
    int nl = (int)strlen(name);
    int room = 63 - pl;
    memcpy(out, pre, pl);
    if (nl <= room) memcpy(out + pl, name, nl + 1);
    else
    {
        // keep the extension: cut the middle of the name
        const char* dot = strrchr(name, '.');
        int el = dot ? (int)strlen(dot) : 0;
        if (el > 10) el = 0;
        int keep = room - el;
        memcpy(out + pl, name, keep);
        memcpy(out + pl + keep, name + nl - el, el);
        out[pl + keep + el] = 0;
    }
}

bool Trash::add(const char* orig, const char* stored, i64 now, u64 size)
{
    TrashEntry e;
    memset(&e, 0, sizeof(e));
    copyStr(e.original, orig, kTrashPathMax);
    copyStr(e.stored, stored, sizeof(e.stored));
    e.deletedAt = now;
    e.size = size;
    return m_e.push(e);
}

int Trash::find(const char* s) const
{
    for (int i = 0; i < m_e.size(); i++) if (!strcmp(m_e[i].stored, s)) return i;
    return -1;
}

int Trash::daysLeft(int i, i64 now) const
{
    i64 left = m_e[i].deletedAt + kTrashKeepSecs - now;
    if (left <= 0) return 0;
    return (int)((left + 86399) / 86400);
}

void Trash::expired(i64 now, Vec<int>& out) const
{
    out.clear();
    for (int i = 0; i < m_e.size(); i++)
        if (now - m_e[i].deletedAt >= kTrashKeepSecs) out.push(i);
}

void Trash::order(Vec<int>& out) const
{
    out.clear();
    for (int i = 0; i < m_e.size(); i++) out.push(i);
    // insertion sort, newest first (the list is small)
    for (int i = 1; i < out.size(); i++)
    {
        int v = out[i], j = i - 1;
        while (j >= 0 && m_e[out[j]].deletedAt < m_e[v].deletedAt) { out[j + 1] = out[j]; j--; }
        out[j + 1] = v;
    }
}

u64 Trash::totalSize() const
{
    u64 t = 0;
    for (int i = 0; i < m_e.size(); i++) t += m_e[i].size;
    return t;
}

// layout: "GTRS" u32 version u32 count, then per entry:
// u16 origLen, orig bytes, u8 storedLen, stored bytes, i64 deletedAt, u64 size; u64 fnv of all before it
int Trash::save(Vec<u8>& out) const
{
    out.clear();
    int need = 12 + 8;
    for (int i = 0; i < m_e.size(); i++) need += 2 + (int)strlen(m_e[i].original) + 1 + (int)strlen(m_e[i].stored) + 16;
    if (!out.resize(need)) return 0;
    u8* p = out.data();
    memcpy(p, "GTRS", 4); wr32le(p + 4, 1); wr32le(p + 8, m_e.size());
    int o = 12;
    for (int i = 0; i < m_e.size(); i++)
    {
        const TrashEntry& e = m_e[i];
        int ol = (int)strlen(e.original), sl = (int)strlen(e.stored);
        wr16le(p + o, ol); o += 2; memcpy(p + o, e.original, ol); o += ol;
        p[o++] = (u8)sl; memcpy(p + o, e.stored, sl); o += sl;
        wr64le(p + o, (u64)e.deletedAt); o += 8;
        wr64le(p + o, e.size); o += 8;
    }
    wr64le(p + o, fnv64(p, o)); o += 8;
    return o;
}

bool Trash::load(const u8* b, int len)
{
    m_e.clear();
    if (!b || len < 20 || memcmp(b, "GTRS", 4) || rd32le(b + 4) != 1) return false;
    if (rd64le(b + len - 8) != fnv64(b, len - 8)) return false;
    u32 n = rd32le(b + 8);
    int o = 12, end = len - 8;
    for (u32 i = 0; i < n; i++)
    {
        TrashEntry e;
        memset(&e, 0, sizeof(e));
        if (o + 2 > end) goto bad;
        { int ol = rd16le(b + o); o += 2;
          if (ol >= kTrashPathMax || o + ol + 1 > end) goto bad;
          memcpy(e.original, b + o, ol); o += ol; }
        { int sl = b[o++];
          if (sl >= (int)sizeof(e.stored) || o + sl + 16 > end) goto bad;
          memcpy(e.stored, b + o, sl); o += sl; }
        e.deletedAt = (i64)rd64le(b + o); o += 8;
        e.size = rd64le(b + o); o += 8;
        if (!e.stored[0] || strchr(e.stored, '\\') || strchr(e.stored, '/') || strstr(e.stored, "..")) goto bad;
        m_e.push(e);
    }
    if (o != end) goto bad;
    return true;
bad:
    m_e.clear();
    return false;
}

}  // namespace gl
