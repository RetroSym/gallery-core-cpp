#include "check.h"
#include "../core/render.h"
#include <stdlib.h>
#include <string.h>
using namespace gl;

static u32 rnd(u32& s) { s = s * 1103515245u + 12345u; return (s >> 8) & 0xffffff; }

static void fill(u32* p, int n, u32 seed) { for (int i = 0; i < n; i++) p[i] = rnd(seed); }

static int maxDiff(const u32* a, const u32* b, int n)
{
    int m = 0;
    for (int i = 0; i < n; i++)
        for (int s = 0; s <= 16; s += 8)
        {
            int d = (int)((a[i] >> s) & 255) - (int)((b[i] >> s) & 255);
            if (d < 0) d = -d;
            if (d > m) m = d;
        }
    return m;
}

int main()
{
    const int W = 37, H = 23;
    u32* src = (u32*)malloc(W * H * 4);
    u32* out = (u32*)malloc(W * H * 4);
    u32* ref = (u32*)malloc(W * H * 4);
    fill(src, W * H, 7);
    Image s = { src, W, H, W };
    EditRecipe r;
    clearRecipe(r);
    int ow, oh;

    // identity: exact copy
    recipeOutSize(r, W, H, ow, oh);
    CHECK_INT(ow, W); CHECK_INT(oh, H);
    Image o = { out, W, H, W };
    Renderer rd;
    CHECK(rd.start(s, r, o, 0));
    CHECK(!rd.done());
    rd.run();
    CHECK(rd.done());
    CHECK_INT(rd.progress(), 1000);
    CHECK(memcmp(src, out, W * H * 4) == 0);

    // quarter turns match rotate()
    for (int q = 1; q <= 3; q++)
    {
        r.quarterTurns = q;
        recipeOutSize(r, W, H, ow, oh);
        CHECK_INT(ow, q == 2 ? W : H);
        Image o2 = { out, ow, oh, ow };
        Image rf = { ref, 0, 0, ow };
        rotate(s, rf, q * 90);
        rd.start(s, r, o2, 0);
        rd.run();
        CHECK(memcmp(out, ref, ow * oh * 4) == 0);
    }
    // flip matches flipH; flip + 1 turn = flipH then rotate 90
    r.quarterTurns = 0; r.flip = 1;
    memcpy(ref, src, W * H * 4);
    Image rf = { ref, W, H, W };
    flipH(rf);
    rd.start(s, r, o, 0); rd.run();
    CHECK(memcmp(out, ref, W * H * 4) == 0);
    {
        u32* t = (u32*)malloc(W * H * 4);
        Image ti = { t, 0, 0, H };
        rotate(rf, ti, 90);
        r.quarterTurns = 1;
        Image o2 = { out, H, W, H };
        rd.start(s, r, o2, 0); rd.run();
        CHECK(memcmp(out, t, W * H * 4) == 0);
        free(t);
    }
    // crop: exact sub-rectangle at pixel boundaries (W=37 -> use 10000*k/37 rounding check)
    clearRecipe(r);
    {
        // a 20x10 crop of a 40x20 image at (10, 5)
        u32* big = (u32*)malloc(40 * 20 * 4);
        fill(big, 800, 3);
        Image bi = { big, 40, 20, 40 };
        r.cropX = 2500; r.cropY = 2500; r.cropW = 5000; r.cropH = 5000;
        recipeOutSize(r, 40, 20, ow, oh);
        CHECK_INT(ow, 20); CHECK_INT(oh, 10);
        Image o2 = { out, 20, 10, 20 };
        rd.start(bi, r, o2, 0); rd.run();
        int bad = 0;
        for (int y = 0; y < 10; y++) for (int x = 0; x < 20; x++) if (out[y * 20 + x] != big[(y + 5) * 40 + x + 10]) bad++;
        CHECK_INT(bad, 0);
        // scale down 2x: each output pixel is the average of a 2x2 block centre (bilinear at half)
        r.cropX = 0; r.cropY = 0; r.cropW = 10000; r.cropH = 10000;
        Image o3 = { out, 20, 10, 20 };
        rd.start(bi, r, o3, 0); rd.run();
        int worst = 0;
        for (int y = 0; y < 10; y++) for (int x = 0; x < 20; x++)
        {
            u32 a = big[(2 * y) * 40 + 2 * x], b = big[(2 * y) * 40 + 2 * x + 1], c = big[(2 * y + 1) * 40 + 2 * x], d = big[(2 * y + 1) * 40 + 2 * x + 1];
            for (int sh = 0; sh <= 16; sh += 8)
            {
                int avg = (((a >> sh) & 255) + ((b >> sh) & 255) + ((c >> sh) & 255) + ((d >> sh) & 255) + 2) / 4;
                int got = (out[y * 20 + x] >> sh) & 255;
                int dd = got > avg ? got - avg : avg - got;
                if (dd > worst) worst = dd;
            }
        }
        CHECK(worst <= 1);
        // a bad crop falls back to the whole picture
        r.cropW = 0;
        recipeOutSize(r, 40, 20, ow, oh);
        CHECK_INT(ow, 40); CHECK_INT(oh, 20);
        // a crop running off the edge is pulled back inside
        r.cropX = 9000; r.cropW = 5000;
        recipeOutSize(r, 40, 20, ow, oh);
        CHECK_INT(ow, 20);
        free(big);
    }
    // straighten: close to straighten() (different rounding paths)
    clearRecipe(r);
    {
        const int SW = 64, SH = 48;
        u32* g = (u32*)malloc(SW * SH * 4);
        u32* g2 = (u32*)malloc(SW * SH * 4);
        u32* g3 = (u32*)malloc(SW * SH * 4);
        // smooth gradient so small offsets give small differences
        for (int y = 0; y < SH; y++) for (int x = 0; x < SW; x++) g[y * SW + x] = ((u32)(x * 4) << 16) | ((u32)(y * 5) << 8) | (u32)((x + y) * 2);
        Image gi = { g, SW, SH, SW };
        Image go = { g2, SW, SH, SW };
        straighten(gi, go, 120);
        r.straightenTenths = 120;
        Image o2 = { g3, SW, SH, SW };
        rd.start(gi, r, o2, 0); rd.run();
        CHECK(maxDiff(g2, g3, SW * SH) <= 3);
        // no empty corners: the corner pixel comes from inside the picture (not the clamp edge)
        r.straightenTenths = -300;
        rd.start(gi, r, o2, 0); rd.run();
        CHECK(((g3[0] >> 16) & 255) > 0 || ((g3[0] >> 8) & 255) > 0);
        free(g); free(g2); free(g3);
    }
    // colour in strips = colour on the whole picture, for any strip size
    clearRecipe(r);
    r.adj.contrast = 30; r.adj.warmth = 20; r.adj.saturation = -15; r.adj.vignette = 40;
    r.mix.hue[kMixBlue] = 30; r.look = kLookVivid;
    {
        Adjust a; int mono;
        effectiveAdjust(r, 0, a, mono);
        CHECK_INT(a.contrast, 45);       // vivid 15 + 30
        CHECK_INT(a.saturation, 20);     // vivid 35 - 15
        CHECK_INT(a.vibrance, 20);
        CHECK_INT(mono, 0);
        // reference by hand
        memcpy(ref, src, W * H * 4);
        Image rr = { ref, W, H, W };
        Adjust t = a; t.vignette = 0; t.sharpen = 0;
        ColorTable tb; buildTable(t, tb);
        applyTable(rr, tb, 0, H);
        applyMix(rr, r.mix, 0, H);
        applyVignette(rr, a.vignette, W, H, 0, 0, 0, H);
        int strips[4] = { 1, 4, 7, 100 };
        for (int k = 0; k < 4; k++)
        {
            rd.start(s, r, o, 0);
            while (!rd.step(strips[k])) {}
            CHECK(memcmp(out, ref, W * H * 4) == 0);
        }
        // colour only from a geometry copy gives the same
        rd.start(s, r, o, 0, false, true); rd.run();
        CHECK(memcmp(out, ref, W * H * 4) == 0);
        // and in place
        memcpy(out, src, W * H * 4);
        rd.start(o, r, o, 0, false, true); rd.run();
        CHECK(memcmp(out, ref, W * H * 4) == 0);
        // geometry only leaves colours alone
        rd.start(s, r, o, 0, true, false); rd.run();
        CHECK(memcmp(out, src, W * H * 4) == 0);
    }
    // sharpen in strips = sharpen on the whole picture
    clearRecipe(r);
    r.adj.sharpen = 60;
    {
        Image rr = { ref, W, H, W };
        sharpen(s, rr, 60);
        int strips[5] = { 1, 2, 5, 22, 100 };
        for (int k = 0; k < 5; k++)
        {
            rd.start(s, r, o, 0);
            int guard = 0;
            while (!rd.step(strips[k]) && guard++ < 1000) {}
            CHECK(memcmp(out, ref, W * H * 4) == 0);
        }
    }
    // mono looks
    clearRecipe(r);
    r.look = kLookMono;
    rd.start(s, r, o, 0); rd.run();
    {
        int grey = 1;
        for (int i = 0; i < W * H; i++) { u32 c = out[i]; if (((c >> 16) & 255) != (c & 255) || ((c >> 8) & 255) != (c & 255)) grey = 0; }
        CHECK(grey);
    }
    // bad inputs
    Image none = { 0, 0, 0, 0 };
    CHECK(!rd.start(none, r, o, 0));
    CHECK(rd.done());
    CHECK(rd.step(5));
    Image small = { out, 5, 5, 5 };
    CHECK(!rd.start(s, r, small, 0, false, true));      // no geometry needs equal sizes
    free(src); free(out); free(ref);
    TEST_DONE("render");
}
