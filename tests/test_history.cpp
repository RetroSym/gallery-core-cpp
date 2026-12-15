#include "check.h"
#include "../core/history.h"
using namespace gl;

int main()
{
    EditRecipe r, o;
    clearRecipe(r);
    History h;
    h.reset(r);
    CHECK(!h.canUndo());
    CHECK(!h.canRedo());
    CHECK(!h.changed());
    h.push(r);                                  // same as current: ignored
    CHECK_INT(h.steps(), 1);

    r.adj.exposure = 84; h.push(r);
    r.adj.contrast = 20; h.push(r);
    CHECK_INT(h.steps(), 3);
    CHECK(h.changed());
    CHECK(h.undo(o));
    CHECK_INT(o.adj.exposure, 84);
    CHECK_INT(o.adj.contrast, 0);
    CHECK(h.canRedo());
    CHECK(h.undo(o));
    CHECK_INT(o.adj.exposure, 0);
    CHECK(!h.changed());
    CHECK(!h.undo(o));
    CHECK(h.redo(o));
    CHECK(h.redo(o));
    CHECK_INT(o.adj.contrast, 20);
    CHECK(!h.redo(o));

    // a new change after undo drops redo
    h.undo(o);
    EditRecipe r2 = o;
    r2.look = 3;
    h.push(r2);
    CHECK(!h.canRedo());
    CHECK_INT(h.current().look, 3);
    CHECK_INT(h.current().adj.contrast, 0);

    // bounded: oldest steps fall off, newest stay
    clearRecipe(r);
    h.reset(r);
    for (int i = 1; i <= 80; i++) { r.adj.brightness = i; h.push(r); }
    CHECK_INT(h.steps(), History::kMax);
    CHECK_INT(h.current().adj.brightness, 80);
    int n = 0;
    while (h.undo(o)) n++;
    CHECK_INT(n, History::kMax - 1);
    CHECK_INT(o.adj.brightness, 80 - (History::kMax - 1));
    CHECK(h.changed());                         // can't get back to the start any more

    // crop and rotation count as changes too
    clearRecipe(r);
    h.reset(r);
    r.quarterTurns = 1; h.push(r);
    CHECK(h.changed());
    EditRecipe a, b;
    clearRecipe(a); clearRecipe(b);
    CHECK(recipeEqual(a, b));
    b.straightenTenths = 5;
    CHECK(!recipeEqual(a, b));

    TEST_DONE("history");
}
