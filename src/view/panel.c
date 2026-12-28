/* The panel: clocks, lamps, what each spy holds, and his way through the rooms. */
#include "view.h"


/* Four lamps, one for each secret that he has had in his hands. One that he has now blinks. */
static const uint8_t bag_colour[4] = { 236, 229, 238, 234 };

static void lamps(uint8_t n)
{
    uint8_t i, on = spies[n].bag & 15, y = (n ? 96 : 0) + 2;

    if (beat & 16)
        for (i = 0; i != 4; ++i)
            if (g.where[i + 1] == (THING_CARRIED | n))
                on &= ~O8(0x860A + i);
    if (on == bag_shown[n])
        return;
    bag_shown[n] = on;
    for (i = 0; i != 4; ++i)
        box(129 + 16 * i, y, 13, 5, on & O8(0x860A + i) ? bag_colour[i] : C_BLACK);
}

void view_panel(void)
{
    uint8_t n, i, v, y;
    spy_t *s;

    ++beat;
    for (n = 0; n != 2; ++n) {
        s = &spies[n];
        y = n ? 12 : 0;
        text_ink = C_GOLD + 4;
        text_paper = C_TAR + 1;
        for (i = 0; i != 3; ++i)
            if (clock_shown[n][i] != s->clock[2 - i]) {
                clock_shown[n][i] = s->clock[2 - i];
                digits_put(4 + 3 * i, y, s->clock[2 - i]);
            }
        /* green, and it blinks red in the last two minutes */
        v = s->clock[2] < 2 && s->ticking && s->clock[0] < 0x50 ? C_LAMP_RED : s->clock[2] < 2 && !s->ticking ? C_GREEN + 1 : C_LAMP_ON;
        if (v != lamp_shown[n]) {
            lamp_shown[n] = v;
            box(105, (n ? 96 : 0) + 2, 14, 5, v);
        }
        if (s->held != held_shown[n]) {
            held_shown[n] = s->held;
            box(217, (n ? 96 : 0) + 73, 14, 14, C_GREEN + 1);
            if (s->held < 11)
                image_put(&held_image[s->held], 216, (n ? 96 : 0) + 72);
        }
        lamps(n);
    }
}

void panel_forget(void)
{
    uint8_t n;

    for (n = 0; n != 2; ++n) {
        clock_shown[n][0] = clock_shown[n][1] = clock_shown[n][2] = 0xFF;
        held_shown[n] = 0xFE;
        lamp_shown[n] = 0;
        bag_shown[n] = 0xFF;
    }
}

/* The last ten doors: arrows in the slot under his view, the newest at the right. */
void show_trail(void)
{
    uint8_t n = arg[0], i, at = spies[n].trail, v;

    if (g.level > 8)
        return;
    text_ink = C_GOLD + 4;
    text_paper = C_STEEL;
    for (i = 0; i != 10; ++i) {
        v = g.trail[n][at];
        v = v & 0x80 ? ' ' : O8(0x8F0D + v);
        if (v != trail_shown[n][i]) {
            trail_shown[n][i] = v;
            letter_at(184 - 16 * i, VIEW_Y(n) + VIEW_H + 1, v);
        }
        at = at ? at - 1 : 9;
    }
}
