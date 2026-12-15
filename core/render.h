// Renders an edit recipe onto a picture, a few rows at a time so the phone stays
// responsive while a big photo is saved. Geometry (flip, quarter turns, straighten,
// crop, scale) is one affine map from output to source with bilinear sampling, so it
// needs no buffer besides the output. Then colour: look + sliders, colour mix, mono,
// vignette and sharpen (sharpen runs one strip behind, as it needs the next row).
#ifndef GL_RENDER_H
#define GL_RENDER_H
#include "imgops.h"

namespace gl {

// size of the edited picture for a source of w x h (crop of the turned picture)
void recipeOutSize(const EditRecipe& r, int w, int h, int& ow, int& oh);
// the look's preset plus the sliders; mono: 0 none, 1 grey, 2 sepia
void effectiveAdjust(const EditRecipe& r, const u32* hist, Adjust& out, int& mono);

class Renderer
{
public:
    Renderer() : m_done(true) {}
    // src: the photo (EXIF orientation already applied); out: any size, usually the
    // recipeOutSize scaled down. geometry false: src already holds this recipe's
    // geometry at out's size (the editor keeps that while dials move), rows are copied.
    // colour false: geometry only. hist (may be 0) feeds the Auto look.
    bool start(const Image& src, const EditRecipe& r, const Image& out, const u32* hist,
               bool geometry = true, bool colour = true);
    // next rows; true when the whole picture is finished
    bool step(int rows);
    bool done() const { return m_done; }
    int progress() const;     // 0..1000
    void run() { while (!step(64)) {} }
    // the pixel memory moved (Symbian bitmaps between heap locks): same pictures, new addresses
    void rebind(u32* aSrc, u32* aOut) { if (m_src.px == m_out.px) aSrc = aOut; m_src.px = aSrc; m_out.px = aOut; }
private:
    void geometryRows(int y0, int y1);
    void colourRows(int y0, int y1);
    void sharpenRows(int y0, int y1, bool last);
    Image m_src, m_out;
    EditRecipe m_r;
    bool m_geom, m_colour, m_done;
    // affine map in 1/65536 source pixels: s = a*x + b*y + c (x, y at output pixel centres)
    i64 m_ax, m_bx, m_cx, m_ay, m_by, m_cy;
    ColorTable m_table;
    bool m_tableOn;
    int m_mono, m_vignette, m_sharpen;
    int m_y;          // next row to make
    int m_sy;         // next row to sharpen
    Vec<u32> m_prev;  // last row of the previous strip before it was sharpened
    Vec<u32> m_tmpIn, m_tmpOut;
};

}  // namespace gl
#endif
