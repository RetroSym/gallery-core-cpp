// Touch maths shared by the viewer, the grid and the editor dials. Portable,
// tested on the host. Positions are in screen pixels, times in microseconds.
#ifndef GL_GESTURE_H
#define GL_GESTURE_H
#include "gtypes.h"

namespace gl {

// ---- photo zoom and pan -------------------------------------------------
// Scale is in 1/65536 (fixed point): screen pixels per picture pixel.
struct ZoomState
{
    int viewW, viewH;        // screen area
    int picW, picH;          // picture size (after orientation)
    i64 scale;               // current
    i64 fit;                 // whole picture visible
    i64 maxScale;            // 2x the picture's own pixels or 4x fit, whichever is larger
    i64 panX, panY;          // picture point at the screen centre, in 1/65536 picture pixels
};
void zoomInit(ZoomState& z, int viewW, int viewH, int picW, int picH);
// keep the picture covering the screen where it can, centred where it can't
void zoomClamp(ZoomState& z);
// pinch: scale by aFactor (1/65536) about screen point (sx, sy)
void zoomBy(ZoomState& z, i64 aFactor, int sx, int sy);
// drag by screen pixels
void zoomPan(ZoomState& z, int dx, int dy);
// double tap: fit -> 2.5x fit (or full detail if smaller) at the tap; zoomed -> fit
void zoomDoubleTap(ZoomState& z, int sx, int sy);
bool zoomIsFit(const ZoomState& z);
// screen point -> picture point (1/65536)
void zoomToPicture(const ZoomState& z, int sx, int sy, i64& px, i64& py);
// where the picture lands on screen (for drawing)
void zoomRect(const ZoomState& z, int& x, int& y, int& w, int& h);
// how much the picture is reduced on screen: decode with this ICL reduction
// (0 = full, 1 = 1/2, 2 = 1/4, 3 = 1/8) and nothing is lost
int zoomReduction(const ZoomState& z);
// how far the picture can still pan horizontally before swiping to the next photo
// returns <0 at the left edge, >0 at the right edge, 0 inside
int zoomEdge(const ZoomState& z, int dx);

// ---- fling --------------------------------------------------------------
// velocity from the last touch samples (pixels per second)
struct VelocityTracker
{
    enum { kN = 8 };
    int pos[kN];
    i64 t[kN];
    int n, head;
};
void velReset(VelocityTracker& v);
void velAdd(VelocityTracker& v, int pos, i64 tUs);
int  velGet(const VelocityTracker& v, i64 nowUs);     // px/s, 0 if the finger stopped

// ---- swipe between photos -----------------------------------------------
// after a horizontal drag of dx with velocity vx: -1 previous, +1 next, 0 stay
int swipeDecision(int dx, int vx, int viewW);

// ---- date scrubber ------------------------------------------------------
// thumb on a track of trackH pixels <-> scroll position in content of totalH
int scrubToScroll(int thumbY, int trackH, int totalH, int viewH);
int scrollToScrub(int scrollY, int trackH, int totalH, int viewH);

// ---- dials and ruler ----------------------------------------------------
// ruler: value range lo..hi, pixels per step; drag dx changes the value
int rulerValue(int startValue, int dx, int pxPerStep, int lo, int hi);
// snap to 0 when within aSnap of it (the ruler's centre detent)
int rulerSnap(int v, int aSnap);
// text for a dial: exposure in stops ("+0.84"), others plain ("+53", "0", "-11")
void dialText(int value, bool stops, char* out);

}  // namespace gl
#endif
