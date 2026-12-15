#include "thumbcache.h"
#include <string.h>

namespace gl {

static const u32 kMagic = 0x58495447;   // "GTIX"
static const u32 kVersion = 1;

ThumbCache::ThumbCache() : m_data(0), m_max(0), m_n(0), m_clock(1), m_dirty(false) {}

void ThumbCache::init(Store* aData, int aMaxSlots)
{
    m_data = aData;
    m_max = aMaxSlots > 0 ? aMaxSlots : 1;
    m_items.clear(); m_n = 0; m_clock = 1; m_dirty = false;
    m_slotUsed.resize(m_max);
    memset(m_slotUsed.data(), 0, m_max);
    rehash();
}

void ThumbCache::rehash()
{
    int cap = 64;
    while (cap < m_n * 2 + 2) cap *= 2;
    m_hash.resize(cap);
    memset(m_hash.data(), 0, cap * sizeof(int));
    for (int i = 0; i < m_n; i++)
    {
        u32 h = (u32)(m_items[i].key ^ (m_items[i].key >> 32)) & (cap - 1);
        while (m_hash[h]) h = (h + 1) & (cap - 1);
        m_hash[h] = i + 1;
    }
}

int ThumbCache::findSlot(u64 aKey) const
{
    int cap = m_hash.size();
    if (!cap) return -1;
    u32 h = (u32)(aKey ^ (aKey >> 32)) & (cap - 1);
    while (m_hash[h])
    {
        int i = m_hash[h] - 1;
        if (m_items[i].key == aKey) return i;
        h = (h + 1) & (cap - 1);
    }
    return -1;
}

bool ThumbCache::get(u64 aKey, u16* aOut)
{
    int i = findSlot(aKey);
    if (i < 0 || !m_data) return false;
    if (!m_data->read((u64)m_items[i].slot * kThumbBytes, aOut, kThumbBytes)) return false;
    m_items[i].used = m_clock++;
    return true;
}

bool ThumbCache::put(u64 aKey, const u16* aPx)
{
    if (!m_data) return false;
    int i = findSlot(aKey);
    if (i < 0)
    {
        int slot = -1;
        if (m_n < m_max)
        {
            for (int s = 0; s < m_max; s++) if (!m_slotUsed[s]) { slot = s; break; }
            ThumbSlot t; t.key = aKey; t.slot = (u32)slot; t.used = 0;
            if (!m_items.push(t)) return false;
            m_n++;
            i = m_n - 1;
            m_slotUsed[slot] = 1;
            if (m_n * 2 + 2 > m_hash.size()) rehash();
            else
            {
                int cap = m_hash.size();
                u32 h = (u32)(aKey ^ (aKey >> 32)) & (cap - 1);
                while (m_hash[h]) h = (h + 1) & (cap - 1);
                m_hash[h] = i + 1;
            }
        }
        else
        {
            // reuse the least recently used record
            int lru = 0;
            for (int k = 1; k < m_n; k++) if (m_items[k].used < m_items[lru].used) lru = k;
            m_items[lru].key = aKey;
            i = lru;
            rehash();
        }
    }
    m_items[i].used = m_clock++;
    m_dirty = true;
    return m_data->write((u64)m_items[i].slot * kThumbBytes, aPx, kThumbBytes);
}

void ThumbCache::remove(u64 aKey)
{
    int i = findSlot(aKey);
    if (i < 0) return;
    m_slotUsed[m_items[i].slot] = 0;
    m_items.removeAt(i);
    m_n--;
    m_dirty = true;
    rehash();
}

int ThumbCache::indexSize() const { return 16 + m_n * 16 + 8; }

void ThumbCache::saveIndex(u8* b) const
{
    wr32le(b, kMagic); wr32le(b + 4, kVersion); wr32le(b + 8, (u32)m_n); wr32le(b + 12, m_clock);
    u8* p = b + 16;
    for (int i = 0; i < m_n; i++, p += 16)
    {
        wr64le(p, m_items[i].key); wr32le(p + 8, m_items[i].slot); wr32le(p + 12, m_items[i].used);
    }
    wr64le(p, fnv64(b, (int)(p - b), 0));
}

bool ThumbCache::loadIndex(const u8* b, int len)
{
    if (len < 24 || rd32le(b) != kMagic || rd32le(b + 4) != kVersion) return false;
    u32 n = rd32le(b + 8);
    if (n > (u32)m_max || len != (int)(16 + n * 16 + 8)) return false;
    if (rd64le(b + len - 8) != fnv64(b, len - 8, 0)) return false;
    m_items.clear(); m_n = 0;
    memset(m_slotUsed.data(), 0, m_max);
    const u8* p = b + 16;
    for (u32 i = 0; i < n; i++, p += 16)
    {
        ThumbSlot t; t.key = rd64le(p); t.slot = rd32le(p + 8); t.used = rd32le(p + 12);
        if (t.slot >= (u32)m_max || m_slotUsed[t.slot]) continue;    // corrupt entry: drop
        m_slotUsed[t.slot] = 1;
        m_items.push(t); m_n++;
    }
    m_clock = rd32le(b + 12);
    rehash();
    m_dirty = false;
    return true;
}

void makeThumb(const u32* px, int w, int h, int stride, u16* out)
{
    int side = w < h ? w : h;
    if (side <= 0) { memset(out, 0, kThumbBytes); return; }
    int ox = (w - side) / 2, oy = (h - side) / 2;
    for (int ty = 0; ty < kThumbSide; ty++)
    {
        int y0 = oy + ty * side / kThumbSide, y1 = oy + (ty + 1) * side / kThumbSide;
        if (y1 <= y0) y1 = y0 + 1;
        for (int tx = 0; tx < kThumbSide; tx++)
        {
            int x0 = ox + tx * side / kThumbSide, x1 = ox + (tx + 1) * side / kThumbSide;
            if (x1 <= x0) x1 = x0 + 1;
            u32 r = 0, g = 0, b = 0, n = 0;
            for (int y = y0; y < y1; y++)
            {
                const u32* row = px + y * stride;
                for (int x = x0; x < x1; x++) { u32 c = row[x]; r += (c >> 16) & 255; g += (c >> 8) & 255; b += c & 255; n++; }
            }
            out[ty * kThumbSide + tx] = to565(((r / n) << 16) | ((g / n) << 8) | (b / n));
        }
    }
}

}  // namespace gl
