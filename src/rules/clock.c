/* What the original counts in its interrupt, 50 times a second. In main memory. */
#include "rules.h"

/* 1: below zero */
static uint8_t clock_take(uint8_t *p, uint8_t n)
{
    uint8_t v = *p;

    if (v < n) {
        *p = n == 2 ? v + 0x98 : 0x59;
        return 1;
    }
    v -= n;
    if ((v & 15) > 9)
        v -= 6;
    *p = v;
    return 0;
}

static uint8_t bcd_next(uint8_t v)
{
    ++v;
    return (v & 15) == 10 ? v + 6 : v;
}

static void clock_run(uint8_t n)
{
    spy_t *s = &spies[n];
    uint8_t gone = 0;

    if (!s->ticking)
        return;
    if (s->clock[2] < 2 && s->clock[0] == 0x40 && (n == 0 || spies[0].clock[2] >= 2))
        s->sound = 4;
    if (s->credit & 0x7F && !--s->second) {
        s->second = 10;
        if (s->credit & 0x80) {
            if (clock_take(&s->clock[1], 1))
                gone = clock_take(&s->clock[2], 1);
        } else {
            s->clock[1] = bcd_next(s->clock[1]);
            if (s->clock[1] >= 0x60) {
                s->clock[1] = 0;
                s->clock[2] = bcd_next(s->clock[2]);
                if (s->clock[2] >= 0x60)
                    s->clock[2] = 0x59;
            }
        }
        --s->credit;
        s->sound = 0;
    } else if (clock_take(&s->clock[0], 2) && clock_take(&s->clock[1], 1))
        gone = clock_take(&s->clock[2], 1);
    if (gone)
        s->clock[0] = s->clock[1] = s->clock[2] = 0;
    if (!(s->clock[0] | s->clock[1] | s->clock[2]) && !s->late) {
        s->ticking = 0;
        s->late = 1;
    }
}

void clock_frame(void)
{
    uint8_t n;

    if (!(g.scene & 0x80))
        for (n = 0; n != 2; ++n)
            if (spies[n].flash && !(spies[n].flash & 0x80))
                --spies[n].flash;
    clock_run(0);
    clock_run(1);
}
