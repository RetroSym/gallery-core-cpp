// host test of core/mp4info
#include "check.h"
#include "../core/mp4info.h"
using namespace gl;

class FileReader : public Reader
{
public:
    FileReader(const char* aPath) { m_f = fopen(aPath, "rb"); }
    ~FileReader() { if (m_f) fclose(m_f); }
    int read(u64 aOff, u8* aBuf, int aLen)
    {
        if (!m_f || fseek(m_f, (long)aOff, SEEK_SET) != 0) return -1;
        return (int)fread(aBuf, 1, aLen, m_f);
    }
    u64 size() { if (!m_f) return 0; fseek(m_f, 0, SEEK_END); return (u64)ftell(m_f); }
private:
    FILE* m_f;
};

int main()
{
    Mp4Info o;
    {
        FileReader r("data/mp4/rot_end.mp4");
        CHECK(parseMp4(r, o));
        CHECK_STR(o.video, "avc1");
        CHECK_STR(o.audio, "mp4a");
        CHECK_INT(o.width, 320);
        CHECK_INT(o.height, 240);
        CHECK(o.rotation == 90 || o.rotation == 270);
        CHECK(o.durationMs >= 2400 && o.durationMs <= 2600);
        CHECK(o.fpsX100 >= 2900 && o.fpsX100 <= 3100);
        CHECK(!o.fastStart);
    }
    {
        FileReader r("data/mp4/fast_mpeg4.3gp");
        CHECK(parseMp4(r, o));
        CHECK_STR(o.video, "mp4v");
        CHECK_STR(o.audio, "");
        CHECK_INT(o.width, 176);
        CHECK_INT(o.height, 144);
        CHECK_INT(o.rotation, 0);
        CHECK(o.durationMs >= 1100 && o.durationMs <= 1300);
        CHECK(o.fastStart);
    }
    {
        FileReader r("data/mp4/audio_only.m4a");
        CHECK(parseMp4(r, o));
        CHECK_STR(o.video, "");
        CHECK_STR(o.audio, "mp4a");
    }
    {
        FileReader r("data/jpeg/nokia_exif.jpg");
        CHECK(!parseMp4(r, o));
    }
    // truncated file (moov cut off) fails cleanly
    {
        unsigned int n = 0;
        unsigned char* p = readFile("data/mp4/rot_end.mp4", &n);
        FILE* f = fopen("/tmp/gl_cut.mp4", "wb");
        fwrite(p, 1, n - 200, f);
        fclose(f);
        free(p);
        FileReader r("/tmp/gl_cut.mp4");
        CHECK(!parseMp4(r, o));
    }
    // garbage moov never crashes
    {
        unsigned char g[2048];
        unsigned int seed = 7;
        for (int round = 0; round < 500; round++)
        {
            for (unsigned int i = 0; i < sizeof(g); i++) { seed = seed * 1103515245u + 12345u; g[i] = (unsigned char)(seed >> 16); }
            // plant plausible box headers
            g[0] = 0; g[1] = 0; g[2] = 0; g[3] = 0x6C; memcpy(g + 4, "mvhd", 4);
            g[108] = 0; g[109] = 0; g[110] = 3; g[111] = 0; memcpy(g + 112, "trak", 4);
            g[116] = 0; g[117] = 0; g[118] = 0; g[119] = 0x60; memcpy(g + 120, "tkhd", 4);
            g[212] = 0; g[213] = 0; g[214] = 1; g[215] = 0; memcpy(g + 216, "mdia", 4);
            clearMp4Info(o);
            parseMoov(g, sizeof(g), o);
        }
        CHECK(true);
    }
    TEST_DONE("mp4info");
}
