// exiftags: every EXIF tag of a picture, named and formatted for the "All EXIF" sheet under a
// photo's Details. Covers IFD0 (camera), the Exif IFD (exposure), GPS, Interoperability and
// IFD1 (preview). Unknown tags are kept with their number, the maker note with its size.
#ifndef GL_EXIFTAGS_H
#define GL_EXIFTAGS_H
#include "gtypes.h"

namespace gl {

enum { kIfdMain = 0, kIfdExifSub, kIfdGpsSub, kIfdInterop, kIfdThumb };

struct ExifTag
{
    u8 ifd;             // kIfd*
    u16 tag;
    char name[36];      // "ExposureTime", "Tag 0xC4A5" when unknown
    char value[112];    // "1/50 s", "f/2.4", "Fired, auto", "60.12345 N" (ASCII)
};

// the APP1 "Exif" TIFF block inside the first bytes of a JPEG; false when not found
// in [0, aLen). aNeeded: bytes that would hold the whole block (when it runs past aLen).
bool findExifBlock(const u8* aJpeg, u32 aLen, u32& aTiffOff, u32& aTiffLen, u32* aNeeded = 0);
// all tags of a TIFF block, in file order per IFD (IFD0, Exif, GPS, Interop, IFD1)
int listExifTags(const u8* aTiff, u32 aLen, Vec<ExifTag>& aOut);
const char* exifIfdTitle(int aIfd);   // "Camera", "Exposure", "GPS", "Interoperability", "Preview"
// name of a tag (NULL = unknown)
const char* exifTagName(int aIfd, u16 aTag);

}  // namespace gl
#endif
