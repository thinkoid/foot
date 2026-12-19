#undef NDEBUG
#include <assert.h>
#include <stdlib.h>
#include <string.h>

#include "../scroll.h"

/* Give each scanline a distinct value. Compare incremental scrolling
 * against a fresh slice of the linear history, including direction
 * reversals, partial rows and motions larger than one cell. */
static void
test_exposure(void)
{
    enum {rows = 8, max_height = 25};
    int image[rows * max_height];

    for (int h = 1; h <= max_height; h++) {
        const int height = rows * h;
        for (int skip = 0; skip < h; skip++) {
            for (int dy = 1 - height; dy < height; dy++) {
                if (dy == 0)
                    continue;

                for (int y = 0; y < height; y++)
                    image[y] = y - dy;

                const int src = dy > 0 ? dy : 0;
                const int dst = dy < 0 ? -dy : 0;
                memmove(&image[dst], &image[src], (height - abs(dy)) * sizeof(int));

                int first, last;
                scroll_exposed(dy, height, h, skip, &first, &last);
                assert(first >= 0 && last < rows + (skip != 0));
                for (int r = first; r <= last; r++) {
                    for (int y = r * h - skip; y < (r + 1) * h - skip; y++) {
                        if (y >= 0 && y < height)
                            image[y] = y;
                    }
                }

                for (int y = 0; y < height; y++)
                    assert(image[y] == y);
            }
        }
    }
}

static void
test_motion(void)
{
    struct scroll s = {0};
    const int h = 17;
    int moved = scroll_step(&s, 1, h, 100);
    assert(moved > 0 && moved < h);
    assert(scroll_row(s.shift, h) == -1 && s.skip == moved);
    assert(scroll_row(-h, h) == -1);
    assert(scroll_row(-h - 1, h) == -2);

    int next = scroll_step(&s, 0, h, 116);
    assert(next > 0);
    moved += next;
    next = scroll_step(&s, -3, h, 132);
    assert(next < 0);
    moved += next;
    moved += scroll_step(&s, 0, h, 212);
    assert(moved == -2 * h && s.shift == 0 && s.skip == 0 && s.from == 0);

    s.direct = true;
    s.fraction = h - 1;
    assert(scroll_step(&s, -1, h, 220) == -1);
    assert(s.skip == h - 1 && s.from == 0);
    s.direct = true;
    s.fraction = 0;
    assert(scroll_step(&s, 1, h, 221) == 1);
    assert(s.skip == 0 && s.from == 0);
}

static void
test_fractional_retarget(void)
{
    struct scroll s = {0};
    const int h = 20;

    /* Fractional multiplier (e.g. 0.5): rows == 0 still animates. */
    s.fraction = 10.;
    s.retarget = true;
    int moved = scroll_step(&s, 0, h, 100);
    assert(moved > 0 && moved < 10);
    assert(s.from != 0 && !s.retarget);

    moved += scroll_step(&s, 0, h, 180);
    assert(moved == 10 && s.shift == 10 && s.skip == 10 && s.from == 0);

    /* Discrete snap back to row boundary with rows == 0 also animates. */
    s.fraction = 0.;
    s.retarget = true;
    int back = scroll_step(&s, 0, h, 200);
    assert(back < 0 && back > -10);
    assert(s.from != 0);

    back += scroll_step(&s, 0, h, 280);
    assert(back == -10 && s.shift == 0 && s.skip == 0 && s.from == 0);
}

static void
test_animated_to_direct_handoff(void)
{
    struct scroll s = {0};
    const int h = 20;

    /* Start an animated wheel scroll UP by 3 rows. */
    s.retarget = true;
    int moved = scroll_step(&s, -3, h, 100);
    assert(moved < 0 && moved > -3 * h);
    assert(s.shift > 0 && s.from != 0);

    /* Direct +2 px nudge DOWN rebases from the displayed position instead
     * of snapping backwards toward the old animated target. */
    const int disp_rows = scroll_row(s.shift, h);
    const int disp_skip = s.shift - disp_rows * h;
    s.fraction = (double)(disp_skip + 2);
    s.from = 0;
    s.direct = true;

    int nudge = scroll_step(&s, disp_rows, h, 108);
    assert(nudge == 2);
    assert(s.shift == disp_skip + 2 && s.skip == disp_skip + 2 && s.from == 0);

    for (int shift = -3 * h; shift <= 3 * h; shift++) {
        const int r = scroll_row(shift, h);
        const int skip = shift - r * h;
        assert(skip >= 0 && skip < h);
        assert(r * h + skip == shift);
    }
}

int
main(void)
{
    test_exposure();
    test_motion();
    test_fractional_retarget();
    test_animated_to_direct_handoff();
    return 0;
}
