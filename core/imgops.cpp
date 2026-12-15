#include "imgops.h"
#include <string.h>

namespace gl {

static inline int clamp255(int v) { return v < 0 ? 0 : (v > 255 ? 255 : v); }
static inline u32 pack(int r, int g, int b) { return ((u32)r << 16) | ((u32)g << 8) | (u32)b; }

// ---- geometry
void rotate(const Image& in, Image& out, int deg)
{
    deg = ((deg % 360) + 360) % 360;
    int w = in.w, h = in.h;
    for (int y = 0; y < h; y++)
    {
        const u32* s = in.px + y * in.stride;
        for (int x = 0; x < w; x++)
        {
            int ox, oy;
            switch (deg)
            {
            case 90:  ox = h - 1 - y; oy = x; break;
            case 180: ox = w - 1 - x; oy = h - 1 - y; break;
            case 270: ox = y; oy = w - 1 - x; break;
            default:  ox = x; oy = y; break;
            }
            out.px[oy * out.stride + ox] = s[x];
        }
    }
    if (deg == 90 || deg == 270) { out.w = h; out.h = w; } else { out.w = w; out.h = h; }
}

void flipH(Image& img)
{
    for (int y = 0; y < img.h; y++)
    {
        u32* r = img.px + y * img.stride;
        for (int a = 0, b = img.w - 1; a < b; a++, b--) { u32 t = r[a]; r[a] = r[b]; r[b] = t; }
    }
}

void flipV(Image& img)
{
    for (int a = 0, b = img.h - 1; a < b; a++, b--)
    {
        u32* ra = img.px + a * img.stride;
        u32* rb = img.px + b * img.stride;
        for (int x = 0; x < img.w; x++) { u32 t = ra[x]; ra[x] = rb[x]; rb[x] = t; }
    }
}

void orientationOps(int o, int& deg, bool& mirror)
{
    // EXIF: 2 mirror, 3 rot180, 4 mirror+180, 5 mirror+270, 6 rot90, 7 mirror+90, 8 rot270
    static const int kDeg[9] = { 0, 0, 0, 180, 180, 270, 90, 90, 270 };
    static const bool kMir[9] = { false, false, true, false, true, true, false, true, false };
    if (o < 1 || o > 8) o = 1;
    deg = kDeg[o];
    mirror = kMir[o];
}

bool clampRect(int w, int h, int& x, int& y, int& cw, int& ch)
{
    if (x < 0) { cw += x; x = 0; }
    if (y < 0) { ch += y; y = 0; }
    if (x + cw > w) cw = w - x;
    if (y + ch > h) ch = h - y;
    return cw > 0 && ch > 0;
}

void scaleBilinear(const Image& in, int sx, int sy, int sw, int sh, Image& out)
{
    if (!clampRect(in.w, in.h, sx, sy, sw, sh) || out.w <= 0 || out.h <= 0) return;
    // 16.16 steps; sample at pixel centres
    i64 stepX = ((i64)sw << 16) / out.w, stepY = ((i64)sh << 16) / out.h;
    for (int oy = 0; oy < out.h; oy++)
    {
        i64 fy = ((i64)sy << 16) + stepY * oy + stepY / 2 - 0x8000;
        if (fy < ((i64)sy << 16)) fy = (i64)sy << 16;
        int y0 = (int)(fy >> 16), wy = (int)(fy & 0xffff) >> 8;
        int y1 = y0 + 1 < sy + sh ? y0 + 1 : y0;
        const u32* r0 = in.px + y0 * in.stride;
        const u32* r1 = in.px + y1 * in.stride;
        u32* o = out.px + oy * out.stride;
        for (int ox = 0; ox < out.w; ox++)
        {
            i64 fx = ((i64)sx << 16) + stepX * ox + stepX / 2 - 0x8000;
            if (fx < ((i64)sx << 16)) fx = (i64)sx << 16;
            int x0 = (int)(fx >> 16), wx = (int)(fx & 0xffff) >> 8;
            int x1 = x0 + 1 < sx + sw ? x0 + 1 : x0;
            u32 a = r0[x0], b = r0[x1], c = r1[x0], d = r1[x1];
            int res = 0;
            for (int sh8 = 0; sh8 <= 16; sh8 += 8)
            {
                int ca = (a >> sh8) & 255, cb = (b >> sh8) & 255, cc = (c >> sh8) & 255, cd = (d >> sh8) & 255;
                int top = ca * (256 - wx) + cb * wx, bot = cc * (256 - wx) + cd * wx;
                int v = (top * (256 - wy) + bot * wy + 32768) >> 16;
                res |= v << sh8;
            }
            o[ox] = (u32)res;
        }
    }
}

static inline u32 px565(u16 v)
{
    u32 r = (v >> 11) & 31, g = (v >> 5) & 63, b = v & 31;
    return ((r << 3 | r >> 2) << 16) | ((g << 2 | g >> 4) << 8) | (b << 3 | b >> 2);
}

void scaleBilinear565(const Image565& in, int sx, int sy, int sw, int sh, Image& out)
{
    if (!in.px || !clampRect(in.w, in.h, sx, sy, sw, sh) || out.w <= 0 || out.h <= 0) return;
    i64 stepX = ((i64)sw << 16) / out.w, stepY = ((i64)sh << 16) / out.h;
    for (int oy = 0; oy < out.h; oy++)
    {
        i64 fy = ((i64)sy << 16) + stepY * oy + stepY / 2 - 0x8000;
        if (fy < ((i64)sy << 16)) fy = (i64)sy << 16;
        int y0 = (int)(fy >> 16), wy = (int)(fy & 0xffff) >> 8;
        int y1 = y0 + 1 < sy + sh ? y0 + 1 : y0;
        const u16* r0 = in.px + y0 * in.stride;
        const u16* r1 = in.px + y1 * in.stride;
        u32* o = out.px + oy * out.stride;
        for (int ox = 0; ox < out.w; ox++)
        {
            i64 fx = ((i64)sx << 16) + stepX * ox + stepX / 2 - 0x8000;
            if (fx < ((i64)sx << 16)) fx = (i64)sx << 16;
            int x0 = (int)(fx >> 16), wx = (int)(fx & 0xffff) >> 8;
            int x1 = x0 + 1 < sx + sw ? x0 + 1 : x0;
            u32 a = px565(r0[x0]), b = px565(r0[x1]), c = px565(r1[x0]), d = px565(r1[x1]);
            int res = 0;
            for (int sh8 = 0; sh8 <= 16; sh8 += 8)
            {
                int ca = (a >> sh8) & 255, cb = (b >> sh8) & 255, cc = (c >> sh8) & 255, cd = (d >> sh8) & 255;
                int top = ca * (256 - wx) + cb * wx, bot = cc * (256 - wx) + cd * wx;
                int v = (top * (256 - wy) + bot * wy + 32768) >> 16;
                res |= v << sh8;
            }
            o[ox] = (u32)res;
        }
    }
}

void orient565(const Image565& in, Image565& out, int orient)
{
    if (!in.px || !out.px) return;
    int w = in.w, h = in.h;
    bool swap = orient >= 5 && orient <= 8;
    int ow = swap ? h : w, oh = swap ? w : h;
    if (out.w != ow || out.h != oh) return;
    // for each output pixel, where it comes from in the stored picture
    for (int oy = 0; oy < oh; oy++)
    {
        u16* o = out.px + oy * out.stride;
        for (int ox = 0; ox < ow; ox++)
        {
            int x, y;
            switch (orient)
            {
            case 2: x = w - 1 - ox; y = oy; break;               // mirrored
            case 3: x = w - 1 - ox; y = h - 1 - oy; break;       // 180
            case 4: x = ox; y = h - 1 - oy; break;               // mirrored upside down
            case 5: x = oy; y = ox; break;                       // transposed
            case 6: x = oy; y = h - 1 - ox; break;               // 90 clockwise
            case 7: x = w - 1 - oy; y = h - 1 - ox; break;       // transverse
            case 8: x = w - 1 - oy; y = ox; break;               // 270 clockwise
            default: x = ox; y = oy; break;
            }
            o[ox] = in.px[y * in.stride + x];
        }
    }
}

// ---- colour
// 2^(ev/100) * 256 for ev -200..200: 2^(whole stops) times 2^(frac) from a
// 1/100-stop table (256 * 2^(k/100), k = 0..99)
static int expGain(int ev)
{
    static u16 frac[100];
    static bool ready = false;
    if (!ready)
    {
        // 2^(1/100) = 1.006955550056719; build by repeated multiply in 16.16
        u32 v = 65536;
        for (int k = 0; k < 100; k++) { frac[k] = (u16)((v + 128) >> 8); v = (u32)(((u64)v * 65992u + 32768) >> 16); }
        ready = true;
    }
    int whole = ev >= 0 ? ev / 100 : -((-ev + 99) / 100);
    int f = ev - whole * 100;                 // 0..99
    int g = frac[f];                          // 256..509
    return whole >= 0 ? g << whole : g >> -whole;
}

void clearCurve(Curve& c) { c.n = 0; }

bool addCurvePoint(Curve& c, int x, int y)
{
    x = clamp255(x);
    y = clamp255(y);
    int i = 0;
    while (i < c.n && c.x[i] < x) i++;
    if (i < c.n && c.x[i] == x) { c.y[i] = (u8)y; return true; }
    if (c.n >= kCurveMaxPoints) return false;
    for (int k = c.n; k > i; k--) { c.x[k] = c.x[k - 1]; c.y[k] = c.y[k - 1]; }
    c.x[i] = (u8)x; c.y[i] = (u8)y; c.n++;
    return true;
}

void curveTable(const Curve& cIn, u8 out[256])
{
    // end points 0,0 and 255,255 unless the curve moves them
    int xs[kCurveMaxPoints + 2], ys[kCurveMaxPoints + 2], n = 0;
    if (!cIn.n || cIn.x[0] > 0) { xs[n] = 0; ys[n] = 0; n++; }
    for (int i = 0; i < cIn.n; i++) { xs[n] = cIn.x[i]; ys[n] = cIn.y[i]; n++; }
    if (xs[n - 1] < 255) { xs[n] = 255; ys[n] = 255; n++; }
    if (n == 2 && xs[0] == 0 && ys[0] == 0 && ys[1] == 255)
    {
        for (int i = 0; i < 256; i++) out[i] = (u8)i;
        return;
    }
    // Fritsch-Carlson monotone tangents, in fixed point (1/4096)
    int d[kCurveMaxPoints + 2], m[kCurveMaxPoints + 2];
    for (int i = 0; i + 1 < n; i++) d[i] = (ys[i + 1] - ys[i]) * 4096 / (xs[i + 1] - xs[i]);
    m[0] = d[0]; m[n - 1] = d[n - 2];
    for (int i = 1; i + 1 < n; i++)
    {
        if ((d[i - 1] > 0 && d[i] > 0) || (d[i - 1] < 0 && d[i] < 0))
        {
            // harmonic mean keeps the curve from overshooting
            i64 a = d[i - 1], b = d[i];
            m[i] = (int)(2 * a * b / (a + b));
        }
        else m[i] = 0;
    }
    for (int s = 0; s + 1 < n; s++)
    {
        int x0 = xs[s], x1 = xs[s + 1], h = x1 - x0;
        for (int x = x0; x <= x1; x++)
        {
            // Hermite basis with t = (x-x0)/h in 1/4096
            i64 t = (i64)(x - x0) * 4096 / h, t2 = t * t / 4096, t3 = t2 * t / 4096;
            i64 h00 = 2 * t3 - 3 * t2 + 4096, h10 = t3 - 2 * t2 + t, h01 = -2 * t3 + 3 * t2, h11 = t3 - t2;
            i64 v = (h00 * ys[s] * 4096 + h10 * h * m[s] + h01 * ys[s + 1] * 4096 + h11 * h * m[s + 1]) / (4096 * 4096);
            out[x] = (u8)clamp255((int)v);
        }
    }
    for (int x = 0; x < xs[0]; x++) out[x] = (u8)ys[0];
    for (int x = xs[n - 1] + 1; x < 256; x++) out[x] = (u8)ys[n - 1];
}

void clearAdjust(Adjust& a) { memset(&a, 0, sizeof a); }

bool isIdentity(const Adjust& a)
{
    return !a.brightness && !a.contrast && !a.saturation && !a.warmth && !a.tint && !a.exposure &&
           !a.highlights && !a.shadows && !a.vibrance && !a.vignette && !a.sharpen &&
           !a.curveRgb.n && !a.curveR.n && !a.curveG.n && !a.curveB.n;
}

static int lim(int v) { return v < -100 ? -100 : (v > 100 ? 100 : v); }

void buildTable(const Adjust& aIn, ColorTable& t)
{
    Adjust a = aIn;
    a.brightness = lim(a.brightness); a.contrast = lim(a.contrast); a.saturation = lim(a.saturation);
    a.warmth = lim(a.warmth); a.tint = lim(a.tint);
    a.highlights = lim(a.highlights); a.shadows = lim(a.shadows); a.vibrance = lim(a.vibrance);
    u8 cm[256], cr[256], cg[256], cb[256];
    curveTable(a.curveRgb, cm); curveTable(a.curveR, cr); curveTable(a.curveG, cg); curveTable(a.curveB, cb);
    // exposure in 1/100 stop: gain = 2^(ev) in 1/256, built from a table of
    // 2^(k/100) so no floating point is needed on the phone
    int ev = a.exposure < -200 ? -200 : (a.exposure > 200 ? 200 : a.exposure);
    int gain = expGain(ev);
    // contrast around mid grey: factor 0.25..2 (in 1/256)
    int cf = a.contrast >= 0 ? 256 + a.contrast * 256 / 100 : 256 + a.contrast * 192 / 100;
    int boost = a.brightness * 64 / 100;    // +-64 levels
    for (int i = 0; i < 256; i++)
    {
        int v = (i * gain) >> 8;
        // shadows lift the darks, highlights pull the brights (smooth weights)
        if (a.shadows)
        {
            int wgt = v < 128 ? (128 - v) * (128 - v) / 128 : 0;     // 0..128
            v += a.shadows * wgt / 200;
        }
        if (a.highlights)
        {
            int wgt = v > 128 ? (v - 128) * (v - 128) / 128 : 0;
            v += a.highlights * wgt / 200;
        }
        v = ((v - 128) * cf >> 8) + 128 + boost;
        v = clamp255(v);
        int r = v, g = v, b = v;
        // warmth: red up / blue down; tint: green down (magenta) / up
        r += a.warmth * 20 / 100; b -= a.warmth * 20 / 100;
        g += a.tint * 16 / 100;
        t.r[i] = cr[cm[clamp255(r)]]; t.g[i] = cg[cm[clamp255(g)]]; t.b[i] = cb[cm[clamp255(b)]];
    }
    t.sat = 256 + a.saturation * 256 / 100;   // 0 .. 512
    t.vib = a.vibrance;
}

void applyTable(Image& img, const ColorTable& t, int y0, int y1)
{
    if (y0 < 0) y0 = 0;
    if (y1 > img.h) y1 = img.h;
    bool satOn = t.sat != 256 || t.vib != 0;
    for (int y = y0; y < y1; y++)
    {
        u32* p = img.px + y * img.stride;
        for (int x = 0; x < img.w; x++)
        {
            u32 c = p[x];
            int r = t.r[(c >> 16) & 255], g = t.g[(c >> 8) & 255], b = t.b[c & 255];
            if (satOn)
            {
                int l = (r * 77 + g * 150 + b * 29) >> 8;
                int s = t.sat;
                if (t.vib)
                {
                    // vibrance acts more on dull colours
                    int mx = r > g ? (r > b ? r : b) : (g > b ? g : b);
                    int mn = r < g ? (r < b ? r : b) : (g < b ? g : b);
                    int dull = 255 - (mx - mn);                       // 0..255
                    s += t.vib * dull / 100;
                }
                if (s < 0) s = 0;
                r = clamp255(l + (((r - l) * s) >> 8));
                g = clamp255(l + (((g - l) * s) >> 8));
                b = clamp255(l + (((b - l) * s) >> 8));
            }
            p[x] = pack(r, g, b);
        }
    }
}

void applyVignette(Image& img, int amount, int fullW, int fullH, int offX, int offY, int y0, int y1)
{
    if (!amount || fullW <= 0 || fullH <= 0) return;
    if (y0 < 0) y0 = 0;
    if (y1 > img.h) y1 = img.h;
    // doubled coordinates put the centre between pixels, so corners match
    i64 cx = fullW - 1, cy = fullH - 1;
    i64 maxD = cx * cx + cy * cy;
    if (!maxD) return;
    for (int y = y0; y < y1; y++)
    {
        u32* p = img.px + y * img.stride;
        i64 dy = 2 * (i64)(y + offY) - cy;
        for (int x = 0; x < img.w; x++)
        {
            i64 dx = 2 * (i64)(x + offX) - cx;
            int d = (int)(((dx * dx + dy * dy) << 8) / maxD);      // 0..256
            int f = 256 - amount * d * d / (256 * 100) * 3 / 4;   // darkens corners up to 75 %
            if (amount < 0) f = 256 + (-amount) * d * d / (256 * 100) / 2;
            u32 c = p[x];
            int r = clamp255((int)((c >> 16) & 255) * f >> 8);
            int g = clamp255((int)((c >> 8) & 255) * f >> 8);
            int b = clamp255((int)(c & 255) * f >> 8);
            p[x] = pack(r, g, b);
        }
    }
}

void sharpen(const Image& in, Image& out, int amount)
{
    if (amount < 0) amount = 0;
    if (amount > 100) amount = 100;
    for (int y = 0; y < in.h; y++)
    {
        const u32* rm = in.px + (y > 0 ? y - 1 : y) * in.stride;
        const u32* r = in.px + y * in.stride;
        const u32* rp = in.px + (y + 1 < in.h ? y + 1 : y) * in.stride;
        u32* o = out.px + y * out.stride;
        for (int x = 0; x < in.w; x++)
        {
            int xm = x > 0 ? x - 1 : x, xp = x + 1 < in.w ? x + 1 : x;
            int res = 0;
            for (int s = 0; s <= 16; s += 8)
            {
                int c = (r[x] >> s) & 255;
                int blur = (((rm[xm] >> s) & 255) + 2 * ((rm[x] >> s) & 255) + ((rm[xp] >> s) & 255) +
                            2 * ((r[xm] >> s) & 255) + 4 * c + 2 * ((r[xp] >> s) & 255) +
                            ((rp[xm] >> s) & 255) + 2 * ((rp[x] >> s) & 255) + ((rp[xp] >> s) & 255) + 8) >> 4;
                int v = clamp255(c + (c - blur) * amount * 2 / 100);
                res |= v << s;
            }
            o[x] = (u32)res;
        }
    }
    out.w = in.w; out.h = in.h;
}

// ---- looks
const char* lookName(int l)
{
    static const char* kNames[kLookCount] = { "Original", "Auto", "Vivid", "Warm", "Cool", "Mono", "Sepia", "Fade", "Drama" };
    return l >= 0 && l < kLookCount ? kNames[l] : "";
}

void histogram(const Image& img, u32 hist[256], int step)
{
    memset(hist, 0, 256 * sizeof(u32));
    if (step < 1) step = 1;
    for (int y = 0; y < img.h; y += step)
    {
        const u32* p = img.px + y * img.stride;
        for (int x = 0; x < img.w; x += step)
        {
            u32 c = p[x];
            hist[(((c >> 16) & 255) * 77 + ((c >> 8) & 255) * 150 + (c & 255) * 29) >> 8]++;
        }
    }
}

void autoAdjust(const u32 hist[256], Adjust& a)
{
    clearAdjust(a);
    u64 total = 0;
    for (int i = 0; i < 256; i++) total += hist[i];
    if (!total) return;
    // 0.5 % clip points
    u64 clip = total / 200, acc = 0;
    int lo = 0, hi = 255;
    for (int i = 0; i < 256; i++) { acc += hist[i]; if (acc > clip) { lo = i; break; } }
    acc = 0;
    for (int i = 255; i >= 0; i--) { acc += hist[i]; if (acc > clip) { hi = i; break; } }
    u64 sum = 0;
    for (int i = 0; i < 256; i++) sum += (u64)hist[i] * i;
    int mean = (int)(sum / total);
    int range = hi - lo;
    if (range < 16) range = 16;
    // stretch: contrast factor 255/range, centred by brightness
    int c = (255 * 100 / range) - 100;                 // percent above 1.0
    a.contrast = c > 60 ? 60 : (c < 0 ? 0 : c);
    a.brightness = (128 - mean) * 100 / 64 / 3;        // gentle pull toward mid grey
    if (a.brightness > 40) a.brightness = 40;
    if (a.brightness < -40) a.brightness = -40;
    if (lo > 20) a.shadows = -20;
    if (hi < 230) a.highlights = 20;
    a.vibrance = 15;
}

void lookAdjust(int look, const u32* hist, Adjust& a, int& mono)
{
    clearAdjust(a);
    mono = 0;
    switch (look)
    {
    case kLookAuto:  if (hist) autoAdjust(hist, a); break;
    case kLookVivid: a.saturation = 35; a.contrast = 15; a.vibrance = 20; break;
    case kLookWarm:  a.warmth = 45; a.saturation = 10; break;
    case kLookCool:  a.warmth = -45; a.tint = -5; break;
    case kLookMono:  mono = 1; a.contrast = 20; break;
    case kLookSepia: mono = 2; a.contrast = 10; break;
    case kLookFade:  a.contrast = -35; a.saturation = -30; a.brightness = 10; break;
    case kLookDrama: a.contrast = 45; a.shadows = 25; a.highlights = -30; a.saturation = -10; a.vignette = 40; break;
    default: break;
    }
}

void applyMono(Image& img, int mono, int y0, int y1)
{
    if (!mono) return;
    if (y0 < 0) y0 = 0;
    if (y1 > img.h) y1 = img.h;
    for (int y = y0; y < y1; y++)
    {
        u32* p = img.px + y * img.stride;
        for (int x = 0; x < img.w; x++)
        {
            u32 c = p[x];
            int l = (((c >> 16) & 255) * 77 + ((c >> 8) & 255) * 150 + (c & 255) * 29) >> 8;
            if (mono == 2) p[x] = pack(clamp255(l + 38), clamp255(l + 14), clamp255(l - 22));
            else p[x] = pack(l, l, l);
        }
    }
}

}  // namespace gl

namespace gl {

// ---- colour mix
void clearMix(ColorMix& m) { memset(&m, 0, sizeof m); }

bool mixIsIdentity(const ColorMix& m)
{
    for (int i = 0; i < kMixBands; i++) if (m.hue[i] || m.sat[i] || m.lum[i]) return false;
    return true;
}

// band centres on a 0..1535 hue circle (256 per 60 degrees)
static const int kBandHue[kMixBands] = { 0, 128, 256, 512, 768, 1024, 1152, 1280 };

static int hueDist(int a, int b)
{
    int d = a - b;
    if (d < 0) d = -d;
    return d > 768 ? 1536 - d : d;
}

void applyMix(Image& img, const ColorMix& m, int y0, int y1)
{
    if (mixIsIdentity(m)) return;
    if (y0 < 0) y0 = 0;
    if (y1 > img.h) y1 = img.h;
    for (int y = y0; y < y1; y++)
    {
        u32* p = img.px + y * img.stride;
        for (int x = 0; x < img.w; x++)
        {
            u32 c = p[x];
            int r = (c >> 16) & 255, g = (c >> 8) & 255, b = c & 255;
            int mx = r > g ? (r > b ? r : b) : (g > b ? g : b);
            int mn = r < g ? (r < b ? r : b) : (g < b ? g : b);
            int d = mx - mn;
            if (d < 4) continue;                         // grey: no colour to mix
            int hh;
            if (mx == r) hh = (g - b) * 256 / d;          // -256..256
            else if (mx == g) hh = 512 + (b - r) * 256 / d;
            else hh = 1024 + (r - g) * 256 / d;
            if (hh < 0) hh += 1536;
            // weights: linear fall-off to the neighbouring band centres
            int dh = 0, ds = 0, dl = 0, wsum = 0;
            for (int k = 0; k < kMixBands; k++)
            {
                int prev = kBandHue[(k + kMixBands - 1) % kMixBands], next = kBandHue[(k + 1) % kMixBands];
                int dist = hueDist(kBandHue[k], hh);
                // the hue sits on one side of the centre: fade out toward that neighbour
                bool left = hueDist(prev, hh) < hueDist(next, hh);
                int reach = hueDist(kBandHue[k], left ? prev : next);
                if (dist >= reach || reach == 0) continue;
                int w = (reach - dist) * 256 / reach;
                dh += m.hue[k] * w; ds += m.sat[k] * w; dl += m.lum[k] * w; wsum += w;
            }
            if (!wsum) continue;
            // hue +-30 degrees, saturation x0..x2, luminance +-35 % scaled by how colourful it is
            int nh = hh + dh * 128 / (100 * 256);
            while (nh < 0) nh += 1536;
            while (nh >= 1536) nh -= 1536;
            int sat = d * 255 / mx;                       // HSV saturation 0..255
            int ns = sat + sat * ds / (100 * 256);
            if (ns < 0) ns = 0;
            if (ns > 255) ns = 255;
            int nv = mx + (dl * 90 / (100 * 256)) * sat / 255;
            nv = clamp255(nv);
            // HSV back to RGB
            int sector = nh / 256, f = nh % 256;
            int lo = nv * (255 - ns) / 255;
            int dn = nv * (255 * 256 - ns * f) / (255 * 256);
            int up = nv * (255 * 256 - ns * (256 - f)) / (255 * 256);
            switch (sector)
            {
            case 0: r = nv; g = up; b = lo; break;
            case 1: r = dn; g = nv; b = lo; break;
            case 2: r = lo; g = nv; b = up; break;
            case 3: r = lo; g = dn; b = nv; break;
            case 4: r = up; g = lo; b = nv; break;
            default: r = nv; g = lo; b = dn; break;
            }
            p[x] = pack(r, g, b);
        }
    }
}

// ---- straighten
}  // namespace gl
#include <math.h>
namespace gl {

double straightenZoom(int w, int h, int aTenths)
{
    double a = fabs(aTenths) * 3.14159265358979 / 1800.0;
    double c = cos(a), s = sin(a);
    double zw = (w * c + h * s) / w, zh = (w * s + h * c) / h;
    return zw > zh ? zw : zh;
}

void straighten(const Image& in, Image& out, int aTenths)
{
    out.w = in.w; out.h = in.h;
    double a = aTenths * 3.14159265358979 / 1800.0;
    double z = straightenZoom(in.w, in.h, aTenths);
    // inverse map: out pixel -> in pixel, 16.16 fixed
    i64 cs = (i64)(cos(a) / z * 65536.0), sn = (i64)(sin(a) / z * 65536.0);
    i64 cx = (i64)in.w << 15, cy = (i64)in.h << 15;     // centre in 16.16
    for (int y = 0; y < out.h; y++)
    {
        u32* o = out.px + y * out.stride;
        i64 dy = ((i64)y << 16) + 0x8000 - cy;
        for (int x = 0; x < out.w; x++)
        {
            i64 dx = ((i64)x << 16) + 0x8000 - cx;
            i64 sx = ((dx * cs + dy * sn) >> 16) + cx - 0x8000;
            i64 sy = ((-dx * sn + dy * cs) >> 16) + cy - 0x8000;
            if (sx < 0) sx = 0;
            if (sy < 0) sy = 0;
            int x0 = (int)(sx >> 16), y0 = (int)(sy >> 16);
            if (x0 >= in.w - 1) { x0 = in.w - 1; sx = (i64)x0 << 16; }
            if (y0 >= in.h - 1) { y0 = in.h - 1; sy = (i64)y0 << 16; }
            int x1 = x0 + 1 < in.w ? x0 + 1 : x0, y1 = y0 + 1 < in.h ? y0 + 1 : y0;
            int wx = (int)(sx & 0xffff) >> 8, wy = (int)(sy & 0xffff) >> 8;
            const u32* r0 = in.px + y0 * in.stride;
            const u32* r1 = in.px + y1 * in.stride;
            u32 c00 = r0[x0], c01 = r0[x1], c10 = r1[x0], c11 = r1[x1];
            int res = 0;
            for (int s = 0; s <= 16; s += 8)
            {
                int top = ((c00 >> s) & 255) * (256 - wx) + ((c01 >> s) & 255) * wx;
                int bot = ((c10 >> s) & 255) * (256 - wx) + ((c11 >> s) & 255) * wx;
                res |= ((top * (256 - wy) + bot * wy + 32768) >> 16) << s;
            }
            o[x] = (u32)res;
        }
    }
}

void aspectRect(int aspect, int w, int h, int& x, int& y, int& cw, int& ch)
{
    int aw = w, ah = h;
    switch (aspect)
    {
    case kAspect1x1: aw = 1; ah = 1; break;
    case kAspect4x3: aw = 4; ah = 3; break;
    case kAspect3x4: aw = 3; ah = 4; break;
    case kAspect16x9: aw = 16; ah = 9; break;
    case kAspect9x16: aw = 9; ah = 16; break;
    default: break;      // free and original: the whole picture
    }
    if ((i64)w * ah > (i64)h * aw) { ch = h; cw = (int)((i64)h * aw / ah); }
    else { cw = w; ch = (int)((i64)w * ah / aw); }
    x = (w - cw) / 2; y = (h - ch) / 2;
}

// ---- recipe
void clearRecipe(EditRecipe& r)
{
    memset(&r, 0, sizeof r);
    clearAdjust(r.adj); clearMix(r.mix);
    r.cropW = 10000; r.cropH = 10000;
}

bool recipeIsIdentity(const EditRecipe& r)
{
    return isIdentity(r.adj) && mixIsIdentity(r.mix) && !r.look && !r.cropX && !r.cropY &&
           r.cropW == 10000 && r.cropH == 10000 && !(r.quarterTurns & 3) && !r.straightenTenths && !r.flip;
}

void pasteRecipe(const EditRecipe& from, EditRecipe& to)
{
    to.adj = from.adj; to.mix = from.mix; to.look = from.look;
}

static const u32 kRecipeMagic = 0x54444547;  // "GEDT"

static u8* putI(u8* p, int v) { wr32le(p, (u32)v); return p + 4; }
static const u8* getI(const u8* p, int& v) { v = (int)rd32le(p); return p + 4; }
static u8* putCurve(u8* p, const Curve& c)
{
    *p++ = (u8)c.n;
    for (int i = 0; i < c.n; i++) { *p++ = c.x[i]; *p++ = c.y[i]; }
    return p;
}

int saveRecipe(const EditRecipe& r, u8* buf)
{
    u8* p = buf;
    p = putI(p, (int)kRecipeMagic); p = putI(p, 1);
    const Adjust& a = r.adj;
    int ints[] = { a.brightness, a.contrast, a.saturation, a.warmth, a.tint, a.exposure, a.highlights,
                   a.shadows, a.vibrance, a.vignette, a.sharpen, r.look, r.cropX, r.cropY, r.cropW, r.cropH,
                   r.quarterTurns, r.straightenTenths, r.flip, r.aspect };
    for (unsigned i = 0; i < sizeof ints / sizeof ints[0]; i++) p = putI(p, ints[i]);
    for (int k = 0; k < kMixBands; k++) { *p++ = (u8)(i8)r.mix.hue[k]; *p++ = (u8)(i8)r.mix.sat[k]; *p++ = (u8)(i8)r.mix.lum[k]; }
    p = putCurve(p, a.curveRgb); p = putCurve(p, a.curveR); p = putCurve(p, a.curveG); p = putCurve(p, a.curveB);
    u64 sum = fnv64(buf, (int)(p - buf), 0);
    wr64le(p, sum); p += 8;
    return (int)(p - buf);
}

static bool getCurve(const u8*& p, const u8* end, Curve& c)
{
    if (p >= end) return false;
    int n = *p++;
    if (n > kCurveMaxPoints || p + 2 * n > end) return false;
    c.n = 0;
    for (int i = 0; i < n; i++) { c.x[i] = *p++; c.y[i] = *p++; }
    for (int i = 1; i < n; i++) if (c.x[i] <= c.x[i - 1]) return false;
    c.n = n;
    return true;
}

static int lim100(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

bool loadRecipe(const u8* buf, int len, EditRecipe& r)
{
    if (len < 16 || len > kRecipeMaxBytes) return false;
    if (rd64le(buf + len - 8) != fnv64(buf, len - 8, 0)) return false;
    const u8* p = buf;
    const u8* end = buf + len - 8;
    int magic, ver;
    p = getI(p, magic); p = getI(p, ver);
    if ((u32)magic != kRecipeMagic || ver != 1) return false;
    if (p + 20 * 4 + kMixBands * 3 > end) return false;
    EditRecipe t; clearRecipe(t);
    Adjust& a = t.adj;
    int* f[] = { &a.brightness, &a.contrast, &a.saturation, &a.warmth, &a.tint, &a.exposure, &a.highlights,
                 &a.shadows, &a.vibrance, &a.vignette, &a.sharpen, &t.look, &t.cropX, &t.cropY, &t.cropW, &t.cropH,
                 &t.quarterTurns, &t.straightenTenths, &t.flip, &t.aspect };
    for (unsigned i = 0; i < sizeof f / sizeof f[0]; i++) p = getI(p, *f[i]);
    for (int k = 0; k < kMixBands; k++) { t.mix.hue[k] = (i8)*p++; t.mix.sat[k] = (i8)*p++; t.mix.lum[k] = (i8)*p++; }
    if (!getCurve(p, end, a.curveRgb) || !getCurve(p, end, a.curveR) || !getCurve(p, end, a.curveG) || !getCurve(p, end, a.curveB)) return false;
    if (p != end) return false;
    // keep every value in range so a damaged file can't do harm
    int* adjs[] = { &a.brightness, &a.contrast, &a.saturation, &a.warmth, &a.tint, &a.highlights, &a.shadows, &a.vibrance, &a.vignette, &a.sharpen };
    for (unsigned i = 0; i < sizeof adjs / sizeof adjs[0]; i++) *adjs[i] = lim100(*adjs[i], -100, 100);
    a.exposure = lim100(a.exposure, -200, 200);
    for (int k = 0; k < kMixBands; k++) { t.mix.hue[k] = lim100(t.mix.hue[k], -100, 100); t.mix.sat[k] = lim100(t.mix.sat[k], -100, 100); t.mix.lum[k] = lim100(t.mix.lum[k], -100, 100); }
    t.look = lim100(t.look, 0, kLookCount - 1);
    t.cropX = lim100(t.cropX, 0, 9999); t.cropY = lim100(t.cropY, 0, 9999);
    t.cropW = lim100(t.cropW, 1, 10000 - t.cropX); t.cropH = lim100(t.cropH, 1, 10000 - t.cropY);
    t.quarterTurns &= 3; t.straightenTenths = lim100(t.straightenTenths, -450, 450);
    t.flip = lim100(t.flip, 0, 3); t.aspect = lim100(t.aspect, 0, kAspectCount - 1);
    r = t;
    return true;
}

}  // namespace gl
