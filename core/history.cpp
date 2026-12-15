#include "history.h"

namespace gl {

bool recipeEqual(const EditRecipe& a, const EditRecipe& b)
{
    u8 x[kRecipeMaxBytes], y[kRecipeMaxBytes];
    int nx = saveRecipe(a, x), ny = saveRecipe(b, y);
    return nx == ny && memcmp(x, y, nx) == 0;
}

void History::reset(const EditRecipe& r)
{
    m_s[0] = r;
    m_start = r;
    m_n = 1;
    m_pos = 0;
}

void History::push(const EditRecipe& r)
{
    if (m_n && recipeEqual(r, m_s[m_pos])) return;
    m_n = m_pos + 1;                     // a new change drops the redo steps
    if (m_n == kMax)
    {
        memmove(m_s, m_s + 1, sizeof(EditRecipe) * (kMax - 1));
        m_n--;
    }
    m_s[m_n] = r;
    m_pos = m_n;
    m_n++;
}

bool History::undo(EditRecipe& out)
{
    if (!canUndo()) return false;
    out = m_s[--m_pos];
    return true;
}

bool History::redo(EditRecipe& out)
{
    if (!canRedo()) return false;
    out = m_s[++m_pos];
    return true;
}

bool History::changed() const { return !recipeEqual(m_s[m_pos], m_start); }

}  // namespace gl
