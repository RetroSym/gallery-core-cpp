// mp4info: see mp4info.h
#include "mp4info.h"

namespace gl {

void clearMp4Info(Mp4Info& o) { memset(&o, 0, sizeof(o)); }

namespace {
struct Box { u32 type; u32 head; u64 size; };   // size includes the header

bool boxAt(const u8* p, u32 aLen, u32 aOff, Box& b)
{
    if (aOff + 8 > aLen) return false;
    u32 sz = rd32be(p + aOff);
    b.type = rd32be(p + aOff + 4);
    b.head = 8;
    if (sz == 1)
    {
        if (aOff + 16 > aLen) return false;
        b.size = rd64be(p + aOff + 8);
        b.head = 16;
    }
    else if (sz == 0) b.size = aLen - aOff;
    else b.size = sz;
    if (b.size < b.head || b.size > (u64)(aLen - aOff)) return false;
    return true;
}

#define FCC(a, b, c, d) (((u32)(a) << 24) | ((u32)(b) << 16) | ((u32)(c) << 8) | (u32)(d))

void fcc(u32 v, char* out) { out[0] = (char)(v >> 24); out[1] = (char)(v >> 16); out[2] = (char)(v >> 8); out[3] = (char)v; out[4] = 0; }

// first child box of type aType inside [aOff, aEnd); returns its offset or 0
u32 child(const u8* p, u32 aOff, u32 aEnd, u32 aType, Box& out)
{
    while (aOff + 8 <= aEnd)
    {
        Box b;
        if (!boxAt(p, aEnd, aOff, b)) return 0;
        if (b.type == aType) { out = b; return aOff; }
        aOff += (u32)b.size;
    }
    return 0;
}

struct Track { u32 handler; int w, h, rot; u32 codec; u32 timescale; u64 duration; u32 samples; };

void parseTrak(const u8* p, u32 off, u32 end, Track& t)
{
    memset(&t, 0, sizeof(t));
    Box b;
    u32 o = child(p, off, end, FCC('t','k','h','d'), b);
    if (o)
    {
        const u8* d = p + o + b.head;
        u32 dl = (u32)b.size - b.head;
        int v = d[0];
        u32 mOff = v == 1 ? 52 : 40;           // matrix
        u32 whOff = v == 1 ? 88 : 76;          // width, height (16.16)
        if (dl >= whOff + 8)
        {
            t.w = (int)(rd32be(d + whOff) >> 16);
            t.h = (int)(rd32be(d + whOff + 4) >> 16);
            i32 a = (i32)rd32be(d + mOff);
            i32 bb = (i32)rd32be(d + mOff + 4);
            // a = cos, b = sin (16.16)
            if (a == 0 && bb == 0x10000) t.rot = 90;
            else if (a == 0 && bb == -0x10000) t.rot = 270;
            else if (a == -0x10000 && bb == 0) t.rot = 180;
        }
    }
    u32 mdia = child(p, off, end, FCC('m','d','i','a'), b);
    if (!mdia) return;
    u32 mEnd = mdia + (u32)b.size, mOff = mdia + b.head;
    Box hb;
    o = child(p, mOff, mEnd, FCC('m','d','h','d'), hb);
    if (o)
    {
        const u8* d = p + o + hb.head;
        u32 dl = (u32)hb.size - hb.head;
        if (d[0] == 1 && dl >= 32) { t.timescale = rd32be(d + 20); t.duration = rd64be(d + 24); }
        else if (dl >= 20) { t.timescale = rd32be(d + 12); t.duration = rd32be(d + 16); }
    }
    o = child(p, mOff, mEnd, FCC('h','d','l','r'), hb);
    if (o && hb.size >= hb.head + 12) t.handler = rd32be(p + o + hb.head + 8);
    Box mb;
    u32 minf = child(p, mOff, mEnd, FCC('m','i','n','f'), mb);
    if (!minf) return;
    Box sb;
    u32 stbl = child(p, minf + mb.head, minf + (u32)mb.size, FCC('s','t','b','l'), sb);
    if (!stbl) return;
    u32 sEnd = stbl + (u32)sb.size, sOff = stbl + sb.head;
    Box db;
    o = child(p, sOff, sEnd, FCC('s','t','s','d'), db);
    if (o && db.size >= db.head + 16) t.codec = rd32be(p + o + db.head + 12);
    o = child(p, sOff, sEnd, FCC('s','t','s','z'), db);
    if (o && db.size >= db.head + 12) t.samples = rd32be(p + o + db.head + 8);
}
} // namespace

bool parseMoov(const u8* p, u32 aLen, Mp4Info& o)
{
    Box b;
    u32 mv = child(p, 0, aLen, FCC('m','v','h','d'), b);
    if (mv)
    {
        const u8* d = p + mv + b.head;
        u32 dl = (u32)b.size - b.head;
        u32 ts = 0;
        u64 dur = 0;
        if (d[0] == 1 && dl >= 32) { o.created = rd64be(d + 4); ts = rd32be(d + 20); dur = rd64be(d + 24); }
        else if (dl >= 20) { o.created = rd32be(d + 4); ts = rd32be(d + 12); dur = rd32be(d + 16); }
        if (ts) o.durationMs = (u32)(dur * 1000 / ts);
    }
    u32 off = 0;
    bool any = mv != 0;
    while (off + 8 <= aLen)
    {
        if (!boxAt(p, aLen, off, b)) break;
        if (b.type == FCC('t','r','a','k'))
        {
            Track t;
            parseTrak(p, off + b.head, off + (u32)b.size, t);
            if (t.handler == FCC('v','i','d','e') && !o.video[0])
            {
                fcc(t.codec ? t.codec : FCC('?','?','?','?'), o.video);
                o.width = t.w; o.height = t.h; o.rotation = t.rot;
                if (t.duration && t.timescale && t.samples)
                    o.fpsX100 = (u32)((u64)t.samples * t.timescale * 100 / t.duration);
                if (!o.durationMs && t.timescale) o.durationMs = (u32)(t.duration * 1000 / t.timescale);
                any = true;
            }
            else if (t.handler == FCC('s','o','u','n') && !o.audio[0])
            {
                fcc(t.codec ? t.codec : FCC('?','?','?','?'), o.audio);
                any = true;
            }
        }
        off += (u32)b.size;
    }
    return any;
}

bool parseMp4(Reader& in, Mp4Info& o, u32 aMaxMoov)
{
    clearMp4Info(o);
    u64 size = in.size();
    u64 off = 0;
    bool sawMdat = false, sawFtyp = false;
    int boxes = 0;
    while (off + 8 <= size && boxes++ < 64)
    {
        u8 h[16];
        if (in.read(off, h, 16) < 8) return false;
        u64 bs = rd32be(h);
        u32 type = rd32be(h + 4);
        u32 head = 8;
        if (bs == 1) { bs = rd64be(h + 8); head = 16; }
        else if (bs == 0) bs = size - off;
        if (bs < head) return false;
        if (boxes == 1)
        {
            // MP4 family files start with ftyp (or, old QuickTime, moov / mdat / wide / free)
            if (type != FCC('f','t','y','p') && type != FCC('m','o','o','v') && type != FCC('m','d','a','t') &&
                type != FCC('w','i','d','e') && type != FCC('f','r','e','e') && type != FCC('s','k','i','p'))
                return false;
        }
        if (type == FCC('f','t','y','p')) sawFtyp = true;
        if (type == FCC('m','d','a','t')) sawMdat = true;
        if (type == FCC('m','o','o','v'))
        {
            u64 len = bs - head;
            if (len > aMaxMoov || off + bs > size) return false;
            u8* buf = (u8*)malloc((size_t)len + 1);
            if (!buf) return false;
            bool ok = in.read(off + head, buf, (int)len) == (int)len && parseMoov(buf, (u32)len, o);
            free(buf);
            o.fastStart = !sawMdat;
            return ok;
        }
        off += bs;
    }
    (void)sawFtyp;
    return false;
}
} // namespace gl
