#include "check.h"
#include "../core/exiftags.h"
using namespace gl;

static const ExifTag* find(const Vec<ExifTag>& v, int ifd, const char* name)
{
    for (int i = 0; i < v.size(); i++) if (v[i].ifd == ifd && !strcmp(v[i].name, name)) return &v[i];
    return 0;
}

#define VAL(ifd, name, want) do { const ExifTag* _t = find(tags, ifd, name); CHECK(_t != 0); \
    if (_t) CHECK_STR(_t->value, want); } while (0)

int main()
{
    unsigned int len = 0;
    unsigned char* b = readFile("data/jpeg/nokia_exif.jpg", &len);
    CHECK(b != 0);
    if (!b) TEST_DONE("exiftags");
    u32 off = 0, tl = 0, need = 0;
    CHECK(findExifBlock(b, len, off, tl, &need));
    CHECK(off > 10 && tl > 30000);
    // too few bytes: tells how many are needed
    u32 o2, l2;
    CHECK(!findExifBlock(b, 200, o2, l2, &need));
    CHECK(need >= off + tl && need <= len);

    Vec<ExifTag> tags;
    int n = listExifTags(b + off, tl, tags);
    CHECK(n > 20);

    VAL(kIfdMain, "Make", "Nokia");
    VAL(kIfdMain, "Model", "808 PureView");
    VAL(kIfdMain, "Orientation", "Rotated 90 right");
    VAL(kIfdMain, "DateTime", "2026:12:14 21:30:05");
    VAL(kIfdExifSub, "DateTimeOriginal", "2026:12:14 21:30:00");
    VAL(kIfdExifSub, "ExposureTime", "1/60 s");
    VAL(kIfdExifSub, "FNumber", "f/2.4");
    VAL(kIfdExifSub, "ISOSpeedRatings", "100");
    VAL(kIfdExifSub, "FocalLength", "8.02 mm");
    VAL(kIfdExifSub, "Flash", "Did not fire, forced off");
    VAL(kIfdExifSub, "PixelXDimension", "7152");
    VAL(kIfdExifSub, "PixelYDimension", "5368");
    VAL(kIfdExifSub, "MakerNote", "30000 bytes of the camera maker's own data");
    VAL(kIfdGpsSub, "GPSLatitudeRef", "North");
    VAL(kIfdGpsSub, "GPSLatitude", "17 deg 23' 24.00\" N (17.39)");
    VAL(kIfdGpsSub, "GPSLongitude", "78 deg 29' 0.00\" E (78.483333)");
    const ExifTag* jt = find(tags, kIfdThumb, "JPEGInterchangeFormatLength");
    CHECK(jt != 0);

    // names, titles
    CHECK_STR(exifTagName(kIfdExifSub, 0x829A), "ExposureTime");
    CHECK(exifTagName(kIfdExifSub, 0x1234) == 0);
    CHECK_STR(exifIfdTitle(kIfdGpsSub), "GPS");

    // not a JPEG / no EXIF
    free(b);
    b = readFile("data/jpeg/plain_progressive.jpg", &len);
    CHECK(b && !findExifBlock(b, len, off, tl, &need));
    free(b);
    CHECK_INT(listExifTags((const u8*)"XXXXXXXXXXXX", 12, tags), 0);

    // a hand-made little-endian block with odd values: unknown tag, signed bias, enums, bad pointer
    u8 t[256];
    memset(t, 0, sizeof(t));
    memcpy(t, "II", 2); wr16le(t + 2, 42); wr32le(t + 4, 8);
    // IFD0 at 8: 3 entries
    u8* e = t + 8;
    wr16le(e, 3); e += 2;
    wr16le(e, 0x0128); wr16le(e + 2, 3); wr32le(e + 4, 1); wr16le(e + 8, 2); e += 12;       // inches
    wr16le(e, 0xBEEF); wr16le(e + 2, 4); wr32le(e + 4, 1); wr32le(e + 8, 77); e += 12;      // unknown
    wr16le(e, 0x8769); wr16le(e + 2, 4); wr32le(e + 4, 1); wr32le(e + 8, 60); e += 12;      // exif ifd
    wr32le(e, 0);
    // Exif IFD at 60: bias -0.7 EV (srational at 120), metering pattern, bogus pointer, apex shutter 1/250
    e = t + 60;
    wr16le(e, 5); e += 2;
    wr16le(e, 0x9000); wr16le(e + 2, 7); wr32le(e + 4, 4); memcpy(e + 8, "0230", 4); e += 12;
    wr16le(e, 0x9204); wr16le(e + 2, 10); wr32le(e + 4, 1); wr32le(e + 8, 200); e += 12;
    wr16le(e, 0x9207); wr16le(e + 2, 3); wr32le(e + 4, 1); wr16le(e + 8, 5); e += 12;
    wr16le(e, 0x010F); wr16le(e + 2, 2); wr32le(e + 4, 50); wr32le(e + 8, 5000); e += 12;
    wr16le(e, 0x9201); wr16le(e + 2, 10); wr32le(e + 4, 1); wr32le(e + 8, 208); e += 12;
    wr32le(e, 0);
    wr32le(t + 200, (u32)-7); wr32le(t + 204, 10);
    wr32le(t + 208, 797); wr32le(t + 212, 100);    // Tv 7.97 -> 1/250
    n = listExifTags(t, sizeof(t), tags);
    CHECK_INT(n, 8);
    VAL(kIfdMain, "ResolutionUnit", "Inches");
    VAL(kIfdMain, "Tag 0xBEEF", "77");
    VAL(kIfdExifSub, "ExposureBiasValue", "-0.7 EV");
    VAL(kIfdExifSub, "MeteringMode", "Pattern");
    VAL(kIfdExifSub, "ExifVersion", "2.3");
    VAL(kIfdExifSub, "Tag 0x010F", "(points outside the EXIF block)");
    const ExifTag* sv = find(tags, kIfdExifSub, "ShutterSpeedValue");
    CHECK(sv != 0);
    if (sv) CHECK(!strcmp(sv->value, "1/251 s") || !strcmp(sv->value, "1/250 s"));

    // a loop of IFD pointers doesn't hang; truncated blocks never read past the end
    wr32le(t + 8 + 2 + 36, 8);           // IFD0 next -> itself
    n = listExifTags(t, sizeof(t), tags);
    CHECK_INT(n, 8);
    for (u32 cut = 0; cut < 140; cut += 7) listExifTags(t, cut, tags);
    TEST_DONE("exiftags");
}
