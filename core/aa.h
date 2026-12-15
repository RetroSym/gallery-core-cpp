// aa: anti-aliased shape filling for the UI (round buttons, icons, rings).
// The phone's CFbsBitGc draws shapes with hard, stair-stepped edges; this
// computes the exact area each pixel's square shares with the shape and
// blends by it, so edges look smooth at any size and at sub-pixel positions.
//
// Coordinates are fixed point, 1/256 pixel (x*256). A path is a set of
// closed outlines; overlapping outlines of the same direction merge
// (non-zero rule, coverage clamped), and an outline in the opposite
// direction cuts a hole (rings). Portable C++98, no Symbian types.
#ifndef GL_AA_H
#define GL_AA_H
#include "gtypes.h"
#include "imgops.h"

namespace gl {

enum { kAaOne = 256 };              // one pixel in path units

struct AaEdge { int x0, y0, x1, y1; };

class AaPath
{
public:
    AaPath() : m_start(0), m_open(false), m_ok(true) {}
    void clear() { m_e.clear(); m_start = 0; m_open = false; m_ok = true; }
    // outlines -----------------------------------------------------------
    void moveTo(int x, int y);
    void lineTo(int x, int y);
    // closes the outline; wind > 0 makes it run one way (solid),
    // wind < 0 the other way (hole), 0 keeps it as drawn
    void close(int wind = 1);
    // shapes (all closed, solid unless hole) -------------------------------
    void addRect(int x1, int y1, int x2, int y2, bool hole = false);
    void addRoundRect(int x1, int y1, int x2, int y2, int r, bool hole = false);
    void addCircle(int cx, int cy, int r, bool hole = false);
    // ring: circle of outer radius r minus inner radius r - w
    void addRing(int cx, int cy, int r, int w);
    // thick line through n points (xy pairs), width w, round ends and joins
    void addStroke(const int* xy, int n, int w, bool closed = false);
    // ---------------------------------------------------------------------
    int edges() const { return m_e.size(); }
    const AaEdge& edge(int i) const { return m_e[i]; }
    bool ok() const { return m_ok; }      // false after running out of memory
    bool bounds(int& x1, int& y1, int& x2, int& y2) const;   // in path units
private:
    void addArc(int cx, int cy, int r, int fromQuarter, int quarters, bool first);
    void strokeLoop(const int* q, int m, int half);
    Vec<AaEdge> m_e;
    int m_start;                    // first edge of the open outline
    int m_sx, m_sy, m_px, m_py;     // outline start, pen
    bool m_open, m_ok;
};

struct AaClip { int x1, y1, x2, y2; };    // pixels, x2/y2 exclusive

// Fill the path into img: colour 0xRRGGBB at opacity alpha (0..255).
// Path coordinates are offset by (ox, oy) pixels and drawing is limited to
// clip (and to the image). Works one row at a time with a small buffer.
void aaFill(const AaPath& path, Image& img, u32 colour, int alpha,
            const AaClip& clip, int ox = 0, int oy = 0);

// coverage of each pixel of a w x h area (0..255), for the tests
void aaCoverage(const AaPath& path, int w, int h, u8* out);

// 1/65536 fixed sin/cos of k/256 of a turn (k any int)
int aaSin(int k);
inline int aaCos(int k) { return aaSin(k + 64); }
// integer square root
u32 aaSqrt(u64 v);

} // namespace gl
#endif
