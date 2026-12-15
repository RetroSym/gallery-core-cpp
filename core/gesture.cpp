#include "gesture.h"
#include <stdio.h>

namespace gl {

static const i64 kOne = 65536;

void zoomInit(ZoomState& z, int vw, int vh, int pw, int ph)
{
    z.viewW = vw; z.viewH = vh;
    z.picW = pw > 0 ? pw : 1; z.picH = ph > 0 ? ph : 1;
    i64 sx = (i64)vw * kOne / z.picW, sy = (i64)vh * kOne / z.picH;
    z.fit = sx < sy ? sx : sy;
    if (z.fit <= 0) z.fit = 1;
    i64 m1 = 2 * kOne, m2 = 4 * z.fit;
    z.maxScale = m1 > m2 ? m1 : m2;
    z.scale = z.fit;
    z.panX = (i64)z.picW * kOne / 2;
    z.panY = (i64)z.picH * kOne / 2;
}

static void clampAxis(i64& pan, int pic, int view, i64 scale)
{
    i64 half = (i64)view * kOne / 2 * kOne / scale;   // half the screen in picture units (1/65536)
    i64 picU = (i64)pic * kOne;
    if (half * 2 >= picU) pan = picU / 2;              // smaller than the screen: centre
    else
    {
        if (pan < half) pan = half;
        if (pan > picU - half) pan = picU - half;
    }
}

void zoomClamp(ZoomState& z)
{
    if (z.scale < z.fit) z.scale = z.fit;
    if (z.scale > z.maxScale) z.scale = z.maxScale;
    clampAxis(z.panX, z.picW, z.viewW, z.scale);
    clampAxis(z.panY, z.picH, z.viewH, z.scale);
}

void zoomToPicture(const ZoomState& z, int sx, int sy, i64& px, i64& py)
{
    px = z.panX + (i64)(sx - z.viewW / 2) * kOne * kOne / z.scale;
    py = z.panY + (i64)(sy - z.viewH / 2) * kOne * kOne / z.scale;
}

void zoomBy(ZoomState& z, i64 f, int sx, int sy)
{
    i64 px, py;
    zoomToPicture(z, sx, sy, px, py);
    i64 ns = z.scale * f / kOne;
    if (ns < z.fit) ns = z.fit;
    if (ns > z.maxScale) ns = z.maxScale;
    z.scale = ns;
    // keep the picture point under the fingers
    z.panX = px - (i64)(sx - z.viewW / 2) * kOne * kOne / z.scale;
    z.panY = py - (i64)(sy - z.viewH / 2) * kOne * kOne / z.scale;
    zoomClamp(z);
}

void zoomPan(ZoomState& z, int dx, int dy)
{
    z.panX -= (i64)dx * kOne * kOne / z.scale;
    z.panY -= (i64)dy * kOne * kOne / z.scale;
    zoomClamp(z);
}

bool zoomIsFit(const ZoomState& z) { return z.scale <= z.fit + z.fit / 64; }

void zoomDoubleTap(ZoomState& z, int sx, int sy)
{
    if (!zoomIsFit(z))
    {
        z.scale = z.fit;
        zoomClamp(z);
        return;
    }
    i64 target = z.fit * 5 / 2;
    if (target > kOne && z.fit < kOne) target = kOne;   // full detail is enough
    if (target <= z.fit) target = z.fit * 2;
    zoomBy(z, target * kOne / z.scale, sx, sy);
}

void zoomRect(const ZoomState& z, int& x, int& y, int& w, int& h)
{
    const i64 kHalf = kOne / 2, kSq = kOne * kOne;
    w = (int)(((i64)z.picW * z.scale + kHalf) / kOne);
    h = (int)(((i64)z.picH * z.scale + kHalf) / kOne);
    x = z.viewW / 2 - (int)((z.panX * z.scale + kSq / 2) / kSq);
    y = z.viewH / 2 - (int)((z.panY * z.scale + kSq / 2) / kSq);
}

int zoomReduction(const ZoomState& z)
{
    int r = 0;
    // each step halves the decode; stop while the halved picture still has >= screen detail
    while (r < 3 && z.scale * (1 << (r + 1)) <= kOne) r++;
    return r;
}

int zoomEdge(const ZoomState& z, int dx)
{
    int x, y, w, h;
    zoomRect(z, x, y, w, h);
    if (w <= z.viewW + 1) return dx > 0 ? -1 : (dx < 0 ? 1 : 0);
    if (dx > 0 && x >= 0) return -1;                         // dragging right at the left edge
    if (dx < 0 && x + w <= z.viewW) return 1;
    return 0;
}

// ---- fling
void velReset(VelocityTracker& v) { v.n = 0; v.head = 0; }

void velAdd(VelocityTracker& v, int pos, i64 t)
{
    v.pos[v.head] = pos; v.t[v.head] = t;
    v.head = (v.head + 1) % VelocityTracker::kN;
    if (v.n < VelocityTracker::kN) v.n++;
}

int velGet(const VelocityTracker& v, i64 now)
{
    if (v.n < 2) return 0;
    int last = (v.head + VelocityTracker::kN - 1) % VelocityTracker::kN;
    if (now - v.t[last] > 80000) return 0;                   // finger rested before lifting
    // oldest sample within the last 100 ms
    int first = last;
    for (int k = 1; k < v.n; k++)
    {
        int i = (last + VelocityTracker::kN - k) % VelocityTracker::kN;
        if (v.t[last] - v.t[i] > 100000) break;
        first = i;
    }
    i64 dt = v.t[last] - v.t[first];
    if (dt <= 0) return 0;
    return (int)((i64)(v.pos[last] - v.pos[first]) * 1000000 / dt);
}

int swipeDecision(int dx, int vx, int w)
{
    if (vx < -600 || (dx < -w / 3 && vx <= 300)) return 1;
    if (vx > 600 || (dx > w / 3 && vx >= -300)) return -1;
    return 0;
}

// ---- scrubber
int scrubToScroll(int thumbY, int trackH, int totalH, int viewH)
{
    int range = totalH - viewH;
    if (range <= 0 || trackH <= 0) return 0;
    if (thumbY < 0) thumbY = 0;
    if (thumbY > trackH) thumbY = trackH;
    return (int)((i64)thumbY * range / trackH);
}

int scrollToScrub(int scrollY, int trackH, int totalH, int viewH)
{
    int range = totalH - viewH;
    if (range <= 0) return 0;
    if (scrollY < 0) scrollY = 0;
    if (scrollY > range) scrollY = range;
    return (int)((i64)scrollY * trackH / range);
}

// ---- dials
int rulerValue(int start, int dx, int pxPerStep, int lo, int hi)
{
    if (pxPerStep <= 0) pxPerStep = 1;
    int v = start - dx / pxPerStep;                          // drag left = higher, like a dial ruler
    return v < lo ? lo : (v > hi ? hi : v);
}

int rulerSnap(int v, int s) { return (v > -s && v < s) ? 0 : v; }

void dialText(int v, bool stops, char* out)
{
    if (stops)
    {
        int a = v < 0 ? -v : v;
        if (!v) sprintf(out, "0");
        else sprintf(out, "%c%d.%02d", v < 0 ? '-' : '+', a / 100, a % 100);
    }
    else if (v > 0) sprintf(out, "+%d", v);
    else sprintf(out, "%d", v);
}

}  // namespace gl
