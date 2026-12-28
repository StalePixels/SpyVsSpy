/* A new game: the building of a level, and the two spies in it. */
#include "rules.h"

/* The original keeps the count of a level's rooms where its other code has a
 * temporary, so the computer player reads these at times: g.t_at, g.t_way. */

static void doors_make(uint8_t rooms_n, const uint8_t *plan)
{
    uint8_t r, i, v, single;
    room_t *q, *to;
    door_t *d, *e;

    for (r = 0; r != rooms_n; ++r, plan += O8(0x8072)) {
        q = room_at(r);
        for (i = 0; i != 6; ++i) {
            d = &q->door[i];
            d->to = plan[i];
            d->pos = 0x80;
            d->trap = 4;
        }
        if (r == g.airport)
            q->door[2].to = r;
        q->colour = O8(0x81F2 + (chance() & 31)) & (plan[5] == 0xFF ? 0x8F : 0x0F);
    }
    for (r = 0; r != rooms_n; ++r) {
        q = room_at(r);
        i = 6;
        do {
            --i;
            d = &q->door[i];
            if (d->pos != 0x80 || d->to == 0xFF)
                continue;
            single = i == 2 && r == g.airport;
            to = room_at(d->to & 0x7F);
            e = &to->door[i ^ 1];
            v = chance() & 3;
            d->trap = v;
            if (!single)
                e->trap = v;
            v = O8((i < 2 ? 0x8007 : 0x800B) + v);
            d->pos = v;
            if (!single)
                e->pos = v;
        } while (i);
        i = 6;
        do {
            --i;
            d = &q->door[i];
            v = O8(0x7FEF + i);
            if (i < 2)
                v = screen_x(v, d->pos);
            else
                v += spies[0].top;
            d->clip = v & 0xFC;
        } while (i);
    }
}

/* The furniture of a room depends on where its doors are. */
static void things_make(room_t *q)
{
    uint8_t i, n, k, v, mask, kind, empty;
    const uint8_t *list;
    thing_t *t;

    do {
        n = 0;
        empty = 0;
        t = q->thing;
        i = 3;
        do {
            --i;
            list = ORIG(O16(0x8215 + 2 * i));
            k = q->door[i].trap;
            if (i == 2 && k == 4) {
                k = q->door[4].trap;
                if (k == 4)
                    k = q->door[5].trap;
            }
            k <<= i == 2 ? 3 : 2;
            mask = O8(0x8212 + i);
            v = list[(uint8_t)(k + (chance() & mask))];
            if (v == 0xFF)
                continue;
            kind = (g.random & mask) + O8(0x826B + i);
            list = ORIG(O16(0x7F96 + 2 * kind));
            t->kind = kind;
            if (i < 2) {
                t->x = list[0];
                t->y = v;
            } else {
                t->x = v;
                t->y = list[0];
            }
            t->has = O8(0x826E + kind);
            t->trap = 0;
            if (!t->has)
                empty = 1;
            ++t;
            ++n;
        } while (i);
        q->things = n;
        g.t_way = n;
    } while (!empty);
}

/* Each of the five secrets goes into furniture of a room of its own. */
static void secrets_hide(uint8_t rooms_n)
{
    uint8_t rarity = O8(0x80BB + (g.level & 7));
    uint8_t mask, n, r, i, f, rounds;
    room_t *q;

again:
    for (i = 0; i != 5; ++i)
        g.place[i] = 0xFF;
    mask = 31;
    n = 0;
    for (rounds = 0; rounds != 2; ++rounds) {
        for (r = 0; r != rooms_n; ++r) {
            for (i = 0; i != 5; ++i)
                if (g.place[i] == r)
                    break;
            if (i == 5) {
                q = room_at(r);
                f = q->things;
                while (f) {
                    --f;
                    if (q->thing[f].kind == 0xFF || q->thing[f].has)
                        continue;
                    if ((chance() & mask) >= rarity)
                        continue;
                    g.place[n] = r;
                    g.where[n] = f;
                    ++n;
                    break;
                }
            }
            if (n == 5)
                return;
        }
        mask = 0;
    }
    goto again;
}

void level_make(void)
{
    uint8_t l = g.level & 7;
    uint8_t rooms_n = O8(0x80A3 + l);
    uint8_t r;

    g.airport = ORIG(O16(0x8198 + 2 * l))[chance() & 3];
    g.last_room = rooms_n - 1;
    g.seen[0][0] = g.seen[1][0] = 1;
    for (r = 0; r != 2; ++r)
        spies[r].room = spies[r].upstairs = 0;
    doors_make(rooms_n, ORIG(O16(0x8073 + 2 * l)));
    for (r = 0; r != rooms_n; ++r)
        things_make(room_at(r));
    secrets_hide(rooms_n);
    if (g.hide)
        room_at(g.airport)->door[2].to = 0xFF;
}

/* What is left of the last game goes: before the menu. */
void spies_clear(void)
{
    uint8_t n = 2;
    spy_t *s;

    g.scene = 0;
    do {
        --n;
        s = &spies[n];
        s->over = s->sound = s->robot = s->ticking = s->flash = s->bag = s->late = 0;
        s->clock[0] = s->clock[1] = s->clock[2] = s->credit = 0;
        s->menu = 1;
        s->second = 10;
        s->held = s->stick = s->mind = s->keys = 0xFF;
    } while (n);
}

void trail_clear(uint8_t n)
{
    uint8_t i;

    spies[n].trail = 0;
    for (i = 0; i != 10; ++i)
        g.trail[n][i] = 0xFF;
}

void spies_start(void)
{
    uint8_t n, i;
    uint8_t *p;
    spy_t *s;

    for (n = 0; n != 2; ++n) {
        s = &spies[n];
        p = (uint8_t *)s;
        for (i = 0; i != 28; ++i)
            p[i] = 0;
        s->x = n ? 5 : 0xFB;
        s->y = 12;
        s->door = s->swing = s->pose = 0xFF;
        s->fire = 0x80;
        s->top = SPY_K(0, K_TOP);
        trail_clear(n);
    }
    spies[0].club = O8(0x82E6);
    spies[1].club = O8(0x82E7);
    rules_unthink();
    for (i = 0; i != 5; ++i)
        g.in_case[i] = 0xFF;
    for (i = 1; i != ROOMS; ++i)
        g.seen[0][i] = g.seen[1][i] = 0;
    g.still = 0;
    g.turn = g.front = g.shared = g.drawn = 0;
    g.other = 1;
    turn_to(0);
    room_lay();
    me->redraw = 0;
}
