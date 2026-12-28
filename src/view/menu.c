/* The menu: the settings, and the keys of each player. */
#include "view.h"

void panel_forget(void);

#define KEY(row, bit) (key_row(row) & (bit))

/* The bits of the keyboard's rows, as the original counts them. */
#define ROW_1  3
#define ROW_0  4
#define ROW_P  5

static uint8_t line, blink;

static void frames(uint8_t n)
{
    for (; n; --n)
        frame_next();
}

static void sound_wait(uint8_t n)
{
    sound_play(n);
    frames(10);
}

static void keys_up(void)
{
    uint8_t i, down;

    do {
        frame_next();
        down = 0;
        for (i = 0; i != 8; ++i)
            down |= key_row(i);
    } while (down);
}

static uint8_t line_row(uint8_t n)
{
    return n == 4 ? 14 : 2 + n;
}

static void settings(void)
{
    uint8_t v;

    text_paper = C_GREEN + 1;
    text_ink = C_GOLD + 5;
    letter(24, 2, 0x5B + setup[0]);
    letter(24, 3, 0x5B + setup[1]);
    letter(24, 4, 0x5B + setup[2]);
    letter(24, 5, setup[3] ? 0x19 : 0x0E);
    letter(24, 14, 0x0E);
    text_ink = C_WHITE;
    v = O8(0x8BDA + setup[1] - 1);
    digits_put(24, 8, v);
    v += v;                         /* twice as many traps, in BCD */
    if ((v & 15) > 9 || (O8(0x8BDA + setup[1] - 1) & 15) > 4)
        v += 6;
    digits_put(24, 9, v);
    digits_put(24, 10, O8(0x8BAA + setup[1] - 1));
}

static void mark(uint8_t on)
{
    uint8_t y = (line_row(line) << 3) + 1;

    box(191, y, 10, 1, on ? C_CURSOR : C_GREEN + 1);
    box(191, y + 6, 10, 1, on ? C_CURSOR : C_GREEN + 1);
    box(190, y, 1, 7, on ? C_CURSOR : C_GREEN + 1);
    box(201, y, 1, 7, on ? C_CURSOR : C_GREEN + 1);
}

static void blank(void)
{
    box(VIEW_X, 16, VIEW_W, VIEW_H, C_GREEN + 1);
    box(VIEW_X, 112, VIEW_W, VIEW_H, C_GREEN + 1);
}

static void page_show(void)
{
    uint8_t i;

    blank();
    text_paper = CLEAR;
    for (i = 0; i != 18; ++i) {
        text_ink = C_WHITE;
        text(1, i < 9 ? 2 + i : 5 + i, i);
    }
    settings();
}

/* --- other keys ---------------------------------------------------------------- */

static void key_show(uint8_t n, uint8_t at)
{
    uint8_t c = keyname[n][at], y = 16 + at, i;

    text_paper = C_GREEN + 1;
    text_ink = C_GOLD + 5;
    for (i = 0; i != 12; ++i)
        letter(11 + i, y, ' ');
    if (c >= 0x3A && c < 0x3F)
        text(11, y, c - 0x12);
    else
        letter(11, y, c >= 0x30 && c < 0x3A ? c + 0x2B : c);
}

/* The keys of player n: up, down, left, right, fire. Y ends it, when no key is there twice. */
static void keys_choose(uint8_t n)
{
    uint8_t at = 0, i, k, bits, row, show = 1;

    arg[0] = 0;
    blank();
    text_paper = CLEAR;
    text_ink = C_WHITE;
    text(2, 14, 0x1E + n);
    text(2, 22, 0x26);
    for (i = 0; i != 5; ++i)
        text(2, 16 + i, 0x20 + i);
    for (i = 0; i != 5; ++i)
        key_show(n, i);
    for (;;) {
        frame_next();
        ++blink;
        box(82, ((16 + at) << 3) + 2, 4, 5, blink & 16 ? C_CURSOR : C_GREEN + 1);
        bits = 0;
        for (row = 0; row != 8; ++row) {
            bits = key_row(row);
            if (bits)
                break;
        }
        if (!bits)
            continue;
        box(82, ((16 + at) << 3) + 2, 4, 5, C_GREEN + 1);
        if (row == ROW_P && bits & 16) {        /* Y */
            keys_up();
            for (i = 0; i != 5; ++i)
                for (k = i + 1; k != 5; ++k)
                    if (keyname[n][i] == keyname[n][k])
                        goto twice;
            return;
twice:
            at = i;
            continue;
        }
        if ((row == ROW_P && bits & 8) || (row == 2 && bits & 24))
            continue;                           /* U, R and T have work of their own */
        for (i = 0; !(bits & 1); ++i)
            bits >>= 1;
        keymap[n][4 - at] = row;
        keymap[n][9 - at] = 1 << i;
        keyname[n][at] = O8(0x8BB2 + 5 * row + i);
        key_show(n, at);
        sound_wait(SOUND_CLICK);
        keys_up();
        at = at == 4 ? 0 : at + 1;
    }
}

/* --- the menu -------------------------------------------------------------------- */

/* 1 to n, round. */
static uint8_t turn(uint8_t v, uint8_t step, uint8_t n)
{
    v += step;
    return v == 0 ? n : v > n ? 1 : v;
}

static void change(uint8_t step)
{
    switch (line) {
    case 0:
        setup[0] ^= 3;
        break;
    case 1:
        setup[1] = turn(setup[1], step, 8);
        break;
    case 2:
        setup[2] = turn(setup[2], step, 5);
        break;
    case 3:
        setup[3] ^= 1;
        break;
    default:
        keys_up();
        keys_choose(0);
        if (setup[0] == 2)
            keys_choose(1);
        page_show();
        return;
    }
    settings();
    sound_wait(SOUND_CHANGE);
}

#define WAIT 1550                   /* frames until the computer plays: 31 seconds */

void menu_run(void)
{
    uint16_t n = 0;
    uint8_t a, b;

    sprites_hide();
    panel_forget();
    view_panel();
    page_show();
    line = 0;
    demo = 0;
    for (;;) {
        n += frame_next();
        ++blink;
        mark((blink & 16) != 0);
        if (n >= WAIT) {
            demo = 1;
            break;
        }
        if (KEY(ROW_P, 16))
            break;
        a = key_row(ROW_1);
        b = key_row(ROW_0);
        if (a == 16 && !b)
            change(0xFF);           /* 5 */
        else if (!a && b == 4)
            change(1);              /* 8 */
        else if (!a && (b == 16 || b == 8)) {
            mark(0);
            if (b == 16)            /* 6 and 7 */
                line = line == 4 ? 0 : line + 1;
            else
                line = line ? line - 1 : 4;
            sound_wait(SOUND_CLICK);
        } else
            continue;
        n = 0;
    }
    mark(0);
    keys_up();
}
