// exif: see exif.h
#include "exif.h"

namespace gl {

void clearJpegInfo(JpegInfo& o)
{
    memset(&o, 0, sizeof(o));
    o.orientation = 1;
    o.flash = -1;
}

namespace {
struct Tiff
{
    const u8* p;
    u32 len;
    bool le;
    u16 r16(u32 off) const { return le ? rd16le(p + off) : rd16be(p + off); }
    u32 r32(u32 off) const { return le ? rd32le(p + off) : rd32be(p + off); }
};

int typeSize(int aType)
{
    switch (aType)
    {
    case 1: case 2: case 6: case 7: return 1;
    case 3: case 8: return 2;
    case 4: case 9: case 11: return 4;
    case 5: case 10: case 12: return 8;
    default: return 0;
    }
}

// value offset of entry e (inline when it fits in 4 bytes); 0 = out of range
u32 valueOff(const Tiff& t, u32 e, int aType, u32 aCount)
{
    int ts = typeSize(aType);
    if (!ts || aCount > 0x10000) return 0;
    u32 bytes = (u32)ts * aCount;
    u32 off = bytes <= 4 ? e + 8 : t.r32(e + 8);
    if (off < 8 || off > t.len || bytes > t.len - off) return 0;
    return off;
}

u32 uintVal(const Tiff& t, u32 e, int aType, u32 aCount)
{
    u32 off = valueOff(t, e, aType, aCount);
    if (!off) return 0;
    if (aType == 3) return t.r16(off);
    if (aType == 4) return t.r32(off);
    if (aType == 1) return t.p[off];
    return 0;
}

void copyAscii(const Tiff& t, u32 e, int aType, u32 aCount, char* aOut, int aMax)
{
    aOut[0] = 0;
    if (aType != 2) return;
    u32 off = valueOff(t, e, aType, aCount);
    if (!off) return;
    int n = 0;
    for (u32 i = 0; i < aCount && n < aMax - 1; i++)
    {
        char c = (char)t.p[off + i];
        if (!c) break;
        if ((unsigned char)c < 32 || (unsigned char)c > 126) c = '?';
        aOut[n++] = c;
    }
    while (n > 0 && aOut[n - 1] == ' ') n--;   // padded with spaces
    aOut[n] = 0;
}

bool rational(const Tiff& t, u32 e, int aType, u32 aCount, int aIndex, u32& aNum, u32& aDen)
{
    if ((aType != 5 && aType != 10) || (u32)aIndex >= aCount) return false;
    u32 off = valueOff(t, e, aType, aCount);
    if (!off) return false;
    aNum = t.r32(off + 8 * aIndex);
    aDen = t.r32(off + 8 * aIndex + 4);
    return true;
}

// d/m/s rationals -> degrees * 1e6
bool gpsCoord(const Tiff& t, u32 e, int aType, u32 aCount, int& aOut)
{
    double v = 0, scale = 1;
    for (int i = 0; i < 3; i++)
    {
        u32 n = 0, d = 0;
        if (!rational(t, e, aType, aCount, i, n, d)) return false;
        if (d) v += (double)n / (double)d / scale;
        scale *= 60;
    }
    aOut = (int)(v * 1000000.0 + 0.5);
    return true;
}

enum { kIfd0 = 0, kIfdExif, kIfdGps, kIfd1 };

// walks one IFD; returns the next IFD offset (IFD0 -> IFD1), 0 = none
u32 walkIfd(const Tiff& t, u32 aOff, int aKind, u32 aBase, JpegInfo& o, u32& aExifIfd, u32& aGpsIfd)
{
    if (aOff < 8 || aOff + 2 > t.len) return 0;
    u32 n = t.r16(aOff);
    if (n > 512 || aOff + 2 + n * 12 + 4 > t.len) return 0;
    char latRef = 0, lonRef = 0;
    int lat = 0, lon = 0;
    bool haveLat = false, haveLon = false;
    u32 thumbOff = 0, thumbLen = 0;
    char dt[20] = "";
    for (u32 i = 0; i < n; i++)
    {
        u32 e = aOff + 2 + i * 12;
        u16 tag = t.r16(e);
        int type = t.r16(e + 2);
        u32 count = t.r32(e + 4);
        switch (aKind)
        {
        case kIfd0:
            if (tag == 0x010F) copyAscii(t, e, type, count, o.make, sizeof(o.make));
            else if (tag == 0x0110) copyAscii(t, e, type, count, o.model, sizeof(o.model));
            else if (tag == 0x0112) { u32 v = uintVal(t, e, type, count); if (v >= 1 && v <= 8) o.orientation = (int)v; }
            else if (tag == 0x0132) copyAscii(t, e, type, count, dt, sizeof(dt));
            else if (tag == 0x8769) aExifIfd = uintVal(t, e, type, count);
            else if (tag == 0x8825) aGpsIfd = uintVal(t, e, type, count);
            break;
        case kIfdExif:
            if (tag == 0x829A) rational(t, e, type, count, 0, o.expNum, o.expDen);
            else if (tag == 0x829D) rational(t, e, type, count, 0, o.fNum, o.fDen);
            else if (tag == 0x920A) rational(t, e, type, count, 0, o.focNum, o.focDen);
            else if (tag == 0x8827) o.iso = (int)uintVal(t, e, type, count);
            else if (tag == 0x9209) o.flash = (int)uintVal(t, e, type, count);
            else if (tag == 0x9003) copyAscii(t, e, type, count, o.date, sizeof(o.date));
            else if (tag == 0xA002) o.exifWidth = (int)uintVal(t, e, type, count);
            else if (tag == 0xA003) o.exifHeight = (int)uintVal(t, e, type, count);
            break;
        case kIfdGps:
            if (tag == 1 && type == 2) { u32 off = valueOff(t, e, type, count); if (off) latRef = (char)t.p[off]; }
            else if (tag == 2) haveLat = gpsCoord(t, e, type, count, lat);
            else if (tag == 3 && type == 2) { u32 off = valueOff(t, e, type, count); if (off) lonRef = (char)t.p[off]; }
            else if (tag == 4) haveLon = gpsCoord(t, e, type, count, lon);
            break;
        case kIfd1:
            if (tag == 0x0201) thumbOff = uintVal(t, e, type, count);
            else if (tag == 0x0202) thumbLen = uintVal(t, e, type, count);
            break;
        }
    }
    if (aKind == kIfd0 && dt[0] && !o.date[0]) memcpy(o.date, dt, sizeof(dt));
    if (aKind == kIfdGps && haveLat && haveLon && (lat || lon))
    {
        o.hasGps = true;
        o.latE6 = latRef == 'S' ? -lat : lat;
        o.lonE6 = lonRef == 'W' ? -lon : lon;
    }
    // the preview may lie past the bytes we have (we only know its place): check the TIFF size only
    if (aKind == kIfd1 && thumbOff && thumbLen && thumbLen < 0x100000)
    {
        o.thumbOffset = aBase + thumbOff;
        o.thumbLength = thumbLen;
    }
    return t.r32(aOff + 2 + n * 12);
}
} // namespace

bool parseExif(const u8* aTiff, u32 aLen, u32 aBase, JpegInfo& o)
{
    if (aLen < 8) return false;
    Tiff t;
    t.p = aTiff;
    t.len = aLen;
    if (aTiff[0] == 'I' && aTiff[1] == 'I') t.le = true;
    else if (aTiff[0] == 'M' && aTiff[1] == 'M') t.le = false;
    else return false;
    if (t.r16(2) != 42) return false;
    u32 exifIfd = 0, gpsIfd = 0, dummy1 = 0, dummy2 = 0;
    u32 ifd1 = walkIfd(t, t.r32(4), kIfd0, aBase, o, exifIfd, gpsIfd);
    if (exifIfd) walkIfd(t, exifIfd, kIfdExif, aBase, o, dummy1, dummy2);
    if (gpsIfd) walkIfd(t, gpsIfd, kIfdGps, aBase, o, dummy1, dummy2);
    if (ifd1 && ifd1 != t.r32(4)) walkIfd(t, ifd1, kIfd1, aBase, o, dummy1, dummy2);
    // IFD0 DateTime is written first, DateTimeOriginal (Exif IFD) then overwrites it
    return true;
}

int parseJpeg(const u8* b, u32 aLen, JpegInfo& o, u32* aNeeded)
{
    if (aNeeded) *aNeeded = 0;
    if (aLen < 4 || b[0] != 0xFF || b[1] != 0xD8) return kJpegNotJpeg;
    u32 pos = 2;
    bool exifDone = false;
    for (;;)
    {
        // skip fill bytes
        while (pos < aLen && b[pos] == 0xFF && pos + 1 < aLen && b[pos + 1] == 0xFF) pos++;
        if (pos + 4 > aLen) { if (aNeeded) *aNeeded = pos + 4096; return kJpegNeedMore; }
        if (b[pos] != 0xFF) return o.width ? kJpegOk : kJpegNotJpeg;   // lost sync
        u8 m = b[pos + 1];
        if (m == 0xD9 || m == 0xDA) return kJpegOk;      // end / start of scan: no SOF after this
        if (m == 0x01 || (m >= 0xD0 && m <= 0xD7)) { pos += 2; continue; }
        u32 segLen = rd16be(b + pos + 2);
        if (segLen < 2) return kJpegOk;
        u32 segEnd = pos + 2 + segLen;
        bool isSof = (m >= 0xC0 && m <= 0xCF) && m != 0xC4 && m != 0xC8 && m != 0xCC;
        if (isSof)
        {
            if (pos + 9 > aLen) { if (aNeeded) *aNeeded = pos + 16; return kJpegNeedMore; }
            o.height = rd16be(b + pos + 5);
            o.width = rd16be(b + pos + 7);
            o.progressive = (m == 0xC2 || m == 0xC6 || m == 0xCA || m == 0xCE);
            return kJpegOk;
        }
        if (m == 0xE1 && !exifDone)
        {
            // EXIF: "Exif\0\0" + TIFF. Needs the whole segment (IFDs may sit anywhere in it).
            if (segEnd > aLen) { if (aNeeded) *aNeeded = segEnd + 1024; return kJpegNeedMore; }
            if (segLen >= 8 && memcmp(b + pos + 4, "Exif\0\0", 6) == 0)
            {
                exifDone = true;
                JpegInfo tmp = o;
                if (parseExif(b + pos + 10, segLen - 8, pos + 10, tmp)) o = tmp;
            }
        }
        pos = segEnd;
    }
}
} // namespace gl
