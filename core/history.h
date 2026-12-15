// Editor undo/redo: a bounded list of recipe snapshots. Moving a dial records one
// step when the finger lifts, not one per pixel, so 50 steps is a lot of editing.
#ifndef GL_HISTORY_H
#define GL_HISTORY_H
#include "imgops.h"

namespace gl {

class History
{
public:
    enum { kMax = 50 };
    History() : m_n(0), m_pos(0) {}
    void reset(const EditRecipe& aStart);        // opening a photo
    // after a change; ignored if the recipe equals the current one
    void push(const EditRecipe& aNow);
    bool canUndo() const { return m_pos > 0; }
    bool canRedo() const { return m_pos + 1 < m_n; }
    bool undo(EditRecipe& aOut);
    bool redo(EditRecipe& aOut);
    const EditRecipe& current() const { return m_s[m_pos]; }
    // anything different from where the photo was opened?
    bool changed() const;
    int steps() const { return m_n; }
private:
    EditRecipe m_s[kMax];
    EditRecipe m_start;
    int m_n, m_pos;
};

bool recipeEqual(const EditRecipe& a, const EditRecipe& b);

}  // namespace gl
#endif
