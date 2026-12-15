#include "check.h"
#include "../core/thumbcache.h"
#include <stdlib.h>
#include <string.h>
using namespace gl;

class MemStore : public Store
{
public:
    MemStore() : fail(false) {}
    Vec<u8> b;
    bool fail;
    bool read(u64 off, void* buf, int len)
    {
        if (fail || off + len > (u64)b.size()) return false;
        memcpy(buf, b.data() + off, len); return true;
    }
    bool write(u64 off, const void* buf, int len)
    {
        if (fail) return false;
        if (off + len > (u64)b.size())
        {
            int old = b.size();
            b.resize((int)(off + len));
            memset(b.data() + old, 0, b.size() - old);
        }
        memcpy(b.data() + off, buf, len); return true;
    }
    u64 size() { return b.size(); }
};

static void fill(u16* t, u16 v) { for (int i = 0; i < kThumbSide * kThumbSide; i++) t[i] = v; }

int main()
{
    static u16 a[kThumbSide * kThumbSide], b[kThumbSide * kThumbSide];
    MemStore st;
    ThumbCache c;
    c.init(&st, 3);
    CHECK(!c.has(1));
    fill(a, 0x1111); CHECK(c.put(1, a));
    fill(a, 0x2222); CHECK(c.put(2, a));
    fill(a, 0x3333); CHECK(c.put(3, a));
    CHECK_INT(c.count(), 3);
    CHECK(c.get(1, b)); CHECK_INT(b[0], 0x1111); CHECK_INT(b[kThumbSide * kThumbSide - 1], 0x1111);
    CHECK(c.get(3, b)); CHECK_INT(b[5], 0x3333);
    // full: key 2 is least recently used and is replaced
    fill(a, 0x4444); CHECK(c.put(4, a));
    CHECK_INT(c.count(), 3);
    CHECK(!c.has(2)); CHECK(c.has(1)); CHECK(c.has(4));
    CHECK(c.get(4, b)); CHECK_INT(b[0], 0x4444);
    CHECK(c.get(1, b)); CHECK_INT(b[0], 0x1111);
    CHECK_INT((int)st.size(), 3 * kThumbBytes);
    // overwrite the same key in place
    fill(a, 0x5555); CHECK(c.put(1, a));
    CHECK(c.get(1, b)); CHECK_INT(b[0], 0x5555);
    CHECK_INT(c.count(), 3);
    // index round trip
    CHECK(c.dirty());
    Vec<u8> idx; idx.resize(c.indexSize());
    c.saveIndex(idx.data());
    ThumbCache d; d.init(&st, 3);
    CHECK(d.loadIndex(idx.data(), idx.size()));
    CHECK_INT(d.count(), 3);
    CHECK(d.get(4, b)); CHECK_INT(b[0], 0x4444);
    CHECK(d.get(1, b)); CHECK_INT(b[0], 0x5555);
    // corrupt or foreign index is refused
    idx[20] ^= 1;
    ThumbCache e; e.init(&st, 3);
    CHECK(!e.loadIndex(idx.data(), idx.size()));
    CHECK(!e.loadIndex(idx.data(), 10));
    // a smaller cap than the saved index is refused (the caller starts empty)
    idx[20] ^= 1;
    ThumbCache s2; s2.init(&st, 2);
    CHECK(!s2.loadIndex(idx.data(), idx.size()));
    // remove frees the slot for reuse
    d.remove(4);
    CHECK(!d.has(4)); CHECK_INT(d.count(), 2);
    fill(a, 0x6666); CHECK(d.put(9, a));
    CHECK_INT((int)st.size(), 3 * kThumbBytes);
    CHECK(d.get(9, b)); CHECK_INT(b[0], 0x6666);
    // read errors don't crash
    st.fail = true;
    CHECK(!d.get(9, b));
    st.fail = false;
    // many keys: hash grows
    MemStore big; ThumbCache m; m.init(&big, 500);
    for (u64 k = 0; k < 400; k++) { fill(a, (u16)k); m.put(k * 0x9E3779B97F4A7C15ull, a); }
    bool ok = true;
    for (u64 k = 0; k < 400; k++) { if (!m.get(k * 0x9E3779B97F4A7C15ull, b) || b[0] != (u16)k) ok = false; }
    CHECK(ok);

    // 565 round trip keeps the colour close
    u32 col = 0x00C08040;
    u32 back = from565(to565(col));
    CHECK(abs((int)((back >> 16) & 255) - 0xC0) <= 8);
    CHECK(abs((int)((back >> 8) & 255) - 0x80) <= 4);
    CHECK_INT(from565(to565(0xFFFFFF)), 0xFFFFFF);
    CHECK_INT(from565(0), 0);
    // makeThumb: a wide picture is centre-cropped; left/right thirds are cut
    {
        int w = 300, h = 100;
        u32* px = (u32*)malloc(w * h * 4);
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) px[y * w + x] = x < 100 ? 0xFF0000 : (x < 200 ? 0x00FF00 : 0x0000FF);
        makeThumb(px, w, h, w, a);
        CHECK_INT(a[0], to565(0x00FF00));
        CHECK_INT(a[kThumbSide * kThumbSide - 1], to565(0x00FF00));
        // tiny picture (smaller than the thumb) is enlarged
        makeThumb(px + 150, 10, 10, w, a);
        CHECK_INT(a[0], to565(0x00FF00));
        free(px);
    }
    TEST_DONE("thumbcache");
}
