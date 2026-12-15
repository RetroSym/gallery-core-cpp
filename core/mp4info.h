// mp4info: reads the "moov" box of an MP4 / 3GP / MOV file for the grid's duration badge and
// the details sheet: duration, picture size, rotation, codecs, creation time. Reads only the
// box headers and the moov box (wherever it is: phone recordings keep it at the end).
#ifndef GL_MP4INFO_H
#define GL_MP4INFO_H
#include "gtypes.h"

namespace gl {

struct Mp4Info
{
    u32 durationMs;
    int width, height;      // display size of the video track (before rotation)
    int rotation;           // 0, 90, 180, 270 (track matrix)
    char video[5];          // "avc1", "mp4v", "s263", "hvc1", ... ("" = no video track)
    char audio[5];          // "mp4a", "samr", ... ("" = no audio)
    u64 created;            // seconds since 1904-01-01 (0 = unknown)
    u32 fpsX100;            // frames per second * 100 (0 = unknown)
    bool fastStart;         // moov before mdat (streams without seeking to the end)
};

void clearMp4Info(Mp4Info& aOut);
// false: not an MP4 family file or no moov. aMaxMoov caps the moov bytes read (default 8 MB).
bool parseMp4(Reader& aIn, Mp4Info& aOut, u32 aMaxMoov = 8 * 1024 * 1024);
// moov payload in memory (tests)
bool parseMoov(const u8* aMoov, u32 aLen, Mp4Info& aOut);
}
#endif
