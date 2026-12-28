/* What the rules and the computer player share. In main memory. */
#include "rules.h"

uint8_t chance(void)
{
    uint16_t v;
    uint8_t r = entropy();

    g.seed += (uint16_t)(g.seed << 8) + 0x29;
    v = (uint16_t)r + (uint8_t)g.seed;
    g.random = (uint8_t)v + (uint8_t)(g.seed >> 8) + (uint8_t)(v >> 8);
    return g.random;
}

room_t *room_at(uint8_t n)
{
    return rooms + n;
}

void turn_to(uint8_t n)
{
    if (n) {
        me = &spies[1];
        ot = &spies[0];
    } else {
        me = &spies[0];
        ot = &spies[1];
    }
}

void room_here(void)
{
    here = rooms + me->room;
}

/* The distance of two bytes. */
uint8_t apart(uint8_t a, uint8_t b)
{
    return a >= b ? a - b : b - a;
}

uint8_t cell_of(uint8_t x, uint8_t y)
{
    return O8(0x8028 + O8(0x803F + (uint8_t)(x + 25))) + O8(0x800F + y);
}

/* A place on the floor as a column of the screen, in units of 2 pixels: the
 * original has a table of the slant for each distance from the middle. */
uint8_t screen_x(uint8_t x, uint8_t y)
{
    uint8_t away = x & 0x80 ? -x : x;
    uint8_t v = O8(O16(0x7864 + 2 * away) + y);

    return x & 0x80 ? 0x35 - v : 0x35 + v;
}

/* Is the other spy in reach of a blow? */
uint8_t reach(uint8_t dx, uint8_t blow)
{
    if (apart(me->y, ot->y) >= 3)
        return 0;
    return O8(0x8322 + (((me->y & 0xFC) >> 1) | blow)) >= dx;
}

uint8_t bcd_add(uint8_t a, uint8_t b, uint8_t *carry)
{
    uint8_t low = (a & 15) + (b & 15) + *carry;
    uint8_t high = (a >> 4) + (b >> 4);

    if (low > 9) {
        low -= 10;
        ++high;
    }
    *carry = 0;
    if (high > 9) {
        high -= 10;
        *carry = 1;
    }
    return (high << 4) | (low & 15);
}

static uint8_t bcd_sub(uint8_t a, uint8_t b, uint8_t *borrow)
{
    uint8_t low = (a & 15) - (b & 15) - *borrow;
    uint8_t high = (a >> 4) - (b >> 4);

    if (low & 0x80) {
        low += 10;
        --high;
    }
    *borrow = 0;
    if (high & 0x80) {
        high += 10;
        *borrow = 1;
    }
    return (high << 4) | (low & 15);
}

/* Points and time for a deed. A score below zero is the ten's complement. */
void score(uint8_t what)
{
    uint8_t points = O8(0x86CD + what);
    uint8_t c = 0;
    uint8_t t;

    if (O8(0x86D4 + what) & 0x80) {
        me->score[0] = bcd_sub(me->score[0], points, &c);
        me->score[1] = bcd_sub(me->score[1], 0, &c);
        if (c) {
            if (me->owes & 0x80)
                me->score[1] = 0;
            else
                me->owes = 0x80;
        }
    } else {
        me->score[0] = bcd_add(me->score[0], points, &c);
        me->score[1] = bcd_add(me->score[1], 0, &c);
        if (c) {
            if (me->owes & 0x80)
                me->owes = 0;
            else
                me->score[1] = 0x99;
        }
    }
    t = me->credit;
    if (t & 0x80)
        t = -(t & 0x7F);
    t += O8(0x86DB + what);
    if (t & 0x80)
        t = -t | 0x80;
    me->credit = t;
}

void menu_close(void)
{
    me->menu = 1;
}

static void place(spy_t *s, uint8_t hidden)
{
    const uint8_t *f;
    uint8_t n, face, part;

    s->sy = s->y + s->top + s->z;
    s->sx = screen_x(s->x, s->y);
    view_spy(K_NUMBER(s), !hidden);
    if (hidden)
        return;
    /* The original turns a part of a picture over when the spy faces the other
     * way, and leaves it so. A fault of its computer player reads that. */
    f = ORIG(O16(0x8420 + 2 * s->frame));
    n = f[1];
    face = f[3];
    f += 5;
    do {
        part = *f;
        f += 2;
        if (part)
            flips[part] = face;
    } while (--n);
}

void spies_place(void)
{
    if (g.front & 0x80)
        place(me, 0);
    else {
        g.drawn = g.front;
        if (g.front == K_NUMBER(me))
            return;
        place(me, 0);
        place(ot, g.still);
    }
}

/* Fills w + 1 columns and h + 1 rows of cells, down from (x, y). */
static void fill(uint8_t *c, uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t v)
{
    uint8_t i;

    ++w;
    ++h;
    do {
        i = h;
        do {
            --i;
            c[cell_of(x, y + i)] = v;
        } while (i);
        ++x;
    } while (--w);
}

/* The cells of the room in view: 0 floor, 0xFF wall, 0x80 + n a door, n + 1 furniture. */
void room_lay(void)
{
    spy_t *old = me;
    uint8_t *c;
    room_t *r;
    door_t *d;
    thing_t *t;
    const uint8_t *shape;
    uint8_t i, x, y;

    if (!(g.shared & 0x80))
        me = &spies[g.shared ? 1 : 0];
    c = cells[me->page];
    r = here = rooms + me->room;
    i = 0;
    do
        c[i] = 0;
    while (++i);
    y = 25;
    do {
        --y;
        i = O8(0x800F + y);
        c[O8(0x8028) + i] = 0xFF;
        c[(uint8_t)(O8(0x8028 + 22) + i)] = 0xFF;
    } while (y);
    x = 25;
    do {
        --x;
        i = O8(0x8028 + x);
        c[i + O8(0x800F)] = 0xFF;
        c[(uint8_t)(i + O8(0x800F + 24))] = 0xFF;
    } while (x);

    i = 6;
    do {
        --i;
        d = &r->door[i];
        if (d->to == 0xFF)
            continue;
        if (i < 2) {
            y = d->pos;
            x = O8(0x7FEF + i);
            fill(c, x, y - 5, 0, 5, 0x80 + i);
        } else {
            x = d->pos;
            y = O8(0x7FEF + i);
            if (i < 4)
                fill(c, x, y, 5, 0, 0x80 + i);
            else if (i == 4)
                fill(c, x - 1, y, 1, 0, 0x84);
            else if (d->to & 0x80) {
                fill(c, x - 3, y + 1, 7, 4, 0x86);
                fill(c, x - 2, y, 5, 4, 0x85);
            } else
                fill(c, x - 3, y + 1, 7, 5, 0x85);
        }
    } while (i);

    if (r->things) {
        g.t_way = r->things;
        t = r->thing;
        for (i = 1; i <= r->things; ++i, ++t) {
            if (t->kind == 0xFF)
                continue;
            shape = ORIG(O16(0x7F96 + 2 * t->kind));
            x = t->x;
            if (shape[1] & 0x80)
                x -= shape[1] & 0x7F;
            fill(c, x, t->y, shape[1] & 0x7F, shape[2], i);
        }
    }
    me->redraw = 1;
    me->colour = r->colour & 15;
    view_room(K_NUMBER(me));
    me = old;
}
