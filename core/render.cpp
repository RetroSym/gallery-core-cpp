#include "render.h"
#include <math.h>
#include <string.h>

namespace gl {

static int turns(const EditRecipe& r) { return r.quarterTurns & 3; }

static void turnedSize(const EditRecipe& r, int w, int h, int& rw, int& rh)
{
    if (turns(r) & 1) { rw = h; rh = w; } else { rw = w; rh = h; }
}

static void cropPixels(const EditRecipe& r, int rw, int rh, double& x, double& y, double& cw, double& ch)
{
    int cx = r.cropX, cy = r.cropY, w = r.cropW, h = r.cropH;
    if (w <= 0 || h <= 0 || w > 10000 || h > 10000) { cx = cy = 0; w = h = 10000; }
    if (cx < 0) cx = 0;
    if (cy < 0) cy = 0;
    if (cx + w > 10000) cx = 10000 - w;
    if (cy + h > 10000) cy = 10000 - h;
    x = (double)cx * rw / 10000.0; y = (double)cy * rh / 10000.0;
    cw = (double)w * rw / 10000.0; ch = (double)h * rh / 10000.0;
}

void recipeOutSize(const EditRecipe& r, int w, int h, int& ow, int& oh)
{
    int rw, rh;
    turnedSize(r, w, h, rw, rh);
    double x, y, cw, ch;
    cropPixels(r, rw, rh, x, y, cw, ch);
    ow = (int)(cw + 0.5); oh = (int)(ch + 0.5);
    if (ow < 1) ow = 1;
    if (oh < 1) oh = 1;
}

static int clampAdd(int a, int b, int lo, int hi) { int v = a + b; return v < lo ? lo : (v > hi ? hi : v); }

void effectiveAdjust(const EditRecipe& r, const u32* hist, Adjust& out, int& mono)
{
    Adjust look;
    lookAdjust(r.look, hist, look, mono);
    out = r.adj;
    out.brightness = clampAdd(look.brightness, r.adj.brightness, -100, 100);
    out.contrast = clampAdd(look.contrast, r.adj.contrast, -100, 100);
    out.saturation = clampAdd(look.saturation, r.adj.saturation, -100, 100);
    out.warmth = clampAdd(look.warmth, r.adj.warmth, -100, 100);
    out.tint = clampAdd(look.tint, r.adj.tint, -100, 100);
    out.exposure = clampAdd(look.exposure, r.adj.exposure, -200, 200);
    out.highlights = clampAdd(look.highlights, r.adj.highlights, -100, 100);
    out.shadows = clampAdd(look.shadows, r.adj.shadows, -100, 100);
    out.vibrance = clampAdd(look.vibrance, r.adj.vibrance, -100, 100);
    out.vignette = clampAdd(look.vignette, r.adj.vignette, -100, 100);
    out.sharpen = clampAdd(look.sharpen, r.adj.sharpen, 0, 100);
}

bool Renderer::start(const Image& src, const EditRecipe& r, const Image& out, const u32* hist,
                     bool geometry, bool colour)
{
    m_done = true;
    if (!src.px || !out.px || src.w <= 0 || src.h <= 0 || out.w <= 0 || out.h <= 0) return false;
    m_src = src; m_out = out; m_r = r;
    m_geom = geometry; m_colour = colour;
    m_y = 0; m_sy = 0;
    if (!geometry && (src.w != out.w || src.h != out.h)) return false;
    if (geometry)
    {
        // output pixel centre (x+0.5, y+0.5) -> crop space -> straighten -> turns -> flip -> source
        int rw, rh;
        turnedSize(r, src.w, src.h, rw, rh);
        double cx, cy, cw, ch;
        cropPixels(r, rw, rh, cx, cy, cw, ch);
        double kx = cw / out.w, ky = ch / out.h;
        // p_turned = M_st * (crop point - centre) + centre
        int t10 = r.straightenTenths < -450 ? -450 : (r.straightenTenths > 450 ? 450 : r.straightenTenths);
        double a = t10 * 3.14159265358979 / 1800.0;
        double z = straightenZoom(rw, rh, t10);
        double cs = cos(a) / z, sn = sin(a) / z;
        // crop point: X = cx + (x+0.5)*kx ; Y = cy + (y+0.5)*ky
        // turned point: tx = cs*(X-rw/2) + sn*(Y-rh/2) + rw/2 ; ty = -sn*(X-rw/2) + cs*(Y-rh/2) + rh/2
        // as affine in (x, y): t = T * (x, y) + t0
        double txx = cs * kx, txy = sn * ky, tyx = -sn * kx, tyy = cs * ky;
        double X0 = cx + 0.5 * kx - rw / 2.0, Y0 = cy + 0.5 * ky - rh / 2.0;
        double tx0 = cs * X0 + sn * Y0 + rw / 2.0, ty0 = -sn * X0 + cs * Y0 + rh / 2.0;
        // turned -> flipped source F (size fw x fh = src size): continuous coordinates
        double fw = src.w, fh = src.h;
        double fxx, fxy, fx0, fyx, fyy, fy0;   // f = M * (tx, ty) + f0
        switch (turns(r))
        {
        case 1:  fxx = 0; fxy = 1; fx0 = 0;   fyx = -1; fyy = 0; fy0 = fh; break;   // fx = ty, fy = fh - tx
        case 2:  fxx = -1; fxy = 0; fx0 = fw; fyx = 0; fyy = -1; fy0 = fh; break;
        case 3:  fxx = 0; fxy = -1; fx0 = fw; fyx = 1; fyy = 0; fy0 = 0;  break;   // fx = fw - ty, fy = tx
        default: fxx = 1; fxy = 0; fx0 = 0;   fyx = 0; fyy = 1; fy0 = 0;  break;
        }
        if (r.flip) { fxx = -fxx; fxy = -fxy; fx0 = fw - fx0; }
        // compose, and move from continuous to pixel-centre coordinates (-0.5)
        double ax = fxx * txx + fxy * tyx, bx = fxx * txy + fxy * tyy, c0x = fxx * tx0 + fxy * ty0 + fx0 - 0.5;
        double ay = fyx * txx + fyy * tyx, by = fyx * txy + fyy * tyy, c0y = fyx * tx0 + fyy * ty0 + fy0 - 0.5;
        m_ax = (i64)floor(ax * 65536.0 + 0.5); m_bx = (i64)floor(bx * 65536.0 + 0.5); m_cx = (i64)floor(c0x * 65536.0 + 0.5);
        m_ay = (i64)floor(ay * 65536.0 + 0.5); m_by = (i64)floor(by * 65536.0 + 0.5); m_cy = (i64)floor(c0y * 65536.0 + 0.5);
    }
    m_tableOn = false; m_mono = 0; m_vignette = 0; m_sharpen = 0;
    if (colour)
    {
        Adjust a;
        effectiveAdjust(r, hist, a, m_mono);
        m_vignette = a.vignette;
        m_sharpen = a.sharpen;
        Adjust noFx = a;
        noFx.vignette = 0; noFx.sharpen = 0;
        m_tableOn = !isIdentity(noFx);
        if (m_tableOn) buildTable(noFx, m_table);
    }
    if (m_sharpen)
    {
        m_prev.resize(out.w);
        if (m_prev.size() != out.w) return false;
    }
    m_done = false;
    return true;
}

void Renderer::geometryRows(int y0, int y1)
{
    const Image& s = m_src;
    i64 maxX = (i64)(s.w - 1) << 16, maxY = (i64)(s.h - 1) << 16;
    for (int y = y0; y < y1; y++)
    {
        u32* o = m_out.px + y * m_out.stride;
        i64 fx = m_bx * y + m_cx, fy = m_by * y + m_cy;
        for (int x = 0; x < m_out.w; x++, fx += m_ax, fy += m_ay)
        {
            i64 px = fx < 0 ? 0 : (fx > maxX ? maxX : fx);
            i64 py = fy < 0 ? 0 : (fy > maxY ? maxY : fy);
            int x0 = (int)(px >> 16), yy0 = (int)(py >> 16);
            int wx = (int)(px & 0xffff) >> 8, wy = (int)(py & 0xffff) >> 8;
            int x1 = x0 + 1 < s.w ? x0 + 1 : x0, yy1 = yy0 + 1 < s.h ? yy0 + 1 : yy0;
            const u32* r0 = s.px + yy0 * s.stride;
            const u32* r1 = s.px + yy1 * s.stride;
            u32 a = r0[x0], b = r0[x1], c = r1[x0], d = r1[x1];
            if (!wx && !wy) { o[x] = a & 0xffffff; continue; }
            int res = 0;
            for (int sh = 0; sh <= 16; sh += 8)
            {
                int top = ((a >> sh) & 255) * (256 - wx) + ((b >> sh) & 255) * wx;
                int bot = ((c >> sh) & 255) * (256 - wx) + ((d >> sh) & 255) * wx;
                res |= ((top * (256 - wy) + bot * wy + 32768) >> 16) << sh;
            }
            o[x] = (u32)res;
        }
    }
}

void Renderer::colourRows(int y0, int y1)
{
    if (m_tableOn) applyTable(m_out, m_table, y0, y1);
    applyMix(m_out, m_r.mix, y0, y1);
    applyMono(m_out, m_mono, y0, y1);
    if (m_vignette) applyVignette(m_out, m_vignette, m_out.w, m_out.h, 0, 0, y0, y1);
}

// sharpen rows y0..y1, whose neighbours above (saved copy) and below (still plain) are ready
void Renderer::sharpenRows(int y0, int y1, bool last)
{
    int n = y1 - y0;
    if (n <= 0) return;
    int w = m_out.w;
    m_tmpIn.resize((n + 2) * w);
    m_tmpOut.resize((n + 2) * w);
    if (m_tmpIn.size() != (n + 2) * w || m_tmpOut.size() != (n + 2) * w) return;   // out of memory: no sharpen
    u32* t = m_tmpIn.data();
    // row above: the saved plain copy, or the first row itself at the top
    memcpy(t, y0 > 0 ? m_prev.data() : m_out.px + y0 * m_out.stride, w * 4);
    for (int i = 0; i < n; i++) memcpy(t + (i + 1) * w, m_out.px + (y0 + i) * m_out.stride, w * 4);
    int below = last || y1 >= m_out.h ? y1 - 1 : y1;
    memcpy(t + (n + 1) * w, m_out.px + below * m_out.stride, w * 4);
    // keep the plain last row for the next strip
    memcpy(m_prev.data(), t + n * w, w * 4);
    Image in = { t, w, n + 2, w };
    Image out = { m_tmpOut.data(), w, n + 2, w };
    sharpen(in, out, m_sharpen);
    for (int i = 0; i < n; i++) memcpy(m_out.px + (y0 + i) * m_out.stride, m_tmpOut.data() + (i + 1) * w, w * 4);
}

bool Renderer::step(int rows)
{
    if (m_done) return true;
    if (rows < 1) rows = 1;
    if (m_y < m_out.h)
    {
        int y1 = m_y + rows < m_out.h ? m_y + rows : m_out.h;
        if (m_geom) geometryRows(m_y, y1);
        else if (m_src.px != m_out.px)
            for (int y = m_y; y < y1; y++) memcpy(m_out.px + y * m_out.stride, m_src.px + y * m_src.stride, m_out.w * 4);
        if (m_colour) colourRows(m_y, y1);
        // the previous strip can be sharpened now that its next row exists
        if (m_sharpen && m_sy < m_y) { sharpenRows(m_sy, m_y, false); m_sy = m_y; }
        m_y = y1;
        if (m_y < m_out.h) return false;
    }
    if (m_sharpen && m_sy < m_out.h) { sharpenRows(m_sy, m_out.h, true); m_sy = m_out.h; }
    m_done = true;
    m_tmpIn.clear();
    m_tmpOut.clear();
    return true;
}

int Renderer::progress() const
{
    if (m_done) return 1000;
    return m_out.h ? (int)((i64)m_y * 1000 / m_out.h) : 0;
}

}  // namespace gl
