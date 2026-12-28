/* The two views without the spies. Each is made in RAM, on the canvas, and
 * then goes to Layer 2. The string of the gun is on Layer 2 only. */
#include "view.h"
#include "dma/dma.h"
#include "theme.h"

/* Row y of the canvas of view v, in WIN0. */
static uint8_t *canvas_row(uint8_t v, uint8_t y)
{
    if (v)
        y += VIEW_H;
    win0(PAGE_CANVAS + (y >> 5));
    return WIN0 + ((uint16_t)(y & 31) << 8);
}

/* Scene n, 72 rows, to the canvas of view v. */
static void scene_copy(uint8_t v, uint8_t page, uint16_t row)
{
    uint8_t y = 0, n, k;
    uint8_t *to;

    while (y != VIEW_H) {
        to = canvas_row(v, y);
        win1(page + (uint8_t)(row >> 5));
        n = 32 - ((uint8_t)row & 31);
        k = 32 - ((uint8_t)(y + (v ? VIEW_H : 0)) & 31);
        if (k < n)
            n = k;
        if (n > VIEW_H - y)
            n = VIEW_H - y;
        sp_dma_copy(WIN1 + ((uint16_t)((uint8_t)row & 31) << 8), to, (uint16_t)n << 8);
        y += n;
        row += n;
    }
}

void canvas_show(uint8_t v)
{
    uint8_t y, line = VIEW_Y(v), row = v ? VIEW_H : 0;

    for (y = VIEW_H; y; --y, ++row, ++line) {
        win1(PAGE_CANVAS + (row >> 5));
        win0(PAGE_L2 + (line >> 5));
        sp_dma_copy(WIN1 + ((uint16_t)(row & 31) << 8), WIN0 + ((uint16_t)(line & 31) << 8 | VIEW_X), VIEW_W);
    }
}

/* Picture n of the original's table at (x, y) of the room. */
static void picture(uint8_t v, uint8_t n, uint8_t x, uint8_t y)
{
    const image_t *i = &rooms_image[n];
    const uint8_t *from = WIN1 + i->at;
    uint8_t h = i->h;
    uint8_t left = (uint8_t)((O8(0x7F2E + n) + screen_x(x, y)) << 1) - VIEW_X;

    y += O8(0x7F62 + n) + 0x1C;
    win1(i->page);
    for (; h; --h, ++y, from += i->w)
        if (y < VIEW_H)
            row_masked(from, canvas_row(v, y) + left, i->w);
}

/* The colours of a room: the original has a colour for each, and does not show it. */
static void theme_set(uint8_t v, uint8_t n)
{
    const uint8_t *p = themes[n & 7];
    uint8_t i;

    ZXN_NEXTREG(REG_PALETTE_CONTROL, 0x10);
    ZXN_NEXTREGA(REG_PALETTE_INDEX, C_ROOM + (v ? 16 : 0));
    for (i = 32; i; --i)
        ZXN_NEXTREGA(REG_PALETTE_VALUE_16, *p++);
}

static uint8_t theme_now[2];

void view_flash(uint8_t v, uint8_t on)
{
    theme_set(v, theme_now[v]);
    if (on) {
        uint8_t i;

        ZXN_NEXTREGA(REG_PALETTE_INDEX, C_ROOM + (v ? 16 : 0));
        for (i = 16; i; --i) {
            ZXN_NEXTREG(REG_PALETTE_VALUE_16, 0xFF);
            ZXN_NEXTREG(REG_PALETTE_VALUE_16, 1);
        }
    }
}

void show_room(void)
{
    spy_t *s = &spies[arg[0]];
    uint8_t v = s->page, i, n, x, y;
    room_t *r = &rooms[s->room];
    door_t *d;
    thing_t *t;

    string_off(arg[0]);
    scene_copy(v, v ? PAGE_SCENE2 : PAGE_SCENE, (uint16_t)((s->room ^ r->colour) & 3) * VIEW_H);
    i = 6;
    do {
        --i;
        d = &r->door[i];
        if (d->to == 0xFF)
            continue;
        x = y = O8(0x7FEF + i);
        if (i < 2)
            y = d->pos;
        else
            x = d->pos;
        n = 2 * i;
        if (i == 2 && s->room == g.airport)
            n = s->guard ? 0x32 : 0x30;
        picture(v, n + (d->to >> 7), x, y);
    } while (i);
    t = r->thing;
    for (i = 0; i != r->things; ++i, ++t)
        if (t->kind != 0xFF)
            picture(v, ORIG(O16(0x7F96 + 2 * t->kind))[t->has & 0x80 ? 4 : 3], t->x, t->y);
    if (theme_now[v] != r->colour) {
        theme_now[v] = r->colour;
        theme_set(v, r->colour);
    }
    canvas_show(v);
    spy_jump(arg[0]);
    effect_hide(arg[0]);
    show_trail();
}

void show_airport(void)
{
    uint8_t n = arg[0], y = n ? 18 : 6, rank = spies[n].score[1] >> 4;

    string_off(n);
    scene_copy(n, PAGE_SCENE, 4 * VIEW_H);
    canvas_show(n);
    text_ink = C_WHITE;
    text_paper = CLEAR;
    text(14, y, 0x13);
    text(26 - text_length(0x14 + rank), y + 1, 0x14 + rank);
    /* the words are part of the scene: the spy goes in front */
    spy_jump(n);
}

/* --- the string ----------------------------------------------------------- */


/* A line in the view of a spy: colour C_STRING, or 0 to put back what was there. */
static void line(uint8_t x0, uint8_t y0, uint8_t x1, uint8_t y1, uint8_t colour)
{
    int16_t error;
    uint8_t dx = apart(x0, x1), dy = apart(y0, y1), v, row, c;
    int8_t sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;

    error = (int16_t)dx - dy;
    for (;;) {
        v = y0 >= 104;
        row = y0 - VIEW_Y(v);
        if (row < VIEW_H && x0 >= VIEW_X && x0 < VIEW_X + VIEW_W) {
            c = colour;
            if (!c)
                c = *(canvas_row(v, row) + (x0 - VIEW_X));
            win0(PAGE_L2 + (y0 >> 5));
            WIN0[(uint16_t)(y0 & 31) << 8 | x0] = c;
        }
        if (x0 == x1 && y0 == y1)
            return;
        if (error * 2 > -(int16_t)dy) {
            error -= dy;
            x0 += sx;
        } else {
            error += dx;
            y0 += sy;
        }
    }
}

static void lines(uint8_t *e, uint8_t colour)
{
    line(e[0], e[1], e[2], e[3], colour);
    line(e[2], e[3], e[4], e[5], colour);
}

void string_off(uint8_t n)
{
    if (strings[n])
        lines(ends[n], 0);
    strings[n] = 0;
}

void string_show(uint8_t n)
{
    spy_t *s = &spies[n];
    uint8_t *e = ends[n];

    string_off(n);
    e[0] = s->hook[0];
    e[1] = s->hook[1];
    e[2] = s->hook[2];
    e[3] = s->hook[3];
    e[4] = s->sx << 1;
    e[5] = s->sy - 13;
    lines(e, C_STRING);
    strings[n] = 1;
}

/* --- the map --------------------------------------------------------------- */

static uint8_t map_x, map_y;

/* A room of the map: 15 x 7 dots. */
static void map_room(uint8_t x, uint8_t y, uint8_t colour, uint8_t secret)
{
    box(x, y, 15, 7, colour);
    box(x + 1, y + 1, 13, 5, colour + 1);
    if (secret)
        box(x + 6, y + 2, 3, 3, C_CURSOR);
}

/* The floor of the spy, with the place of each secret, also of one that somebody carries. */
void show_map(void)
{
    uint8_t n = arg[0], l = g.level & 7, code, r, i, x, y, rows_n, w, secret;
    const uint8_t *list = ORIG(O16(0x8083 + 2 * l));

    show_wipe();
    y = (O8(0x8094 + 2 * l) << 3) + (n ? 96 : 0);
    code = spies[n].upstairs ? 0x80 : 0;
    for (rows_n = O8(0x80B3 + l) + 1; rows_n; --rows_n, y += 8, code = (code & 0xF0) + 16) {
        x = O8(0x8093 + 2 * l) << 3;
        for (w = O8(0x80AB + l) + 1; w; --w, x += 16, ++code) {
            r = g.last_room + 1;
            while (r && list[r - 1] != code)
                --r;
            if (!r)
                continue;
            --r;
            secret = 0;
            for (i = 0; i != 5; ++i)
                if ((g.where[i] & 0x80 ? spies[g.where[i] & 1].room : g.place[i]) == r)
                    secret = 1;
            map_room(x, y, g.seen[n][r] ? C_BLUE + 3 : C_GREY + 2, secret);
            if (r == spies[n].room) {
                map_x = x;
                map_y = y;
            }
        }
    }
}

void show_blink(void)
{
    uint8_t c = spies[arg[0]].blink ? C_WHITE : C_BLUE + 3;

    box(map_x, map_y, 15, 1, c);
    box(map_x, map_y + 6, 15, 1, c);
    box(map_x, map_y + 1, 1, 5, c);
    box(map_x + 14, map_y + 1, 1, 5, c);
}

/* --- a view goes blank ------------------------------------------------------ */

void show_wipe(void)
{
    uint8_t v = arg[0], y, line = VIEW_Y(v);

    string_off(v);
    for (y = 0; y != VIEW_H; ++y, ++line)
        box(VIEW_X, line, VIEW_W, 1, C_GREEN + (y & 1));
    spy_hide(v);
    effect_hide(v);
}

void show_late(void)
{
    uint8_t n = arg[0];

    text_ink = C_WHITE;
    text_paper = CLEAR;
    text(1, SPY_K(n, K_TEXT_Y), 0x12);
}
