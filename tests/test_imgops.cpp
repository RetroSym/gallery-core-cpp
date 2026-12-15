#include "check.h"
#include "../core/imgops.h"
#include <stdlib.h>
#include <string.h>
using namespace gl;

static u32 px(int r, int g, int b) { return ((u32)r << 16) | ((u32)g << 8) | (u32)b; }

int main()
{
    // 3x2 image with distinct pixels
    u32 a[6] = { 1, 2, 3, 4, 5, 6 };   // row0: 1 2 3, row1: 4 5 6
    Image in = { a, 3, 2, 3 };
    u32 o[6];
    Image out = { o, 0, 0, 2 };
    rotate(in, out, 90);               // clockwise: rows become 4 1 / 5 2 / 6 3
    CHECK_INT(out.w, 2); CHECK_INT(out.h, 3);
    CHECK_INT(o[0], 4); CHECK_INT(o[1], 1); CHECK_INT(o[2], 5); CHECK_INT(o[5], 3);
    out.stride = 2;
    rotate(in, out, 270);              // 3 6 / 2 5 / 1 4
    CHECK_INT(o[0], 3); CHECK_INT(o[1], 6); CHECK_INT(o[4], 1); CHECK_INT(o[5], 4);
    out.stride = 3;
    rotate(in, out, 180);              // 6 5 4 / 3 2 1
    CHECK_INT(o[0], 6); CHECK_INT(o[5], 1); CHECK_INT(out.w, 3);
    out.stride = 2;
    rotate(in, out, -90);              // same as 270
    CHECK_INT(o[0], 3);
    CHECK_INT(out.w, 2);

    u32 f[6] = { 1, 2, 3, 4, 5, 6 };
    Image fi = { f, 3, 2, 3 };
    flipH(fi); CHECK_INT(f[0], 3); CHECK_INT(f[2], 1); CHECK_INT(f[4], 5);
    flipV(fi); CHECK_INT(f[0], 6); CHECK_INT(f[5], 1);

    int deg; bool mir;
    orientationOps(6, deg, mir); CHECK_INT(deg, 90); CHECK(!mir);
    orientationOps(8, deg, mir); CHECK_INT(deg, 270);
    orientationOps(2, deg, mir); CHECK_INT(deg, 0); CHECK(mir);
    orientationOps(0, deg, mir); CHECK_INT(deg, 0); CHECK(!mir);

    int x = -5, y = 2, w = 20, h = 100;
    CHECK(clampRect(10, 10, x, y, w, h));
    CHECK_INT(x, 0); CHECK_INT(w, 10); CHECK_INT(h, 8);
    x = 12; y = 0; w = 3; h = 3;
    CHECK(!clampRect(10, 10, x, y, w, h));

    // scale: flat colour stays flat; 2x down of a 2-colour checker gives the mean
    {
        static u32 big[64 * 64];
        for (int i = 0; i < 64 * 64; i++) big[i] = ((i / 64 + i % 64) & 1) ? px(200, 100, 0) : px(0, 100, 200);
        Image bi = { big, 64, 64, 64 };
        u32 sm[32 * 32];
        Image so = { sm, 32, 32, 32 };
        scaleBilinear(bi, 0, 0, 64, 64, so);
        u32 c = sm[5 * 32 + 5];
        CHECK(abs((int)((c >> 16) & 255) - 100) <= 2);
        CHECK(abs((int)(c & 255) - 100) <= 2);
        // up-scale a crop of a flat area
        for (int i = 0; i < 64 * 64; i++) big[i] = px(10, 20, 30);
        u32 up[100 * 50];
        Image uo = { up, 100, 50, 100 };
        scaleBilinear(bi, 10, 10, 20, 10, uo);
        CHECK_INT(up[0], px(10, 20, 30)); CHECK_INT(up[100 * 50 - 1], px(10, 20, 30));
    }

    // tables: identity leaves pixels alone
    {
        Adjust ad; clearAdjust(ad);
        CHECK(isIdentity(ad));
        ColorTable t; buildTable(ad, t);
        bool same = true;
        for (int i = 0; i < 256; i++) if (t.r[i] != i || t.g[i] != i || t.b[i] != i) same = false;
        CHECK(same);
        CHECK_INT(t.sat, 256);
        u32 p[2] = { px(12, 200, 99), px(255, 0, 128) };
        Image pi = { p, 2, 1, 2 };
        applyTable(pi, t, 0, 1);
        CHECK_INT(p[0], px(12, 200, 99)); CHECK_INT(p[1], px(255, 0, 128));
        // brightness up raises mid grey, stays monotonic and clamped
        ad.brightness = 50; buildTable(ad, t);
        CHECK(t.r[128] > 150);
        bool mono = true;
        for (int i = 1; i < 256; i++) if (t.r[i] < t.r[i - 1]) mono = false;
        CHECK(mono);
        CHECK_INT(t.r[255], 255);
        // contrast: mid stays, ends spread
        clearAdjust(ad); ad.contrast = 50; buildTable(ad, t);
        CHECK(abs(t.g[128] - 128) <= 1);
        CHECK(t.g[64] < 64 && t.g[192] > 192);
        // warmth: red up, blue down
        clearAdjust(ad); ad.warmth = 100; buildTable(ad, t);
        CHECK(t.r[100] > 100 && t.b[100] < 100);
        // saturation -100: grey
        clearAdjust(ad); ad.saturation = -100; buildTable(ad, t);
        p[0] = px(200, 50, 50);
        applyTable(pi, t, 0, 1);
        CHECK(((p[0] >> 16) & 255) == ((p[0] >> 8) & 255) && ((p[0] >> 8) & 255) == (p[0] & 255));
        // out-of-range values are limited
        clearAdjust(ad); ad.exposure = 1000; buildTable(ad, t);      // limited to +2 stops
        CHECK_INT(t.r[63], 252); CHECK_INT(t.r[64], 255);
        clearAdjust(ad); ad.exposure = 100; buildTable(ad, t);       // +1 stop doubles
        CHECK_INT(t.r[100], 200);
        clearAdjust(ad); ad.exposure = -100; buildTable(ad, t);      // -1 stop halves
        CHECK_INT(t.r[200], 100);
        clearAdjust(ad); ad.exposure = 84; buildTable(ad, t);        // +0.84 stop = x1.79
        CHECK(abs(t.r[100] - 179) <= 1);
        clearAdjust(ad); ad.exposure = -250; buildTable(ad, t);      // limited to -2 stops
        CHECK_INT(t.r[200], 50);
        // curves: straight line when empty or only end points
        {
            Curve cv; clearCurve(cv);
            u8 lut[256]; curveTable(cv, lut);
            bool id = true; for (int i = 0; i < 256; i++) if (lut[i] != i) id = false;
            CHECK(id);
            // one point lifting the mid: passes through it, stays monotonic, ends fixed
            CHECK(addCurvePoint(cv, 128, 170));
            curveTable(cv, lut);
            CHECK_INT(lut[128], 170); CHECK_INT(lut[0], 0); CHECK_INT(lut[255], 255);
            bool mono = true; for (int i = 1; i < 256; i++) if (lut[i] < lut[i - 1]) mono = false;
            CHECK(mono);
            // S curve: darker shadows, brighter highlights, no overshoot
            clearCurve(cv); addCurvePoint(cv, 192, 220); addCurvePoint(cv, 64, 40);
            CHECK_INT(cv.x[0], 64);
            curveTable(cv, lut);
            CHECK_INT(lut[64], 40); CHECK_INT(lut[192], 220);
            CHECK(lut[32] < 32 && lut[224] > 224);
            mono = true; for (int i = 1; i < 256; i++) if (lut[i] < lut[i - 1]) mono = false;
            CHECK(mono);
            // same x replaces; moved end points; full list refuses more
            addCurvePoint(cv, 64, 50); CHECK_INT(cv.n, 2); CHECK_INT(cv.y[0], 50);
            clearCurve(cv); addCurvePoint(cv, 0, 30); addCurvePoint(cv, 255, 200);
            curveTable(cv, lut); CHECK_INT(lut[0], 30); CHECK_INT(lut[255], 200);
            CHECK(abs(lut[128] - 115) <= 1);
            clearCurve(cv);
            for (int i = 0; i < kCurveMaxPoints; i++) addCurvePoint(cv, i * 10 + 5, i * 10 + 5);
            CHECK(!addCurvePoint(cv, 250, 250));
            // inverted curve (negative) works and is monotonic down
            clearCurve(cv); addCurvePoint(cv, 0, 255); addCurvePoint(cv, 255, 0);
            curveTable(cv, lut); CHECK_INT(lut[0], 255); CHECK_INT(lut[255], 0); CHECK(abs(lut[100] - 155) <= 1);
            // curve inside the table, red only
            Adjust c2; clearAdjust(c2);
            addCurvePoint(c2.curveR, 128, 200);
            CHECK(!isIdentity(c2));
            buildTable(c2, t);
            CHECK_INT(t.r[128], 200); CHECK_INT(t.g[128], 128);
        }
    }

    // vignette: centre unchanged, corner darker; works per strip
    {
        static u32 v[40 * 40];
        for (int i = 0; i < 40 * 40; i++) v[i] = px(200, 200, 200);
        Image vi = { v, 40, 40, 40 };
        applyVignette(vi, 100, 40, 40, 0, 0, 0, 20);
        applyVignette(vi, 100, 40, 40, 0, 0, 20, 40);
        CHECK(((v[20 * 40 + 20] >> 16) & 255) >= 198);
        CHECK(((v[0] >> 16) & 255) < 100);
        CHECK_INT(v[0], v[39 * 40 + 39]);
    }

    // sharpen: flat stays flat, an edge gains contrast
    {
        u32 s[9 * 3], d[9 * 3];
        for (int i = 0; i < 27; i++) s[i] = (i % 9) < 4 ? px(50, 50, 50) : px(150, 150, 150);
        Image si = { s, 9, 3, 9 }, di = { d, 0, 0, 9 };
        sharpen(si, di, 100);
        CHECK_INT(d[9 + 0], px(50, 50, 50));
        CHECK(((d[9 + 3] >> 16) & 255) < 50);
        CHECK(((d[9 + 4] >> 16) & 255) > 150);
    }

    // auto: a dull, dark picture gets more contrast and brightness
    {
        u32 hist[256]; memset(hist, 0, sizeof hist);
        for (int i = 40; i < 110; i++) hist[i] = 100;
        Adjust ad; autoAdjust(hist, ad);
        CHECK(ad.contrast > 30);
        CHECK(ad.brightness > 0);
        u32 empty[256]; memset(empty, 0, sizeof empty);
        autoAdjust(empty, ad); CHECK(isIdentity(ad));
        int mono;
        lookAdjust(kLookMono, 0, ad, mono); CHECK_INT(mono, 1);
        lookAdjust(kLookAuto, hist, ad, mono); CHECK(ad.contrast > 30); CHECK_INT(mono, 0);
        CHECK_STR(lookName(kLookSepia), "Sepia");
        u32 g[1] = { px(100, 150, 200) };
        Image gi = { g, 1, 1, 1 };
        applyMono(gi, 2, 0, 1);
        CHECK(((g[0] >> 16) & 255) > (g[0] & 255));
        // histogram counts every sampled pixel
        static u32 hp[16 * 16];
        for (int i = 0; i < 256; i++) hp[i] = px(255, 255, 255);
        Image hi = { hp, 16, 16, 16 };
        histogram(hi, hist, 2);
        CHECK_INT(hist[255], 64);
    }

    // colour mix: red band hue shift moves red toward orange/yellow, leaves blue and grey alone
    {
        ColorMix m; clearMix(m);
        CHECK(mixIsIdentity(m));
        u32 q[3] = { px(220, 30, 30), px(30, 30, 220), px(120, 120, 120) };
        Image qi = { q, 3, 1, 3 };
        m.hue[kMixRed] = 100;
        applyMix(qi, m, 0, 1);
        CHECK(((q[0] >> 8) & 255) > 60);                 // green rises: red turns orange
        CHECK_INT(q[1], px(30, 30, 220));
        CHECK_INT(q[2], px(120, 120, 120));
        // saturation -100 on blue makes it grey-ish
        clearMix(m); m.sat[kMixBlue] = -100;
        q[1] = px(30, 30, 220);
        applyMix(qi, m, 0, 1);
        int r1 = (q[1] >> 16) & 255, b1 = q[1] & 255;
        CHECK(b1 - r1 < 10);
        // luminance up on green
        clearMix(m); m.lum[kMixGreen] = 100;
        u32 gq[1] = { px(30, 150, 30) };
        Image gqi = { gq, 1, 1, 1 };
        applyMix(gqi, m, 0, 1);
        CHECK(((gq[0] >> 8) & 255) > 170);
        // zero mix keeps exact pixels
        clearMix(m);
        u32 z[1] = { px(201, 99, 13) };
        Image zi = { z, 1, 1, 1 };
        applyMix(zi, m, 0, 1);
        CHECK_INT(z[0], px(201, 99, 13));
        // a small change keeps the hue round trip close (HSV maths)
        clearMix(m); m.lum[kMixYellow] = 1;
        z[0] = px(200, 180, 40);
        applyMix(zi, m, 0, 1);
        CHECK(abs((int)((z[0] >> 16) & 255) - 200) <= 3 && abs((int)((z[0] >> 8) & 255) - 180) <= 3 && abs((int)(z[0] & 255) - 40) <= 3);
    }
    // straighten
    {
        CHECK(straightenZoom(400, 300, 0) == 1.0);
        double z = straightenZoom(400, 300, 100);         // 10 degrees
        CHECK(z > 1.2 && z < 1.4);
        static u32 sq[40 * 30], so[40 * 30];
        for (int i = 0; i < 40 * 30; i++) sq[i] = px(10, 200, 30);
        Image si = { sq, 40, 30, 40 }, sout = { so, 0, 0, 40 };
        straighten(si, sout, 150);
        CHECK_INT(sout.w, 40);
        CHECK_INT(so[0], px(10, 200, 30));               // no empty corners
        CHECK_INT(so[40 * 30 - 1], px(10, 200, 30));
        // zero angle copies
        for (int i = 0; i < 40 * 30; i++) sq[i] = (u32)i;
        straighten(si, sout, 0);
        CHECK_INT(so[0], 0); CHECK_INT(so[41], 41); CHECK_INT(so[40 * 30 - 1], 40 * 30 - 1);
    }
    // crop shapes
    {
        int x, y, w, h;
        aspectRect(kAspect1x1, 400, 300, x, y, w, h);
        CHECK_INT(w, 300); CHECK_INT(h, 300); CHECK_INT(x, 50); CHECK_INT(y, 0);
        aspectRect(kAspect16x9, 400, 300, x, y, w, h);
        CHECK_INT(w, 400); CHECK_INT(h, 225); CHECK_INT(y, 37);
        aspectRect(kAspect9x16, 7152, 5368, x, y, w, h);
        CHECK_INT(h, 5368); CHECK_INT(w, 3019);
        aspectRect(kAspectFree, 10, 20, x, y, w, h);
        CHECK_INT(w, 10); CHECK_INT(h, 20);
    }
    // recipe round trip, paste, damage
    {
        EditRecipe r; clearRecipe(r);
        CHECK(recipeIsIdentity(r));
        r.adj.exposure = 84; r.adj.vignette = 95; r.adj.tint = -11; r.mix.hue[kMixAqua] = -40; r.look = kLookWarm;
        addCurvePoint(r.adj.curveG, 100, 140);
        r.cropX = 500; r.cropW = 9000; r.quarterTurns = 1; r.straightenTenths = -25; r.aspect = kAspect4x3;
        CHECK(!recipeIsIdentity(r));
        u8 buf[kRecipeMaxBytes];
        int n = saveRecipe(r, buf);
        CHECK(n > 16 && n <= kRecipeMaxBytes);
        EditRecipe b;
        CHECK(loadRecipe(buf, n, b));
        CHECK_INT(b.adj.exposure, 84); CHECK_INT(b.adj.tint, -11); CHECK_INT(b.mix.hue[kMixAqua], -40);
        CHECK_INT(b.adj.curveG.n, 1); CHECK_INT(b.adj.curveG.y[0], 140);
        CHECK_INT(b.cropX, 500); CHECK_INT(b.quarterTurns, 1); CHECK_INT(b.straightenTenths, -25); CHECK_INT(b.look, kLookWarm);
        buf[10] ^= 4;
        CHECK(!loadRecipe(buf, n, b));
        CHECK(!loadRecipe(buf, 8, b));
        EditRecipe tgt; clearRecipe(tgt); tgt.cropY = 1234;
        pasteRecipe(r, tgt);
        CHECK_INT(tgt.adj.exposure, 84); CHECK_INT(tgt.cropY, 1234); CHECK_INT(tgt.cropX, 0);
    }
    // 16-bit (565) pictures: orientation matches the 32-bit path, scaling matches too
    {
        const int W5 = 5, H5 = 3;
        u32 a32[W5 * H5];
        u16 a16[W5 * H5];
        for (int i = 0; i < W5 * H5; i++) { a32[i] = (u32)(i * 7 + 1); a16[i] = (u16)(i * 7 + 1); }
        for (int o = 1; o <= 8; o++)
        {
            int deg = 0;
            bool mir = false;
            orientationOps(o, deg, mir);
            bool sw = deg == 90 || deg == 270;
            u32 m32[W5 * H5], r32[W5 * H5];
            for (int i = 0; i < W5 * H5; i++) m32[i] = a32[i];
            Image in32 = { m32, W5, H5, W5 };
            if (mir) flipH(in32);
            Image out32 = { r32, sw ? H5 : W5, sw ? W5 : H5, sw ? H5 : W5 };
            if (deg) rotate(in32, out32, deg);
            else for (int i = 0; i < W5 * H5; i++) r32[i] = m32[i];
            u16 r16[W5 * H5];
            Image565 i16 = { a16, W5, H5, W5 };
            Image565 o16 = { r16, out32.w, out32.h, out32.w };
            orient565(i16, o16, o);
            int bad = 0;
            for (int i = 0; i < W5 * H5; i++) if (r16[i] != (u16)r32[i]) bad++;
            CHECK_INT(bad, 0);
        }
        // scaling: same result as the 32-bit scaler on the expanded picture
        u16 g16[8 * 6];
        u32 g32[8 * 6];
        for (int i = 0; i < 48; i++)
        {
            u16 v = (u16)(((i * 3) & 31) << 11 | ((i * 5) & 63) << 5 | ((i * 7) & 31));
            g16[i] = v;
            u32 r = (v >> 11) & 31, g = (v >> 5) & 63, b = v & 31;
            g32[i] = ((r << 3 | r >> 2) << 16) | ((g << 2 | g >> 4) << 8) | (b << 3 | b >> 2);
        }
        Image565 s16 = { g16, 8, 6, 8 };
        Image s32 = { g32, 8, 6, 8 };
        u32 o1[5 * 4], o2[5 * 4];
        Image d1 = { o1, 5, 4, 5 }, d2 = { o2, 5, 4, 5 };
        scaleBilinear565(s16, 1, 1, 6, 5, d1);
        scaleBilinear(s32, 1, 1, 6, 5, d2);
        int bad = 0;
        for (int i = 0; i < 20; i++) if (o1[i] != o2[i]) bad++;
        CHECK_INT(bad, 0);
        // pure white and pure red come out exact
        u16 wr[2] = { 0xFFFF, 0xF800 };
        Image565 w16 = { wr, 2, 1, 2 };
        u32 wo[2];
        Image wd = { wo, 2, 1, 2 };
        scaleBilinear565(w16, 0, 0, 2, 1, wd);
        CHECK_INT((int)wo[0], 0xFFFFFF);
        CHECK_INT((int)wo[1], 0xFF0000);
    }
    TEST_DONE("imgops");
}
