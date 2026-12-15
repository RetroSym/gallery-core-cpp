// host test of core/exif
#include "check.h"
#include "../core/exif.h"
using namespace gl;

static int parseFile(const char* aPath, JpegInfo& o, unsigned int aLimit, unsigned int* aNeeded)
{
    unsigned int n = 0;
    unsigned char* p = readFile(aPath, &n);
    if (!p) { printf("missing %s\n", aPath); return -1; }
    clearJpegInfo(o);
    int r = parseJpeg(p, aLimit && aLimit < n ? aLimit : n, o, aNeeded);
    free(p);
    return r;
}

int main()
{
    JpegInfo o;
    unsigned int need = 0;
    // Nokia-like file, whole
    CHECK_INT(parseFile("data/jpeg/nokia_exif.jpg", o, 0, &need), kJpegOk);
    CHECK_INT(o.width, 640);
    CHECK_INT(o.height, 480);
    CHECK(!o.progressive);
    CHECK_INT(o.orientation, 6);
    CHECK_STR(o.make, "Nokia");
    CHECK_STR(o.model, "808 PureView");
    CHECK_STR(o.date, "2026:12:14 21:30:00");
    CHECK_INT(o.expNum, 1); CHECK_INT(o.expDen, 60);
    CHECK_INT(o.fNum, 24); CHECK_INT(o.fDen, 10);
    CHECK_INT(o.focNum, 802); CHECK_INT(o.focDen, 100);
    CHECK_INT(o.iso, 100);
    CHECK_INT(o.flash, 16);
    CHECK_INT(o.exifWidth, 7152); CHECK_INT(o.exifHeight, 5368);
    CHECK(o.hasGps);
    CHECK_INT(o.latE6, 17390000);
    CHECK_INT(o.lonE6, 78483333);
    CHECK(o.thumbOffset > 0 && o.thumbLength > 100);
    {
        unsigned int n = 0;
        unsigned char* p = readFile("data/jpeg/nokia_exif.jpg", &n);
        CHECK(p && o.thumbOffset + o.thumbLength <= n);
        // the preview is a JPEG of its own: SOI there, and its SOF says 160x120
        CHECK(p[o.thumbOffset] == 0xFF && p[o.thumbOffset + 1] == 0xD8);
        JpegInfo t;
        clearJpegInfo(t);
        CHECK_INT(parseJpeg(p + o.thumbOffset, o.thumbLength, t, 0), kJpegOk);
        CHECK_INT(t.width, 160);
        CHECK_INT(t.height, 120);
        free(p);
    }
    // only the first 4 KB: the EXIF block is bigger (maker note), ask for more
    CHECK_INT(parseFile("data/jpeg/nokia_exif.jpg", o, 4096, &need), kJpegNeedMore);
    CHECK(need > 30000 && need < 47119 + 2048);
    CHECK_INT(o.width, 0);
    // with what it asked for it is complete
    CHECK_INT(parseFile("data/jpeg/nokia_exif.jpg", o, need, &need), kJpegOk);
    CHECK_INT(o.width, 640);
    CHECK_INT(o.orientation, 6);

    // no EXIF, progressive
    CHECK_INT(parseFile("data/jpeg/plain_progressive.jpg", o, 0, &need), kJpegOk);
    CHECK_INT(o.width, 320);
    CHECK_INT(o.height, 200);
    CHECK(o.progressive);
    CHECK_INT(o.orientation, 1);
    CHECK_INT(o.thumbOffset, 0);
    CHECK_INT(o.flash, -1);
    CHECK(!o.hasGps);
    CHECK_STR(o.date, "");

    // GPS south/west, no thumbnail
    CHECK_INT(parseFile("data/jpeg/intel_nothumb.jpg", o, 0, &need), kJpegOk);
    CHECK_INT(o.orientation, 3);
    CHECK_STR(o.make, "Test");
    CHECK_INT(o.iso, 800);
    CHECK(o.hasGps);
    CHECK_INT(o.latE6, -33866667);
    CHECK_INT(o.lonE6, -70500000);
    CHECK_INT(o.thumbOffset, 0);

    // hand-made little-endian TIFF: IFD0 {Orientation=8, ExifIFD}, Exif {ISO=50}
    {
        unsigned char t[128];
        memset(t, 0, sizeof(t));
        memcpy(t, "II*\0\x08\0\0\0", 8);
        wr16le(t + 8, 2);
        wr16le(t + 10, 0x0112); wr16le(t + 12, 3); wr32le(t + 14, 1); wr16le(t + 18, 8);
        wr16le(t + 22, 0x8769); wr16le(t + 24, 4); wr32le(t + 26, 1); wr32le(t + 30, 40);
        wr32le(t + 34, 0);
        wr16le(t + 40, 1);
        wr16le(t + 42, 0x8827); wr16le(t + 44, 3); wr32le(t + 46, 1); wr16le(t + 50, 50);
        wr32le(t + 54, 0);
        JpegInfo x;
        clearJpegInfo(x);
        CHECK(parseExif(t, sizeof(t), 0, x));
        CHECK_INT(x.orientation, 8);
        CHECK_INT(x.iso, 50);
        CHECK(orientSwapsAxes(x.orientation));
        // garbage offsets must not crash
        wr32le(t + 30, 0xFFFFFF00u);
        wr32le(t + 4, 120);
        clearJpegInfo(x);
        parseExif(t, sizeof(t), 0, x);
        CHECK_INT(x.iso, 0);
    }
    // random garbage after SOI never crashes
    {
        unsigned char g[4096];
        unsigned int seed = 12345;
        for (int round = 0; round < 300; round++)
        {
            for (unsigned int i = 0; i < sizeof(g); i++) { seed = seed * 1103515245u + 12345u; g[i] = (unsigned char)(seed >> 16); }
            g[0] = 0xFF; g[1] = 0xD8; g[2] = 0xFF; g[3] = 0xE1; g[6] = 'E'; g[7] = 'x'; g[8] = 'i'; g[9] = 'f'; g[10] = 0; g[11] = 0;
            g[12] = round & 1 ? 'I' : 'M'; g[13] = g[12]; g[14] = round & 1 ? 42 : 0; g[15] = round & 1 ? 0 : 42;
            JpegInfo x;
            clearJpegInfo(x);
            parseJpeg(g, sizeof(g), x, &need);
        }
        CHECK(true);
    }
    TEST_DONE("exif");
}
