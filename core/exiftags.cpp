// exiftags: see exiftags.h
#include "exiftags.h"
#include <stdio.h>

namespace gl {

namespace {
struct TagName { u16 tag; const char* name; };

const TagName kMain[] = {
    {0x00FE, "NewSubfileType"}, {0x0100, "ImageWidth"}, {0x0101, "ImageHeight"},
    {0x0102, "BitsPerSample"}, {0x0103, "Compression"}, {0x0106, "PhotometricInterpretation"},
    {0x010E, "ImageDescription"}, {0x010F, "Make"}, {0x0110, "Model"}, {0x0111, "StripOffsets"},
    {0x0112, "Orientation"}, {0x0115, "SamplesPerPixel"}, {0x0116, "RowsPerStrip"},
    {0x0117, "StripByteCounts"}, {0x011A, "XResolution"}, {0x011B, "YResolution"},
    {0x011C, "PlanarConfiguration"}, {0x0128, "ResolutionUnit"}, {0x012D, "TransferFunction"},
    {0x0131, "Software"}, {0x0132, "DateTime"}, {0x013B, "Artist"}, {0x013E, "WhitePoint"},
    {0x013F, "PrimaryChromaticities"}, {0x0201, "JPEGInterchangeFormat"},
    {0x0202, "JPEGInterchangeFormatLength"}, {0x0211, "YCbCrCoefficients"},
    {0x0212, "YCbCrSubSampling"}, {0x0213, "YCbCrPositioning"}, {0x0214, "ReferenceBlackWhite"},
    {0x4746, "Rating"}, {0x4749, "RatingPercent"}, {0x8298, "Copyright"},
    {0x8769, "ExifIFDPointer"}, {0x8825, "GPSInfoIFDPointer"}, {0x9C9B, "XPTitle"},
    {0x9C9C, "XPComment"}, {0x9C9D, "XPAuthor"}, {0x9C9E, "XPKeywords"}, {0x9C9F, "XPSubject"},
    {0xA401, "CustomRendered"}, {0xC4A5, "PrintIM"}, {0xEA1C, "Padding"},
};
const TagName kExif[] = {
    {0x829A, "ExposureTime"}, {0x829D, "FNumber"}, {0x8822, "ExposureProgram"},
    {0x8824, "SpectralSensitivity"}, {0x8827, "ISOSpeedRatings"}, {0x8828, "OECF"},
    {0x8830, "SensitivityType"}, {0x8832, "RecommendedExposureIndex"}, {0x9000, "ExifVersion"},
    {0x9003, "DateTimeOriginal"}, {0x9004, "DateTimeDigitized"}, {0x9010, "OffsetTime"},
    {0x9011, "OffsetTimeOriginal"}, {0x9012, "OffsetTimeDigitized"},
    {0x9101, "ComponentsConfiguration"}, {0x9102, "CompressedBitsPerPixel"},
    {0x9201, "ShutterSpeedValue"}, {0x9202, "ApertureValue"}, {0x9203, "BrightnessValue"},
    {0x9204, "ExposureBiasValue"}, {0x9205, "MaxApertureValue"}, {0x9206, "SubjectDistance"},
    {0x9207, "MeteringMode"}, {0x9208, "LightSource"}, {0x9209, "Flash"}, {0x920A, "FocalLength"},
    {0x9214, "SubjectArea"}, {0x927C, "MakerNote"}, {0x9286, "UserComment"},
    {0x9290, "SubSecTime"}, {0x9291, "SubSecTimeOriginal"}, {0x9292, "SubSecTimeDigitized"},
    {0xA000, "FlashpixVersion"}, {0xA001, "ColorSpace"}, {0xA002, "PixelXDimension"},
    {0xA003, "PixelYDimension"}, {0xA004, "RelatedSoundFile"}, {0xA005, "InteroperabilityIFDPointer"},
    {0xA20B, "FlashEnergy"}, {0xA20C, "SpatialFrequencyResponse"}, {0xA20E, "FocalPlaneXResolution"},
    {0xA20F, "FocalPlaneYResolution"}, {0xA210, "FocalPlaneResolutionUnit"},
    {0xA214, "SubjectLocation"}, {0xA215, "ExposureIndex"}, {0xA217, "SensingMethod"},
    {0xA300, "FileSource"}, {0xA301, "SceneType"}, {0xA302, "CFAPattern"},
    {0xA401, "CustomRendered"}, {0xA402, "ExposureMode"}, {0xA403, "WhiteBalance"},
    {0xA404, "DigitalZoomRatio"}, {0xA405, "FocalLengthIn35mmFilm"}, {0xA406, "SceneCaptureType"},
    {0xA407, "GainControl"}, {0xA408, "Contrast"}, {0xA409, "Saturation"}, {0xA40A, "Sharpness"},
    {0xA40B, "DeviceSettingDescription"}, {0xA40C, "SubjectDistanceRange"},
    {0xA420, "ImageUniqueID"}, {0xA430, "CameraOwnerName"}, {0xA431, "BodySerialNumber"},
    {0xA432, "LensSpecification"}, {0xA433, "LensMake"}, {0xA434, "LensModel"},
    {0xA435, "LensSerialNumber"}, {0xA500, "Gamma"}, {0xEA1C, "Padding"},
};
const TagName kGps[] = {
    {0x0000, "GPSVersionID"}, {0x0001, "GPSLatitudeRef"}, {0x0002, "GPSLatitude"},
    {0x0003, "GPSLongitudeRef"}, {0x0004, "GPSLongitude"}, {0x0005, "GPSAltitudeRef"},
    {0x0006, "GPSAltitude"}, {0x0007, "GPSTimeStamp"}, {0x0008, "GPSSatellites"},
    {0x0009, "GPSStatus"}, {0x000A, "GPSMeasureMode"}, {0x000B, "GPSDOP"},
    {0x000C, "GPSSpeedRef"}, {0x000D, "GPSSpeed"}, {0x000E, "GPSTrackRef"}, {0x000F, "GPSTrack"},
    {0x0010, "GPSImgDirectionRef"}, {0x0011, "GPSImgDirection"}, {0x0012, "GPSMapDatum"},
    {0x0013, "GPSDestLatitudeRef"}, {0x0014, "GPSDestLatitude"}, {0x0015, "GPSDestLongitudeRef"},
    {0x0016, "GPSDestLongitude"}, {0x0017, "GPSDestBearingRef"}, {0x0018, "GPSDestBearing"},
    {0x0019, "GPSDestDistanceRef"}, {0x001A, "GPSDestDistance"}, {0x001B, "GPSProcessingMethod"},
    {0x001C, "GPSAreaInformation"}, {0x001D, "GPSDateStamp"}, {0x001E, "GPSDifferential"},
    {0x001F, "GPSHPositioningError"},
};
const TagName kInterop[] = {
    {0x0001, "InteroperabilityIndex"}, {0x0002, "InteroperabilityVersion"},
    {0x1000, "RelatedImageFileFormat"}, {0x1001, "RelatedImageWidth"}, {0x1002, "RelatedImageLength"},
};

const char* lookup(const TagName* t, int n, u16 tag)
{
    for (int i = 0; i < n; i++) if (t[i].tag == tag) return t[i].name;
    return 0;
}

struct Tiff
{
    const u8* p;
    u32 len;
    bool le;
    u16 r16(u32 o) const { return le ? rd16le(p + o) : rd16be(p + o); }
    u32 r32(u32 o) const { return le ? rd32le(p + o) : rd32be(p + o); }
};

int typeSize(int ty)
{
    switch (ty)
    {
    case 1: case 2: case 6: case 7: return 1;
    case 3: case 8: return 2;
    case 4: case 9: case 11: return 4;
    case 5: case 10: case 12: return 8;
    default: return 0;
    }
}

// small appender that never overflows
struct Out
{
    char* b; int cap, n;
    Out(char* aB, int aCap) : b(aB), cap(aCap), n(0) { b[0] = 0; }
    void s(const char* t) { while (*t && n < cap - 1) b[n++] = *t++; b[n] = 0; }
    void c(char ch) { if (n < cap - 1) { b[n++] = ch; b[n] = 0; } }
    void f(const char* fmt, double v) { char t[48]; snprintf(t, sizeof(t), fmt, v); s(t); }
    void i(long long v) { char t[24]; snprintf(t, sizeof(t), "%lld", v); s(t); }
    void u(unsigned long long v) { char t[24]; snprintf(t, sizeof(t), "%llu", v); s(t); }
    bool full() const { return n >= cap - 4; }
};

// 2^x for the APEX values (no libm needed on the phone)
double pow2(double x)
{
    bool neg = x < 0;
    if (neg) x = -x;
    int ip = (int)x;
    double r = 1;
    for (int i = 0; i < ip && i < 64; i++) r *= 2;
    double y = (x - ip) * 0.69314718055994531, term = 1, e = 1;
    for (int k = 1; k < 12; k++) { term *= y / k; e += term; }
    r *= e;
    return neg ? 1 / r : r;
}

// trims trailing zeros of a %f number in place
void trimNum(char* t)
{
    char* dot = strchr(t, '.');
    if (!dot) return;
    char* e = t + strlen(t) - 1;
    while (e > dot && *e == '0') *e-- = 0;
    if (e == dot) *e = 0;
}

void num(Out& o, double v, int decimals)
{
    char t[48];
    snprintf(t, sizeof(t), "%.*f", decimals, v);
    trimNum(t);
    o.s(t);
}

const char* enumText(int ifd, u16 tag, u32 v)
{
    if (ifd == kIfdMain || ifd == kIfdThumb)
    {
        switch (tag)
        {
        case 0x0112:
        {
            static const char* k[] = {0, "Normal", "Mirrored", "Rotated 180", "Mirrored vertically",
                "Mirrored, rotated 90 left", "Rotated 90 right", "Mirrored, rotated 90 right", "Rotated 90 left"};
            return v >= 1 && v <= 8 ? k[v] : 0;
        }
        case 0x0128: return v == 1 ? "None" : v == 2 ? "Inches" : v == 3 ? "Centimetres" : 0;
        case 0x0213: return v == 1 ? "Centred" : v == 2 ? "Co-sited" : 0;
        case 0x0103: return v == 1 ? "Uncompressed" : v == 6 ? "JPEG" : 0;
        case 0x0106: return v == 2 ? "RGB" : v == 6 ? "YCbCr" : 0;
        }
    }
    if (ifd == kIfdExifSub || ifd == kIfdMain)
    {
        switch (tag)
        {
        case 0x8822:
        {
            static const char* k[] = {"Not defined", "Manual", "Normal program", "Aperture priority",
                "Shutter priority", "Creative program", "Action program", "Portrait mode", "Landscape mode"};
            return v <= 8 ? k[v] : 0;
        }
        case 0x9207:
        {
            if (v == 255) return "Other";
            static const char* k[] = {"Unknown", "Average", "Centre-weighted average", "Spot",
                "Multi-spot", "Pattern", "Partial"};
            return v <= 6 ? k[v] : 0;
        }
        case 0x9208:
            switch (v)
            {
            case 0: return "Unknown"; case 1: return "Daylight"; case 2: return "Fluorescent";
            case 3: return "Tungsten"; case 4: return "Flash"; case 9: return "Fine weather";
            case 10: return "Cloudy"; case 11: return "Shade"; case 12: return "Daylight fluorescent";
            case 13: return "Day white fluorescent"; case 14: return "Cool white fluorescent";
            case 15: return "White fluorescent"; case 17: return "Standard light A";
            case 18: return "Standard light B"; case 19: return "Standard light C";
            case 20: return "D55"; case 21: return "D65"; case 22: return "D75"; case 23: return "D50";
            case 24: return "ISO studio tungsten"; case 255: return "Other";
            }
            return 0;
        case 0xA001: return v == 1 ? "sRGB" : v == 0xFFFF ? "Uncalibrated" : 0;
        case 0xA210: return v == 2 ? "Inches" : v == 3 ? "Centimetres" : 0;
        case 0xA217:
        {
            static const char* k[] = {0, "Not defined", "One-chip colour area", "Two-chip colour area",
                "Three-chip colour area", "Colour sequential area", 0, "Trilinear", "Colour sequential linear"};
            return v <= 8 ? k[v] : 0;
        }
        case 0xA401: return v == 0 ? "Normal" : v == 1 ? "Custom" : 0;
        case 0xA402: return v == 0 ? "Auto" : v == 1 ? "Manual" : v == 2 ? "Auto bracket" : 0;
        case 0xA403: return v == 0 ? "Auto" : v == 1 ? "Manual" : 0;
        case 0xA406: return v == 0 ? "Standard" : v == 1 ? "Landscape" : v == 2 ? "Portrait" : v == 3 ? "Night" : 0;
        case 0xA407:
        {
            static const char* k[] = {"None", "Low gain up", "High gain up", "Low gain down", "High gain down"};
            return v <= 4 ? k[v] : 0;
        }
        case 0xA408: case 0xA40A: return v == 0 ? "Normal" : v == 1 ? "Soft" : v == 2 ? "Hard" : 0;
        case 0xA409: return v == 0 ? "Normal" : v == 1 ? "Low" : v == 2 ? "High" : 0;
        case 0xA40C: return v == 0 ? "Unknown" : v == 1 ? "Macro" : v == 2 ? "Close" : v == 3 ? "Distant" : 0;
        case 0x8830:
        {
            static const char* k[] = {"Unknown", "Standard output sensitivity", "Recommended exposure index",
                "ISO speed", "SOS and REI", "SOS and ISO speed", "REI and ISO speed", "SOS, REI and ISO speed"};
            return v <= 7 ? k[v] : 0;
        }
        }
    }
    if (ifd == kIfdGpsSub)
    {
        switch (tag)
        {
        case 0x0005: return v == 0 ? "Above sea level" : v == 1 ? "Below sea level" : 0;
        case 0x001E: return v == 0 ? "No correction" : v == 1 ? "Differential correction" : 0;
        }
    }
    return 0;
}

void flashText(Out& o, u32 v)
{
    o.s(v & 1 ? "Fired" : "Did not fire");
    u32 mode = (v >> 3) & 3;
    if (mode == 1) o.s(", forced on");
    else if (mode == 2) o.s(", forced off");
    else if (mode == 3) o.s(", auto");
    u32 ret = (v >> 1) & 3;
    if (ret == 2) o.s(", no return light");
    else if (ret == 3) o.s(", return light seen");
    if (v & 0x40) o.s(", red-eye reduction");
    if (v & 0x20) o.s(", no flash function");
}

// "0230" style versions stored as 4 undefined bytes
bool versionText(Out& o, const u8* p, u32 n)
{
    if (n != 4) return false;
    for (int i = 0; i < 4; i++) if (p[i] < '0' || p[i] > '9') return false;
    char t[8];
    int major = (p[0] - '0') * 10 + (p[1] - '0');
    snprintf(t, sizeof(t), "%d.%c", major, p[2]);
    o.s(t);
    if (p[3] != '0') o.c(p[3]);
    return true;
}

void asciiText(Out& o, const u8* p, u32 n)
{
    for (u32 i = 0; i < n && !o.full(); i++)
    {
        u8 c = p[i];
        if (!c) break;
        o.c(c >= 32 && c < 127 ? (char)c : '?');
    }
    while (o.n > 0 && o.b[o.n - 1] == ' ') o.b[--o.n] = 0;
}

void hexBytes(Out& o, const u8* p, u32 n)
{
    char t[4];
    u32 shown = 0;
    for (; shown < n && o.n < o.cap - 12; shown++)
    {
        snprintf(t, sizeof(t), "%02X", p[shown]);
        if (shown) o.c(' ');
        o.s(t);
    }
    if (shown < n) o.s(" ...");
}

void rationalText(Out& o, u32 nu, u32 de, bool sgn)
{
    if (!de) { o.s(nu ? "Infinity" : "0"); return; }
    double v = sgn ? (double)(i32)nu / (double)(i32)de : (double)nu / (double)de;
    num(o, v, 4);
}

void gpsDms(Out& o, const Tiff& t, u32 off, u32 count, char ref)
{
    double v = 0, scale = 1;
    for (u32 i = 0; i < 3 && i < count; i++)
    {
        u32 n = t.r32(off + 8 * i), d = t.r32(off + 8 * i + 4);
        if (d) v += (double)n / (double)d / scale;
        scale *= 60;
    }
    int deg = (int)v;
    double min = (v - deg) * 60;
    int mi = (int)min;
    double sec = (min - mi) * 60;
    char b[64];
    snprintf(b, sizeof(b), "%d deg %d' %.2f\"", deg, mi, sec);
    o.s(b);
    if (ref) { o.c(' '); o.c(ref); }
    o.s(" (");
    num(o, (ref == 'S' || ref == 'W') ? -v : v, 6);
    o.c(')');
}

// formats one entry; refs holds GPS lat/lon refs found so far
void formatValue(const Tiff& t, int ifd, u16 tag, int ty, u32 count, u32 off, char latRef, char lonRef, Out& o)
{
    const u8* p = t.p + off;
    u32 bytes = (u32)typeSize(ty) * count;
    // special tags first
    if (tag == 0x927C && ifd == kIfdExifSub)
    {
        char t2[64];
        snprintf(t2, sizeof(t2), "%u bytes of the camera maker's own data", (unsigned)bytes);
        o.s(t2);
        return;
    }
    if (ifd == kIfdExifSub && tag == 0x9286 && ty == 7)
    {
        // 8-byte character code, then text
        if (count >= 8 && !memcmp(p, "ASCII\0\0\0", 8)) asciiText(o, p + 8, count - 8);
        else if (count >= 8 && !memcmp(p, "UNICODE\0", 8))
        {
            for (u32 i = 8; i + 1 < count && !o.full(); i += 2)
            {
                u16 c = t.le ? rd16le(p + i) : rd16be(p + i);
                if (!c) break;
                o.c(c >= 32 && c < 127 ? (char)c : '?');
            }
        }
        else
        {
            u32 k = 8;
            while (k < count && (p[k] == 0 || p[k] == ' ')) k++;
            if (k >= count) o.s("(empty)");
            else asciiText(o, p + k, count - k);
        }
        if (!o.n) o.s("(empty)");
        return;
    }
    if ((tag == 0x9000 || tag == 0xA000) && ifd == kIfdExifSub && ty == 7) { if (versionText(o, p, count)) return; }
    if (ifd == kIfdInterop && tag == 0x0002 && ty == 7) { if (versionText(o, p, count)) return; }
    if (ifd == kIfdExifSub && tag == 0x9101 && ty == 7 && count == 4)
    {
        static const char* k[] = {"-", "Y", "Cb", "Cr", "R", "G", "B"};
        for (int i = 0; i < 4; i++) o.s(p[i] <= 6 ? k[p[i]] : "?");
        return;
    }
    if (ifd == kIfdExifSub && (tag == 0xA300 || tag == 0xA301) && ty == 7 && count >= 1)
    {
        if (tag == 0xA300) o.s(p[0] == 3 ? "Digital camera" : p[0] == 2 ? "Reflection scanner" : p[0] == 1 ? "Film scanner" : "Other");
        else o.s(p[0] == 1 ? "Directly photographed" : "Other");
        return;
    }
    if (ifd == kIfdMain && tag >= 0x9C9B && tag <= 0x9C9F && ty == 1)
    {
        for (u32 i = 0; i + 1 < count && !o.full(); i += 2)
        {
            u16 c = rd16le(p + i);         // XP tags are always UCS-2 little endian
            if (!c) break;
            o.c(c >= 32 && c < 127 ? (char)c : '?');
        }
        return;
    }
    if (ifd == kIfdGpsSub)
    {
        if ((tag == 2 || tag == 4 || tag == 0x14 || tag == 0x16) && ty == 5 && count >= 3)
        {
            gpsDms(o, t, off, count, tag == 2 ? latRef : tag == 4 ? lonRef : 0);
            return;
        }
        if (tag == 7 && ty == 5 && count == 3)
        {
            char b[32];
            double hms[3];
            for (int i = 0; i < 3; i++)
            {
                u32 n = t.r32(off + 8 * i), d = t.r32(off + 8 * i + 4);
                hms[i] = d ? (double)n / d : 0;
            }
            snprintf(b, sizeof(b), "%02d:%02d:%02d UTC", (int)hms[0], (int)hms[1], (int)(hms[2] + 0.5));
            o.s(b);
            return;
        }
        if (tag == 0 && ty == 1 && count == 4)
        {
            char b[24];
            snprintf(b, sizeof(b), "%d.%d.%d.%d", p[0], p[1], p[2], p[3]);
            o.s(b);
            return;
        }
        if (tag == 6 && ty == 5 && count >= 1)
        {
            rationalText(o, t.r32(off), t.r32(off + 4), false);
            o.s(" m");
            return;
        }
        if ((tag == 0x1B || tag == 0x1C) && ty == 7)
        {
            if (count >= 8 && (!memcmp(p, "ASCII\0\0\0", 8))) asciiText(o, p + 8, count - 8);
            else asciiText(o, p, count);
            return;
        }
    }
    if (ifd == kIfdExifSub && ty == 5 && count == 1)
    {
        u32 nu = t.r32(off), de = t.r32(off + 4);
        double v = de ? (double)nu / de : 0;
        switch (tag)
        {
        case 0x829A:                                    // exposure time
            if (de && nu && v < 0.5 && de % nu == 0) { o.s("1/"); o.u(de / nu); }
            else if (de && nu && v < 0.5) { o.s("1/"); num(o, 1.0 / v, 0); }
            else num(o, v, 2);
            o.s(" s");
            return;
        case 0x829D: case 0x9202: case 0x9205:          // f-number (apex for 9202/9205)
            o.s("f/");
            if (tag == 0x829D) num(o, v, 1);
            else
            {
                double n = pow2(v / 2);            // apex Av -> N = 2^(Av/2)
                num(o, n, 1);
            }
            return;
        case 0x920A: num(o, v, 2); o.s(" mm"); return;
        case 0x9206: num(o, v, 2); o.s(" m"); return;
        case 0xA404: if (!nu) { o.s("Not used"); return; } num(o, v, 2); o.s("x"); return;
        }
    }
    if (ifd == kIfdExifSub && ty == 10 && count == 1)
    {
        i32 nu = (i32)t.r32(off), de = (i32)t.r32(off + 4);
        double v = de ? (double)nu / de : 0;
        if (tag == 0x9204) { if (v > 0) o.c('+'); num(o, v, 2); o.s(" EV"); return; }
        if (tag == 0x9201)
        {
            double tv = v, n = pow2(tv < 0 ? -tv : tv);   // apex Tv -> 1/2^Tv
            if (tv >= 0) { o.s("1/"); num(o, n, 0); }
            else num(o, n, 1);
            o.s(" s");
            return;
        }
    }
    if (ifd == kIfdExifSub && tag == 0x9209 && (ty == 3 || ty == 4) && count == 1)
    {
        flashText(o, ty == 3 ? t.r16(off) : t.r32(off));
        return;
    }
    if (ifd == kIfdExifSub && tag == 0xA405 && ty == 3) { o.u(t.r16(off)); o.s(" mm"); return; }
    if (ifd == kIfdExifSub && tag == 0xA432 && ty == 5 && count == 4)
    {
        double v[4];
        for (int i = 0; i < 4; i++) { u32 n = t.r32(off + 8 * i), d = t.r32(off + 8 * i + 4); v[i] = d ? (double)n / d : 0; }
        num(o, v[0], 1); if (v[1] != v[0]) { o.c('-'); num(o, v[1], 1); }
        o.s(" mm f/"); num(o, v[2], 1); if (v[3] != v[2]) { o.c('-'); num(o, v[3], 1); }
        return;
    }
    // integer enums
    if ((ty == 3 || ty == 4) && count == 1)
    {
        u32 v = ty == 3 ? t.r16(off) : t.r32(off);
        const char* e = enumText(ifd, tag, v);
        if (e) { o.s(e); return; }
    }
    if (ifd == kIfdGpsSub && ty == 2 && count >= 1 && count <= 2)
    {
        char c = (char)p[0];
        const char* e = 0;
        switch (tag)
        {
        case 1: case 0x13: e = c == 'N' ? "North" : c == 'S' ? "South" : 0; break;
        case 3: case 0x15: e = c == 'E' ? "East" : c == 'W' ? "West" : 0; break;
        case 9: e = c == 'A' ? "Measurement in progress" : c == 'V' ? "Measurement interrupted" : 0; break;
        case 0xA: e = c == '2' ? "2-dimensional" : c == '3' ? "3-dimensional" : 0; break;
        case 0xC: e = c == 'K' ? "km/h" : c == 'M' ? "mph" : c == 'N' ? "knots" : 0; break;
        case 0xE: case 0x10: case 0x17: e = c == 'T' ? "True direction" : c == 'M' ? "Magnetic direction" : 0; break;
        case 0x19: e = c == 'K' ? "Kilometres" : c == 'M' ? "Miles" : c == 'N' ? "Nautical miles" : 0; break;
        }
        if (e) { o.s(e); return; }
    }
    // generic by type
    switch (ty)
    {
    case 2: asciiText(o, p, count); if (!o.n) o.s("(empty)"); return;
    case 7:
        if (bytes > 24) { char t2[40]; snprintf(t2, sizeof(t2), "%u bytes: ", (unsigned)bytes); o.s(t2); }
        hexBytes(o, p, bytes > 16 ? 16 : bytes);
        if (bytes > 16) o.s(" ...");
        return;
    }
    u32 shown = 0;
    for (; shown < count && !o.full(); shown++)
    {
        if (shown) o.s(", ");
        u32 e = off + shown * typeSize(ty);
        switch (ty)
        {
        case 1: o.u(t.p[e]); break;
        case 6: o.i((i8)t.p[e]); break;
        case 3: o.u(t.r16(e)); break;
        case 8: o.i((short)t.r16(e)); break;
        case 4: o.u(t.r32(e)); break;
        case 9: o.i((i32)t.r32(e)); break;
        case 5: rationalText(o, t.r32(e), t.r32(e + 4), false); break;
        case 10: rationalText(o, t.r32(e), t.r32(e + 4), true); break;
        case 11: { u32 r = t.r32(e); float f; memcpy(&f, &r, 4); num(o, f, 4); break; }
        case 12: { u64 r = t.le ? rd64le(t.p + e) : rd64be(t.p + e); double d; memcpy(&d, &r, 8); num(o, d, 6); break; }
        }
        if (count > 16 && shown >= 15) { shown++; break; }
    }
    if (shown < count) { o.s(" ... ("); o.u(count); o.s(" values)"); }
    if (ifd != kIfdGpsSub && (tag == 0x011A || tag == 0x011B) && ty == 5) o.s(" dpi");
}

void walk(const Tiff& t, u32 ifdOff, int ifd, Vec<ExifTag>& out, u32* exifPtr, u32* gpsPtr, u32* interopPtr,
          u32* nextPtr)
{
    if (nextPtr) *nextPtr = 0;
    if (ifdOff < 8 || ifdOff + 2 > t.len) return;
    u32 n = t.r16(ifdOff);
    if (n > 512 || ifdOff + 2 + n * 12 > t.len) return;
    char latRef = 0, lonRef = 0;
    if (ifd == kIfdGpsSub)
    {
        // refs first, so coordinates can carry them
        for (u32 i = 0; i < n; i++)
        {
            u32 e = ifdOff + 2 + i * 12;
            u16 tag = t.r16(e);
            if ((tag == 1 || tag == 3) && t.r16(e + 2) == 2) { if (tag == 1) latRef = (char)t.p[e + 8]; else lonRef = (char)t.p[e + 8]; }
        }
    }
    for (u32 i = 0; i < n; i++)
    {
        u32 e = ifdOff + 2 + i * 12;
        u16 tag = t.r16(e);
        int ty = t.r16(e + 2);
        u32 count = t.r32(e + 4);
        int ts = typeSize(ty);
        ExifTag x;
        memset(&x, 0, sizeof(x));
        x.ifd = (u8)ifd;
        x.tag = tag;
        const char* nm = exifTagName(ifd, tag);
        if (nm) snprintf(x.name, sizeof(x.name), "%s", nm);
        else snprintf(x.name, sizeof(x.name), "Tag 0x%04X", tag);
        Out o(x.value, sizeof(x.value));
        if (!ts || count > 0x100000) { o.s("(unreadable)"); out.push(x); continue; }
        u32 bytes = (u32)ts * count;
        u32 off = bytes <= 4 ? e + 8 : t.r32(e + 8);
        if (off < 8 || off > t.len || bytes > t.len - off) { o.s("(points outside the EXIF block)"); out.push(x); continue; }
        if (ifd == kIfdMain && tag == 0x8769 && exifPtr) *exifPtr = ty == 3 ? t.r16(off) : t.r32(off);
        if (ifd == kIfdMain && tag == 0x8825 && gpsPtr) *gpsPtr = ty == 3 ? t.r16(off) : t.r32(off);
        if (ifd == kIfdExifSub && tag == 0xA005 && interopPtr) *interopPtr = ty == 3 ? t.r16(off) : t.r32(off);
        formatValue(t, ifd, tag, ty, count, off, latRef, lonRef, o);
        out.push(x);
    }
    if (nextPtr && ifdOff + 2 + n * 12 + 4 <= t.len) *nextPtr = t.r32(ifdOff + 2 + n * 12);
}
}  // namespace

const char* exifIfdTitle(int ifd)
{
    switch (ifd)
    {
    case kIfdMain: return "Camera";
    case kIfdExifSub: return "Exposure";
    case kIfdGpsSub: return "GPS";
    case kIfdInterop: return "Interoperability";
    case kIfdThumb: return "Preview";
    }
    return "";
}

const char* exifTagName(int ifd, u16 tag)
{
    switch (ifd)
    {
    case kIfdMain: case kIfdThumb: return lookup(kMain, sizeof(kMain) / sizeof(kMain[0]), tag);
    case kIfdExifSub: return lookup(kExif, sizeof(kExif) / sizeof(kExif[0]), tag);
    case kIfdGpsSub: return lookup(kGps, sizeof(kGps) / sizeof(kGps[0]), tag);
    case kIfdInterop: return lookup(kInterop, sizeof(kInterop) / sizeof(kInterop[0]), tag);
    }
    return 0;
}

bool findExifBlock(const u8* b, u32 len, u32& tiffOff, u32& tiffLen, u32* needed)
{
    if (needed) *needed = 0;
    if (len < 4 || b[0] != 0xFF || b[1] != 0xD8) return false;
    u32 pos = 2;
    while (pos + 4 <= len)
    {
        if (b[pos] != 0xFF) return false;
        u8 m = b[pos + 1];
        if (m == 0xFF) { pos++; continue; }
        if (m == 0xD9 || m == 0xDA) return false;
        if (m == 0x01 || (m >= 0xD0 && m <= 0xD7)) { pos += 2; continue; }
        u32 seg = rd16be(b + pos + 2);
        if (seg < 2) return false;
        if (m == 0xE1 && pos + 10 <= len && !memcmp(b + pos + 4, "Exif\0\0", 6) && seg >= 8)
        {
            if (pos + 2 + seg > len) { if (needed) *needed = pos + 2 + seg; return false; }
            tiffOff = pos + 10;
            tiffLen = seg - 8;
            return true;
        }
        pos += 2 + seg;
    }
    if (needed) *needed = pos + 4096;
    return false;
}

int listExifTags(const u8* tiff, u32 len, Vec<ExifTag>& out)
{
    out.clear();
    if (len < 8) return 0;
    Tiff t;
    t.p = tiff;
    t.len = len;
    if (tiff[0] == 'I' && tiff[1] == 'I') t.le = true;
    else if (tiff[0] == 'M' && tiff[1] == 'M') t.le = false;
    else return 0;
    if (t.r16(2) != 42) return 0;
    u32 ifd0 = t.r32(4), exifPtr = 0, gpsPtr = 0, interopPtr = 0, ifd1 = 0;
    walk(t, ifd0, kIfdMain, out, &exifPtr, &gpsPtr, 0, &ifd1);
    if (exifPtr && exifPtr != ifd0) walk(t, exifPtr, kIfdExifSub, out, 0, 0, &interopPtr, 0);
    if (gpsPtr && gpsPtr != ifd0 && gpsPtr != exifPtr) walk(t, gpsPtr, kIfdGpsSub, out, 0, 0, 0, 0);
    if (interopPtr && interopPtr != ifd0 && interopPtr != exifPtr) walk(t, interopPtr, kIfdInterop, out, 0, 0, 0, 0);
    if (ifd1 && ifd1 != ifd0 && ifd1 != exifPtr) walk(t, ifd1, kIfdThumb, out, 0, 0, 0, 0);
    return out.size();
}

}  // namespace gl
