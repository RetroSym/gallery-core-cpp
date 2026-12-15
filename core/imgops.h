// Pixel operations for the editor and viewer. Portable C++98, no Symbian
// types, so the host tests cover them. Images are 32-bit 0x00RRGGBB
// (EColor16MU on the phone), rows of `stride` pixels.
#ifndef GL_IMGOPS_H
#define GL_IMGOPS_H
#include "gtypes.h"

namespace gl {

struct Image
{
    u32* px;
    int w, h, stride;
};

// geometry ----------------------------------------------------------
// out must be w*h (rot 0/180) or h*w (rot 90/270); in and out differ
void rotate(const Image& in, Image& out, int degrees);   // clockwise 0/90/180/270
void flipH(Image& img);
void flipV(Image& img);
// EXIF orientation 1..8 -> clockwise rotation and a mirror before it
void orientationOps(int orient, int& degrees, bool& mirror);
// crop rectangle clamped to the image; returns false when empty
bool clampRect(int w, int h, int& x, int& y, int& cw, int& ch);
// box/bilinear scale of a region into out (any size)
void scaleBilinear(const Image& in, int sx, int sy, int sw, int sh, Image& out);
// 16-bit RGB565 pictures (the viewer's deep-zoom detail of a 38 MP photo)
struct Image565
{
    u16* px;
    int w, h, stride;            // stride in pixels
};
// the same scale, reading RGB565 and writing 32-bit
void scaleBilinear565(const Image565& in, int sx, int sy, int sw, int sh, Image& out);
// EXIF orientation 1..8 applied to a 565 picture; out is w*h or h*w (sides swapped
// for 5..8); in and out differ
void orient565(const Image565& in, Image565& out, int orient);

// colour --------------------------------------------------------------
// tone curve: up to 16 points (x ascending, 0..255), smooth through them
enum { kCurveMaxPoints = 16 };
struct Curve
{
    int n;                       // 0 = straight line
    u8 x[kCurveMaxPoints], y[kCurveMaxPoints];
};
void clearCurve(Curve& c);
bool addCurvePoint(Curve& c, int x, int y);   // keeps x sorted; replaces same x
void curveTable(const Curve& c, u8 out[256]); // monotone cubic, no overshoot

// all values -100..100, 0 = unchanged; exposure is in 1/100 stop (-200..200)
struct Adjust
{
    int brightness, contrast, saturation, warmth, tint, exposure;
    int highlights, shadows, vibrance, vignette, sharpen;
    Curve curveRgb, curveR, curveG, curveB;
};
void clearAdjust(Adjust& a);
bool isIdentity(const Adjust& a);

// per-channel lookup tables built once per change, then applied per pixel
struct ColorTable
{
    u8 r[256], g[256], b[256];   // tone + warmth/tint
    int sat;                      // 256 = unchanged
    int vib;                      // 0 = none
};
void buildTable(const Adjust& a, ColorTable& t);
// apply to rows y0..y1 (lets the phone work in strips and stay responsive)
void applyTable(Image& img, const ColorTable& t, int y0, int y1);
// vignette needs pixel position inside the full picture (strip-safe)
void applyVignette(Image& img, int amount, int fullW, int fullH, int offX, int offY, int y0, int y1);
// unsharp mask with a 3x3 blur; needs one row above and below, so it
// works on a copy of rows y0-1..y1+1 kept by the caller
void sharpen(const Image& in, Image& out, int amount);

// one-touch looks (filters), each a preset of Adjust plus a tone curve
enum Look { kLookNone, kLookAuto, kLookVivid, kLookWarm, kLookCool, kLookMono, kLookSepia, kLookFade, kLookDrama, kLookCount };
const char* lookName(int look);
// auto fix: stretch levels from a histogram, mild saturation
void histogram(const Image& img, u32 hist[256], int step);
void autoAdjust(const u32 hist[256], Adjust& a);
void lookAdjust(int look, const u32* hist, Adjust& a, int& mono);   // mono: 0 none, 1 grey, 2 sepia
void applyMono(Image& img, int mono, int y0, int y1);


// colour mix: hue / saturation / luminance per colour band, -100..100
enum { kMixRed, kMixOrange, kMixYellow, kMixGreen, kMixAqua, kMixBlue, kMixPurple, kMixMagenta, kMixBands };
struct ColorMix { int hue[kMixBands], sat[kMixBands], lum[kMixBands]; };
void clearMix(ColorMix& m);
bool mixIsIdentity(const ColorMix& m);
void applyMix(Image& img, const ColorMix& m, int y0, int y1);

// straighten: rotate by aTenths of a degree (-450..450) about the centre and
// zoom just enough that no empty corners show; out is the same size as in
double straightenZoom(int w, int h, int aTenths);
void straighten(const Image& in, Image& out, int aTenths);

// crop shapes offered in the crop tool
enum { kAspectFree, kAspectOriginal, kAspect1x1, kAspect4x3, kAspect3x4, kAspect16x9, kAspect9x16, kAspectCount };
// biggest centred rectangle of that shape inside w x h
void aspectRect(int aspect, int w, int h, int& x, int& y, int& cw, int& ch);

// the whole edit of one photo, kept as a small file beside the original so
// it can be reopened, reverted or pasted onto other photos
struct EditRecipe
{
    Adjust adj;
    ColorMix mix;
    int look;
    // crop in 1/10000 of the (rotated) picture, rotation in quarter turns
    int cropX, cropY, cropW, cropH, quarterTurns, straightenTenths, flip, aspect;
};
void clearRecipe(EditRecipe& r);
bool recipeIsIdentity(const EditRecipe& r);
// paste: colour and tone only, crop stays the target's own
void pasteRecipe(const EditRecipe& from, EditRecipe& to);
enum { kRecipeMaxBytes = 512 };
int  saveRecipe(const EditRecipe& r, u8* buf);          // returns bytes written
bool loadRecipe(const u8* buf, int len, EditRecipe& r);

}  // namespace gl
#endif
