// exif: JPEG header reader. Finds the picture size (SOF), the EXIF orientation, date,
// camera settings, GPS and, most important for speed, where the small preview JPEG
// (EXIF IFD1 thumbnail, 160x120 on Nokia cameras) sits in the file, so the grid never
// has to decode a 38 MP picture. Works on the first bytes of the file only.
#ifndef GL_EXIF_H
#define GL_EXIF_H
#include "gtypes.h"

namespace gl {

struct JpegInfo
{
    int width, height;          // SOF size (0 = SOF not in the bytes given)
    bool progressive;
    int orientation;            // EXIF 1..8 (1 = as stored)
    u32 thumbOffset;            // file offset of the preview JPEG (0 = none)
    u32 thumbLength;
    int exifWidth, exifHeight;  // PixelX/YDimension (0 = missing)
    char make[32];
    char model[40];
    char date[20];              // "YYYY:MM:DD HH:MM:SS" (DateTimeOriginal, else DateTime), "" = none
    u32 expNum, expDen;         // exposure time (0/0 = missing)
    u32 fNum, fDen;             // f-number
    u32 focNum, focDen;         // focal length mm
    int iso;                    // 0 = missing
    int flash;                  // -1 = missing, else the EXIF value (bit 0 = fired)
    bool hasGps;
    int latE6, lonE6;           // degrees * 1e6, signed (south / west negative)
};

enum { kJpegOk = 0, kJpegNeedMore = 1, kJpegNotJpeg = 2 };

void clearJpegInfo(JpegInfo& aOut);
// aBuf = file bytes [0, aLen). kJpegNeedMore: SOF (or the whole EXIF block) lies past aLen,
// *aNeeded = how many bytes from the start would be enough (fields found so far are kept).
int parseJpeg(const u8* aBuf, u32 aLen, JpegInfo& aOut, u32* aNeeded);
// EXIF block alone (TIFF header onwards), e.g. for tests; aBase = file offset of the TIFF header
bool parseExif(const u8* aTiff, u32 aLen, u32 aBase, JpegInfo& aOut);

// orientation helpers: size after applying the EXIF orientation
inline bool orientSwapsAxes(int aOrient) { return aOrient >= 5 && aOrient <= 8; }
}
#endif
