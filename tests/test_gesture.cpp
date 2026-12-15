#include "check.h"
#include "../core/gesture.h"
using namespace gl;

int main()
{
    // 38 MP 4:3 photo (7152x5368) on a 360x640 portrait screen
    ZoomState z;
    zoomInit(z, 360, 640, 7152, 5368);
    CHECK(zoomIsFit(z));
    int x, y, w, h;
    zoomRect(z, x, y, w, h);
    CHECK_INT(w, 360);
    CHECK(h >= 269 && h <= 271);
    CHECK_INT(x, 0);
    CHECK(y > 180 && y < 186);                 // centred vertically
    CHECK_INT(zoomReduction(z), 3);            // 1/8 decode is plenty at fit
    CHECK_INT(zoomEdge(z, 40), -1);            // at fit a drag right goes to the previous photo
    CHECK_INT(zoomEdge(z, -40), 1);

    // pinch 2x about the centre: the centre stays put
    i64 cx0, cy0;
    zoomToPicture(z, 180, 320, cx0, cy0);
    zoomBy(z, 2 * 65536, 180, 320);
    CHECK(!zoomIsFit(z));
    i64 cx1, cy1;
    zoomToPicture(z, 180, 320, cx1, cy1);
    CHECK(cx1 / 65536 == cx0 / 65536);
    CHECK(cy1 / 65536 == cy0 / 65536);
    zoomRect(z, x, y, w, h);
    CHECK(w >= 719 && w <= 721);
    CHECK_INT(zoomReduction(z), 3);            // 720/7152 still under 1/8 -> 1/8 ok

    // pinch about a corner point keeps that point under the finger
    zoomInit(z, 360, 640, 7152, 5368);
    zoomBy(z, 4 * 65536, 100, 300);
    i64 px, py;
    zoomToPicture(z, 100, 300, px, py);
    zoomBy(z, 65536 * 3 / 2, 100, 300);
    i64 qx, qy;
    zoomToPicture(z, 100, 300, qx, qy);
    CHECK(qx / 65536 - px / 65536 <= 1 && px / 65536 - qx / 65536 <= 1);

    // pan clamps at the picture edge
    zoomPan(z, 100000, 0);
    zoomRect(z, x, y, w, h);
    CHECK_INT(x, 0);
    CHECK_INT(zoomEdge(z, 10), -1);
    CHECK_INT(zoomEdge(z, -10), 0);
    zoomPan(z, -100000, 0);
    zoomRect(z, x, y, w, h);
    CHECK(x + w >= 359 && x + w <= 361);
    CHECK_INT(zoomEdge(z, -10), 1);
    // vertical: picture taller than the screen now, can't leave a gap at the top
    zoomPan(z, 0, 100000);
    zoomRect(z, x, y, w, h);
    if (h > 640) CHECK_INT(y, 0);

    // can't zoom past max or below fit
    zoomBy(z, 1000 * 65536, 180, 320);
    CHECK(z.scale == z.maxScale);
    CHECK_INT(zoomReduction(z), 0);            // full detail at max
    zoomBy(z, 1, 180, 320);
    CHECK(zoomIsFit(z));

    // double tap toggles
    zoomInit(z, 360, 640, 7152, 5368);
    zoomDoubleTap(z, 180, 320);
    CHECK(!zoomIsFit(z));
    CHECK(z.scale >= z.fit * 2);
    zoomDoubleTap(z, 180, 320);
    CHECK(zoomIsFit(z));

    // small picture: centred, fit scale >1, max 4x fit
    zoomInit(z, 360, 640, 120, 90);
    zoomRect(z, x, y, w, h);
    CHECK_INT(w, 360);
    CHECK_INT(zoomReduction(z), 0);
    CHECK(z.maxScale == 4 * z.fit);
    zoomDoubleTap(z, 10, 10);
    zoomRect(z, x, y, w, h);
    CHECK(w > 360);

    // portrait photo on portrait screen
    zoomInit(z, 360, 640, 5368, 7152);
    zoomRect(z, x, y, w, h);
    CHECK(h <= 640 && w <= 360);
    CHECK(h == 640 || w == 360);

    // degenerate sizes don't divide by zero
    zoomInit(z, 360, 640, 0, 0);
    zoomRect(z, x, y, w, h);
    CHECK(w > 0);

    // velocity
    VelocityTracker v;
    velReset(v);
    CHECK_INT(velGet(v, 0), 0);
    for (int i = 0; i <= 5; i++) velAdd(v, i * 20, i * 16000);   // 20 px per 16 ms
    int vel = velGet(v, 5 * 16000);
    CHECK(vel > 1200 && vel < 1300);                             // 1250 px/s
    CHECK_INT(velGet(v, 5 * 16000 + 200000), 0);                 // rested before lifting
    velReset(v);
    for (int i = 0; i < 20; i++) velAdd(v, 1000 - i * 10, i * 10000);   // leftwards 1000 px/s
    vel = velGet(v, 19 * 10000);
    CHECK(vel < -950 && vel > -1050);

    // swipe decision
    CHECK_INT(swipeDecision(-50, -900, 360), 1);     // quick flick left -> next
    CHECK_INT(swipeDecision(50, 900, 360), -1);
    CHECK_INT(swipeDecision(-200, 0, 360), 1);       // dragged past a third
    CHECK_INT(swipeDecision(-60, -100, 360), 0);
    CHECK_INT(swipeDecision(-200, 800, 360), -1);    // flung back the other way
    CHECK_INT(swipeDecision(0, 0, 360), 0);

    // scrubber
    CHECK_INT(scrubToScroll(0, 500, 10640, 640), 0);
    CHECK_INT(scrubToScroll(500, 500, 10640, 640), 10000);
    CHECK_INT(scrubToScroll(250, 500, 10640, 640), 5000);
    CHECK_INT(scrubToScroll(900, 500, 10640, 640), 10000);
    CHECK_INT(scrubToScroll(-5, 500, 10640, 640), 0);
    CHECK_INT(scrubToScroll(100, 500, 300, 640), 0);
    CHECK_INT(scrollToScrub(5000, 500, 10640, 640), 250);
    CHECK_INT(scrollToScrub(99999, 500, 10640, 640), 500);
    CHECK_INT(scrollToScrub(10, 500, 600, 640), 0);
    for (int t = 0; t <= 500; t += 37)
    {
        int s = scrubToScroll(t, 500, 10640, 640);
        int b = scrollToScrub(s, 500, 10640, 640);
        CHECK(b == t || b == t - 1);
    }

    // ruler and dial text
    CHECK_INT(rulerValue(0, -30, 3, -100, 100), 10);
    CHECK_INT(rulerValue(0, 30, 3, -100, 100), -10);
    CHECK_INT(rulerValue(90, -300, 3, -100, 100), 100);
    CHECK_INT(rulerValue(0, 30, 0, -100, 100), -30);
    CHECK_INT(rulerSnap(2, 3), 0);
    CHECK_INT(rulerSnap(-2, 3), 0);
    CHECK_INT(rulerSnap(3, 3), 3);
    char b[16];
    dialText(84, true, b); CHECK_STR(b, "+0.84");
    dialText(-150, true, b); CHECK_STR(b, "-1.50");
    dialText(0, true, b); CHECK_STR(b, "0");
    dialText(200, true, b); CHECK_STR(b, "+2.00");
    dialText(53, false, b); CHECK_STR(b, "+53");
    dialText(-11, false, b); CHECK_STR(b, "-11");
    dialText(0, false, b); CHECK_STR(b, "0");

    TEST_DONE("gesture");
}
