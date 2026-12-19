#pragma once

#include <stdbool.h>
#include <stdint.h>

/* Positions are in buffer pixels relative to the logical top row.
 * Input and the VT always see the logical view, even during an animation. */
struct scroll {
    double fraction;  /* Unconsumed part of a row from pointer input */
    bool direct;
    bool retarget;
    bool valid;
    int view;         /* Logical view at the previous frame */
    int shift;        /* Displayed position relative to that view */
    int skip;         /* Pixels clipped from the first visible row */
    int from;
    int64_t start_ms;
};

/* C truncates towards zero. The first visible row rounds down. */
static inline int
scroll_row(int pixels, int height)
{
    return pixels / height - (pixels % height < 0);
}

/* Redraw every cell row intersecting the newly exposed strip, including
 * a row that was clean but only partially visible in the last frame. */
static inline void
scroll_exposed(int pixels, int height, int cell_height, int skip,
               int *first, int *last)
{
    const int start = pixels > 0 ? height - pixels : 0;
    const int end = pixels > 0 ? height : -pixels;
    *first = (start + skip) / cell_height;
    *last = (end - 1 + skip) / cell_height;
}

/* Return the displacement of the pixels already on screen. Repeated
 * input retargets from the last frame instead of queuing animations. */
static inline int
scroll_step(struct scroll *s, int rows, int height, int64_t now_ms)
{
    const int duration = 80;
    const int previous = s->shift - rows * height;
    const int target = (int)s->fraction;

    if (s->direct) {
        s->from = 0;
        s->direct = false;
        s->retarget = false;
    } else if (rows != 0 || s->retarget) {
        s->from = previous - target;
        /* Credit half a 60 Hz frame so repeated input makes progress
         * even if the target changes on every callback. */
        s->start_ms = now_ms - 8;
        s->retarget = false;
    }

    if (s->from != 0) {
        const double t = 1. - (now_ms - s->start_ms) / (double)duration;
        const int lag = t > 0. ? (int)(s->from * t * t) : 0;
        s->shift = target + lag;
        if (lag == 0)
            s->from = 0;
    } else
        s->shift = target;

    s->skip = s->shift - scroll_row(s->shift, height) * height;
    return s->shift - previous;
}
