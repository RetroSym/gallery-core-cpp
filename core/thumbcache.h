// On-disk thumbnail cache: fixed-size RGB565 records in one data file plus a
// small index (key -> slot). Reading a thumbnail is one seek and one read,
// so the grid fills at scroll speed. Portable: the phone gives it a Store
// backed by RFile, the tests one backed by memory.
#ifndef GL_THUMBCACHE_H
#define GL_THUMBCACHE_H
#include "gtypes.h"

namespace gl {

enum { kThumbSide = 96, kThumbBytes = kThumbSide * kThumbSide * 2 };

class Store
{
public:
    virtual ~Store() {}
    virtual bool read(u64 off, void* buf, int len) = 0;
    virtual bool write(u64 off, const void* buf, int len) = 0;
    virtual u64 size() = 0;
};

struct ThumbSlot { u64 key; u32 slot; u32 used; };

class ThumbCache
{
public:
    ThumbCache();
    // aMaxSlots caps the data file (oldest-used records are reused)
    void init(Store* aData, int aMaxSlots);
    // index file contents (saved by the caller with saveIndex)
    bool loadIndex(const u8* buf, int len);
    int  indexSize() const;
    void saveIndex(u8* buf) const;

    bool has(u64 aKey) const { return findSlot(aKey) >= 0; }
    // copies kThumbBytes into aOut; false when missing or unreadable
    bool get(u64 aKey, u16* aOut);
    bool put(u64 aKey, const u16* aPx);
    void remove(u64 aKey);
    int  count() const { return m_n; }
    bool dirty() const { return m_dirty; }
    void clearDirty() { m_dirty = false; }

private:
    int findSlot(u64 aKey) const;     // index into m_items
    void rehash();
    Vec<ThumbSlot> m_items;           // compact list
    Vec<int> m_hash;                  // open addressing, item+1, 0 empty
    Vec<u8>  m_slotUsed;              // which data slots are taken
    Store* m_data;
    int m_max, m_n;
    u32 m_clock;
    bool m_dirty;
};

// RGB565 helpers for making thumbnails from decoded 0x00RRGGBB pixels
inline u16 to565(u32 c) { return (u16)(((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x001F)); }
inline u32 from565(u16 c)
{
    u32 r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;
    return ((r << 3 | r >> 2) << 16) | ((g << 2 | g >> 4) << 8) | (b << 3 | b >> 2);
}
// centre-crop a w*h picture (stride in pixels) to a square and scale it to
// kThumbSide x kThumbSide in 565, averaging boxes so 1/8 decodes look clean
void makeThumb(const u32* px, int w, int h, int stride, u16* out);

}  // namespace gl
#endif
