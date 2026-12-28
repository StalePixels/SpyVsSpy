/* The computer plays the black spy. It has a list of aims, `p_`, the last
 * first, and the way to that aim, `s_`: a place in each room, and the door.
 * It answers with keys, as a player does. docs/map.md describes it. */
#include "rules/rules.h"

/* The kinds of an aim. 0xFF: fetch the secret p_with. */
#define P_PLAIN  0      /* use the trapulator, or drop what is held */
#define P_GO     1      /* be there */
#define P_USE    2      /* use the door or the furniture p_at there */
#define P_LEAVE  3      /* the airport */

/* Keys, active low. */
#define K_NONE   0xFF
#define K_FIRE   0xEF
#define K_UP     0xFE
#define K_DOWN   0xFD
#define K_LEFT   0xFB
#define K_RIGHT  0xF7

/* me->mode: 0xFF no aim, or these. */
#define M_ACROSS 8      /* first to the right column, then to the row */
#define M_LEAVE  16
#define M_THING  32
#define M_DOOR   64
#define M_THERE  128

#define P        me->plan
#define FREE_HAND (me->held & 0x80)
#define SECRET_HELD (me->held >= H_CASE && me->held < H_CASE + 5)

static uint8_t close_to(uint8_t a, uint8_t b)
{
    return apart(a, b) < 2;
}

static uint8_t near_x(void)
{
    return close_to(me->x + 25, g.s_x[0] + 25);
}

static uint8_t near_y(void)
{
    return close_to(me->y, g.s_y[0]);
}

/* Puts the aim that g.goal_room, g.t_x and the others describe at place P. */
static void aim_put(void)
{
    g.p_x[P] = g.t_x;
    g.p_y[P] = g.t_y;
    g.p_room[P] = g.goal_room;
    g.p_at[P] = g.t_at;
    g.p_with[P] = g.t_with;
    g.p_kind[P] = g.kind;
    g.p_careful[P] = g.careful;
}

static void aim_room(uint8_t room)
{
    g.goal_room = room;
    g.t_at = g.t_with = g.t_x = 0;
    g.t_y = 12;
    aim_put();
}

static void aim_here(void)
{
    g.careful = 1;
    aim_room(me->room);
}

/* Furniture i of `here`. The original also comes here with the mark of a
 * secret that a spy carries, and then takes the offsets from bytes behind its
 * table. A fault. */
static uint8_t here_byte(uint16_t table, uint8_t i)
{
    uint16_t a = table + i;
    uint8_t at = a >= 0x8890 && a < 0x88D2 ? flips[(uint8_t)(a - 0x8890)] : O8(a);

    return ((uint8_t *)here)[at];
}

static void aim_thing(uint8_t i)
{
    const uint8_t *shape;
    uint8_t kind;

    g.t_at = i + 1;
    g.t_x = here_byte(0x883A, i);
    g.t_y = here_byte(0x883D, i);
    kind = here_byte(0x8837, i);
    if (kind < 9) {
        shape = ORIG(O16(0x7F96 + 2 * kind));
        g.t_y += shape[2] >> 1;
        if (shape[1] & 0x80)
            g.t_x -= shape[1] & 0x7F;
        else
            g.t_x += shape[1];
    }
    aim_put();
}

static void aim_secret(uint8_t c)
{
    g.goal_room = g.place[c];
    here = room_at(g.goal_room);
    g.t_with = 1;
    aim_thing(g.where[c]);
}

static void place_at_door(uint8_t k)
{
    uint8_t pos = here->door[k].pos;
    uint8_t wall = O8(0x7FF5 + k);

    if (k < 2) {
        g.t_x = wall;
        g.t_y = pos;
    } else {
        g.t_x = pos;
        g.t_y = wall;
    }
    g.t_y += O8(0x8001 + k);
    g.t_x += O8(0x7FFB + k);
}

static void aim_door(uint8_t k)
{
    place_at_door(k);
    g.t_at = k | 0x80;
    aim_put();
}

/* Gets the trap or cure n: from the trapulator, or furniture. */
static void aim_menu(uint8_t n)
{
    g.t_x = O8(0x8B8F + n);
    g.t_y = O8(0x8B95 + n);
    g.goal_room = g.aim_room = me->room;
    g.waited = 0;
    g.t_at = 0;
    g.kind = P_PLAIN;
    g.careful = 0;
    g.t_with = g.t_way + 4;
    aim_put();
}

/* What he holds goes back in its list: he must lay it down first. 0: he cannot. */
static uint8_t aim_keep(uint8_t k)
{
    if (FREE_HAND)
        return 1;
    if (!SECRET_HELD)
        return 0;
    g.t_door = k;
    ++P;
    g.p_with[P] = me->held - H_CASE;
    g.p_kind[P] = 0xFF;
    return 1;
}

/* Sets trap n at k: gets it, goes there and uses it. */
static void plan_trap(uint8_t k, uint8_t n)
{
    g.t_door = k;
    n += chance() & 1;
    g.t_way = n;
    P += 2;
    if (n == 3)
        ++P;
    aim_menu(n);
    --P;
    here = room_at(me->room);
    g.kind = P_USE;
    g.careful = 1;
    if (g.t_way >= 2) {
        if (g.t_way == 3) {         /* the gun: its string goes to furniture first */
            k = here->things;
            do
                --k;
            while (k && chance() & 1);
            g.aim_door = 0xFF;
            aim_thing(k);
            --P;
        }
        g.aim_door = g.t_door;
        aim_door(g.t_door);
    } else {
        g.aim_door = 0xFF;
        aim_thing(g.t_door);
    }
    P += 2;
    if (g.t_way == 3)
        ++P;
    g.kind = P_GO;
    aim_here();
}

/* The start of a new list. */
static void plan_new(void)
{
    uint8_t mine, his, i, v;

    if (!(chance() & 7) && g.found < 4) {
        ++P;                        /* the map */
        g.map_time = 0;
        aim_menu(5);
        ++P;
        g.kind = P_GO;
        aim_here();
        return;
    }
    mine = !(spies[1].held >= H_CASE && spies[1].held < H_CASE + 5) ? 0 : spies[1].held == H_CASE ? 1 : 2;
    his = !(spies[0].held >= H_CASE && spies[0].held < H_CASE + 5) ? 0 : spies[0].held == H_CASE ? 1 : 2;
    v = O8(0x8648 + (uint8_t)(O8(0x863D + mine) + O8(0x8640 + his) + O8(0x8643 + g.found)));
    g.careful = 0;
    ++P;
    g.kind = P_USE;
    if (v == 1) {
        aim_secret(0);
        return;
    }
    if (v == 2) {
        /* a secret that is not in the briefcase, and not behind a trap */
        for (i = 4; i; --i) {
            his = g.order[i];
            if (!(g.in_case[his] & 0x80) || g.where[his] & 0x80)
                continue;
            mine = O8(0x8843 + (uint8_t)(g.where[his] - 1));    /* Fault: one too low */
            if (!(((uint8_t *)room_at(g.place[his]))[mine] & 0x80))
                break;
        }
        if (!i)
            for (i = 4; i; --i) {
                his = g.order[i];
                if (g.in_case[his] & 0x80 && !(g.where[his] & 0x80))
                    break;
            }
        aim_secret(g.order[i]);
        return;
    }
    g.kind = P_GO;
    if (v == 3) {
        aim_here();
        return;
    }
    if (v == 5 && spies[1].clock[2] >= spies[0].clock[2]) {
        aim_room(g.airport);
        return;
    }
    if (v == 4 || v == 5) {
        aim_room(ot->room);
        return;
    }
    g.t_at = 0x82;
    g.t_with = 0;
    g.goal_room = g.airport;
    here = room_at(g.airport);
    g.t_x = here->door[2].pos + O8(0x7FFD);
    g.t_y = O8(0x7FF7) + O8(0x8003);
    g.kind = P_LEAVE;
    aim_put();
}

/* ------------------------------------------------------------ the way -- */

static uint8_t is_goal(uint8_t room)
{
    room_t *r;
    uint8_t i, want;

    if (!g.seek)
        return g.goal == room;
    want = (uint8_t)((g.seek - 1) << 2) | 2;
    r = room_at(room);
    i = r->things;
    do {
        --i;
        if (r->thing[i].has == want) {
            g.seek_thing = i;
            g.goal = g.seek_room = room;
            return 1;
        }
    } while (i);
    return 0;
}

/* Goes out from the room in rings, to g.goal or to a room with the cure g.seek. */
static void way_find(void)
{
    uint8_t ring = 0, room = me->room, n, k, to;
    door_t *d;

    g.length = 0;
    for (n = 0; n != ROOMS; ++n)
        g.dist[n] = 0;
    if (is_goal(room))
        goto found;
    g.dist[room] = 0xFF;
    n = 0;
    goto first;
    do {
        n = ROOMS;
        do {
            --n;
            if (g.dist[n] != ring)
                continue;
            room = n;
first:
            d = room_at(room)->door + 6;
            k = 6;
            do {
                --k;
                --d;
                to = d->to & 0x7F;
                if (to == 0x7F || (g.avoid && d->trap & 0xF0) || (k == 2 && room == g.airport))
                    continue;
                if (!g.dist[to]) {
                    g.dist[to] = ring + 1;
                    g.from[to] = room;
                    g.by[to] = k;
                }
                if (is_goal(to))
                    goto found;
            } while (k);
        } while (n);
        ++ring;
    } while (++g.length < ROOMS - 1);
    g.avoid |= 0x80;
    return;
found:
    g.goal_room = g.goal;
}

/* WORKAROUND(z88dk array-same-index-one-read): the plain form is `k = g.by[n]` in way_note.
 * With g.from[n] after it, zsdcc reads only one of the two. */
static uint8_t door_into(uint8_t n)
{
    return g.by[n];
}

/* The steps of the way, from the goal back. */
static void way_note(void)
{
    uint8_t n = g.goal_room, k;

    while (n != me->room) {
        k = door_into(n);
        n = g.from[n];
        here = room_at(n);
        place_at_door(k);
        g.t_door = n;
        ++me->steps;
        g.s_x[me->steps] = g.t_x;
        g.s_y[me->steps] = g.t_y;
        g.s_room[me->steps] = n;
        g.s_at[me->steps] = k | 0x80;
    }
}

static void step_take(void)
{
    uint8_t n = me->steps;

    g.s_x[0] = g.s_x[n];
    g.s_y[0] = g.s_y[n];
    g.s_at[0] = g.s_at[n];
    g.s_room[0] = g.s_room[n];
    me->mode = M_ACROSS;
}

/* ----------------------------------------------------------- the keys -- */

/* Is the cell of s_at[0] beside him? g.t_with says where. */
static uint8_t beside(void)
{
    uint8_t n = 8, x, y;

    do {
        --n;
        x = me->x + O8(0x8675 + n) + 25;
        if (x & 0x80)
            x = 0;
        if (x >= 0x33)
            x = 0x32;
        y = me->y + O8(0x867E + n);
        if (y & 0x80)
            y = 0;
        if (y >= 24)
            y = 24;
        g.t_with = n;
        if (cells[me->page][cell_of(x - 25, y)] == g.s_at[0])
            return 1;
    } while (n);
    return 0;
}

static uint8_t arrived(void)
{
    me->mode = 0xFF;
    return K_NONE;
}

static uint8_t step_next(void)
{
    if (!--me->steps)
        return arrived();
    step_take();
    return K_NONE;
}

static uint8_t wander(void)
{
    uint8_t v = chance();

    me->mode = v & 8;
    return O8(0x8687 + (v & 7));
}

static uint8_t to_row(uint8_t y)
{
    return y < me->y ? K_UP : K_DOWN;
}

static uint8_t to_column(uint8_t x)
{
    return (uint8_t)(x + 25) < (uint8_t)(me->x + 25) ? K_LEFT : K_RIGHT;
}

/* First the row, then the column, or the other way. me->stuck: there is a hole
 * or something else between, and he goes round it. */
static uint8_t walk_keys(void)
{
    uint8_t x = me->x + 25;

    if (near_x() && near_y()) {
        if (g.fighting)
            return K_NONE;
        if (me->steps == 1 && g.p_kind[P] == P_GO)
            return arrived();
        if (!beside())
            return chance() & 1 ? to_column(g.s_x[0]) : to_row(g.s_y[0]);
        return 0;
    }
    if (g.s_at[0] != 0x85 && (me->under == 0x85 || me->under == 0x86)
        && room_at(g.s_room[0])->door[5].to & 0x80)
        me->stuck = 1;
    if (me->mode & M_ACROSS)
        goto across;
down:
    if (!near_y()) {
        if (!me->stuck)
            return to_row(g.s_y[0]);
        if (x >= 8 && x < 0x2B)
            goto turn_across;
        return to_column(0x19);
    }
    if (near_x())
        return to_column(g.s_x[0]);
turn_across:
    me->mode |= M_ACROSS;
    me->stuck = 0;
across:
    if (!near_x()) {
        if (!me->stuck)
            return to_column(g.s_x[0]);
        if ((uint8_t)(g.s_x[0] + 25) < x ? x >= 11 : x < 40)
            return to_row(12);
    } else if (near_y())
        return to_row(g.s_y[0]);
    me->mode &= ~M_ACROSS;
    me->stuck = 0;
    goto down;
}

/* He is where the door or the furniture is. Turns to it and uses it. */
static uint8_t use_keys(void)
{
    uint8_t k;
    door_t *d;

    if (me->mode & M_THERE) {
again:
        if (g.door_time) {
            if (!--g.door_time) {
                if (me->door & 0x80) {
                    me->mode = 4;
                    return K_NONE;
                }
                g.door_time = 8;
            }
            return O8(0x8699 + g.door_door);
        }
        if (me->under != g.s_at[0]) {
            if (!beside())
                g.t_with = chance() & 3;
            return O8(0x8687 + g.t_with);
        }
        if ((g.aim_door | 0x80) == g.s_at[0] && g.s_room[0] == g.aim_room && !(me->door & 0x80)) {
            g.door_door = me->door;
            g.door_time = 4;
            goto again;
        }
        me->mode &= ~M_THERE;
        g.tried = me->fire >> 7;
        g.tries = 10;
        me->mode |= g.s_at[0] & 0x80 ? M_DOOR : M_THING;
        if (!(me->mode & M_DOOR))
            goto furniture;
        goto door;
    }
    if (me->mode & M_DOOR) {
door:
        if (!g.tried && !(me->fire & 0x80))
            return K_NONE;
        g.tried = 1;
        if (!--g.tries)
            return wander();
        k = g.s_at[0] & 7;
        d = &here->door[k];
        if (g.aim_door == k && g.s_room[0] == g.aim_room) {
            if (d->to & 0x80)
                return K_FIRE;
            if (!g.waited && !(me->fire & 0x80))
                return K_NONE;
            g.waited = 1;
            if (!FREE_HAND)
                return K_FIRE;
            g.waited = 0;
            g.aim_door = 0xFF;
            return step_next();
        }
        if (!(d->to & 0x80))
            return K_FIRE;
        me->mode &= ~M_DOOR;
        me->mode |= M_LEAVE;
        if (me->steps < 2)
            return arrived();
        goto leave;
    }
    if (me->mode & M_THING) {
furniture:
        if (!g.tried && !(me->fire & 0x80))
            return K_NONE;
        g.tried = 1;
        if (!--g.tries)
            return wander();
        if (!(me->fire & 0x80) && !(me->fire & 1))
            return step_next();
        return K_FIRE;
    }
leave:
    if (me->room != g.s_room[0])
        return step_next();
    k = g.s_at[0] & 7;
    g.t_with = k;
    if (!(here->door[k].to & 0x80))
        return wander();
    return O8(0x8690 + k);
}

static uint8_t way_keys(void)
{
    uint8_t v;

    if (g.s_room[0] != me->room)
        return step_next();
    if (!(me->mode & (M_THERE | M_DOOR | M_THING | M_LEAVE))) {
        if (g.s_at[0] == 0x85 || (me->steps == 1 && g.p_kind[P] == P_GO) || !beside()) {
            v = walk_keys();
            if (v)
                return v;
        }
        me->mode |= M_THERE;
        g.door_time = 0;
    }
    return use_keys();
}

/* ----------------------------------------------------------- the fight -- */

static uint8_t flee_keys(void)
{
    uint8_t v;

    if (g.iq < 3 && !(g.iq == 2 ? chance() & 0xF0 : chance() & 1))
        return O8(0x8687 + (g.random & 7));
    v = chance();
    if (!(v & 15))
        return v & 0x80 ? K_UP : K_DOWN;
    if (me->y < ot->y) {
        if (me->y >= 6)
            return K_UP;
    } else if (me->y < 19)
        return K_DOWN;
    v = me->x + 25;
    if (v < 15)
        return K_RIGHT;
    if (v < 35) {
        v = me->mind | 0xF3;
        if (v != 0xFF)
            return v;
        if (!(chance() & 1))
            return K_RIGHT;
    }
    return K_LEFT;
}

static uint8_t fight_keys(void)
{
    uint8_t v;

    if (ot->fate | ot->dead)
        return K_NONE;
    if (!g.fighting) {
        g.fighting = 1;
        me->mind = K_NONE;
        me->blow = chance() & 1;
    }
    g.t_at = me->x + 25;
    g.gap = apart(ot->x + 25, g.t_at);
    if (me->hits >= 5 && (!reach(g.gap, me->blow) || me->hits >= ot->hits || ot->stick & 0x10))
        return flee_keys();
    if (!reach(g.gap, me->blow)) {
        v = chance() & 1;
        g.s_y[0] = ot->y;
        v = O8(0x8322 + (((ot->y >> 1) & 0xFE) | v)) - 2;
        if (g.t_at < (uint8_t)(ot->x + 25))
            v = -v;
        v += ot->x;
        if (v & 0x80) {
            if (v < 0xE8)
                v = 0xE8;
        } else if (v >= 25)
            v = 25;
        g.s_x[0] = v;
        me->mode = chance() & 8;
        return walk_keys();
    }
    v = me->mind;
    if (!(v & 0x10) && (v & 15) != 15) {
        if (!(--me->tempo & 0x80))
            return v;
        me->tempo = 2;
        if (!(--me->rounds & 0x80))
            return v ^ ((v & 3) == 3 ? 12 : 3);
    }
    me->blow = chance() & 1;
    me->rounds = 1;
    me->tempo = O8(0x8A0E + g.iq);
    return me->blow ? 0xEE : 0xE7;
}

/* ------------------------------------------------------------ the aims -- */

void mind_reset(void)
{
    uint8_t i, v;
    spy_t *s = &spies[1];

    g.map_time = s->plan = g.waited = g.fighting = g.p_kind[0] = g.busy = 0;
    s->steps = 1;
    s->mode = g.aim_door = g.aim_room = g.passed = 0xFF;
    v = (chance() & 3) + 1;
    g.order[0] = 0;
    for (i = 4; i; --i) {
        g.order[i] = v;
        v = v == 4 ? 1 : v + 1;
    }
}

/* A trap is on the way. The aim can become the cure of it. 1: there is a new list. */
static uint8_t trap_seen(void)
{
    uint8_t i, n, v, safe, detour;

    if (g.busy || (!FREE_HAND && !SECRET_HELD))
        return 0;
    if (g.iq < 3 && chance() & 3) {
        g.busy = 1;
        return 0;
    }
    n = g.iq - 1;
    if (!n)
        n = 1;
    i = me->steps;
    g.t_at = n;
    for (;;) {
        g.t_way = i;
        g.danger = g.s_room[i];
        here = room_at(g.danger);
        g.gate = v = g.s_at[i];
        if (v & 0x80) {
            v = here->door[v & 7].trap & 0xF0;
            if (v) {
                v = v == 0x60 ? 3 : 4;
                goto seen;
            }
        }
        --g.t_way;
        i = g.t_way;
        if (!i)
            break;
        if (!--g.t_at)
            break;
    }
    g.danger = g.s_room[1];
    here = room_at(g.danger);
    v = g.s_at[1];
    if (!v || v & 0x80)
        return 0;
    g.gate = v - 1;
    v = here->thing[g.gate].trap;
    if (!(v & 0x80))
        return 0;
    v = (v & 7) - 3;
    if (spies[1].steps >= 4)
        return 0;
seen:
    g.seek = v;
    g.avoid = 1;
    way_find();
    safe = 0;
    if (!(g.avoid & 0x80))
        safe = g.length < 3 ? 1 : 2;
    g.t_way = safe;
    detour = 0;
    if (me->steps >= 2 && g.gate & 0x80) {
        g.goal = g.s_room[1];
        g.seek = 0;
        g.avoid = 1;
        way_find();
        if (!(g.avoid & 0x80))
            detour = (uint8_t)(g.length - me->steps) < 8 ? 1 : 2;
    }
    g.t_with = detour;
    v = O8(0x8623 + (g.found >= 3)) + O8(0x8625 + detour) + O8(0x8628 + safe);
    g.busy = 1;
    v = O8(0x862B + v);
    if (v == 1)
        return 1;
    if (v == 2)
        return 0;
    if (me->steps >= 2)
        ++P;
    if (!FREE_HAND) {
        g.p_with[P] = me->held - H_CASE;
        g.p_kind[P] = 0xFF;
        ++P;
    }
    g.kind = P_USE;
    g.careful = 1;
    g.goal_room = g.danger;
    here = room_at(g.danger);
    if (g.gate & 0x80)
        aim_door(g.gate & 7);
    else
        aim_thing(g.gate);
    ++P;
    g.goal_room = g.seek_room;
    here = room_at(g.seek_room);
    aim_thing(g.seek_thing);
    ++P;
    g.kind = P_GO;
    aim_here();
    return 1;
}

/* On his way he sees a good place for a trap. 1: a new list. */
static uint8_t trap_chance(void)
{
    uint8_t v, e, k;

    if (g.busy)
        return 0;
    here = room_at(me->room);
    v = g.s_room[0];
    if (v == g.passed || v != me->room)
        return 0;
    g.passed = v;
    if (!FREE_HAND && !(spies[1].held >= H_CASE && spies[1].held < H_CASE + 5))
        return 0;
    v = g.s_at[me->steps];
    if (!v)
        return 0;
    if (v < 0x80) {
        if (me->steps >= 2 || chance() & 3)
            return 0;
        e = (v & 7) - 1;
        g.t_skip = e;
        if (!aim_keep(e) || here->thing[e].trap & 0x80)
            return 0;
        k = here->things;
        do {
            --k;
            if (k != g.t_skip && (here->thing[k].has & 3) != 2) {
                plan_trap(k, 0);
                goto planned;
            }
        } while (k);
        return 0;
    }
    e = v & 7;
    if (me->steps < 4)
        return 0;
    g.t_skip = e;
    if (e >= 3 || (chance() & 7) >= 3 || here->door[e].trap & 0xF0)
        return 0;
    k = 4;
    do {
        --k;
        if (k == g.t_skip || here->door[k].to == 0xFF || here->door[k].trap & 0xF0)
            continue;
        if (k == 2 && g.s_room[0] == g.airport)
            return 0;
        if (!aim_keep(k))
            return 0;
        plan_trap(k, 2);
        goto planned;
    } while (k);
    return 0;
planned:
    ++P;
    g.busy = 1;
    return 1;
}

/* Takes the aim at P, and finds the way to it. */
static void aim_take(void)
{
    here = room_at(me->room);
    g.s_x[1] = g.p_x[P];
    g.s_y[1] = g.p_y[P];
    g.s_room[1] = g.goal = g.p_room[P];
    g.s_at[1] = g.p_at[P];
    g.seek = 0;
    me->still = 0;
    me->steps = 1;
    way_find();
    way_note();
    here = room_at(me->room);
    step_take();
    g.passed = g.s_room[0];
}

/* The next aim of the list. A secret that is no longer there is left out. */
static void aim_next(void)
{
    uint8_t c;

    for (;;) {
        me->mode = M_ACROSS;
        if (--P & 0x80)
            plan_new();
        for (;;) {
            here = room_at(me->room);
            c = g.p_kind[P];
            if (!c) {
                g.busy = 0;
                return;
            }
            if (c != 0xFF) {
                g.busy = g.avoid = g.p_careful[P];
                aim_take();
                return;
            }
            g.busy = 0;
            c = g.p_with[P];
            if (g.where[c] & 0x80 || (c && !(g.in_case[c] & 0x80)))
                break;
            g.careful = 0;
            g.kind = P_USE;
            aim_secret(c);
        }
    }
}

/* The trapulator and the map: the keys for an aim of kind P_PLAIN. */
static uint8_t plain_keys(void)
{
    if (me->menu & 0x80) {
        if (FREE_HAND) {
            if (g.p_y[P] != me->menu_y)
                return K_DOWN;
            if (g.p_x[P] != me->menu_x)
                return K_RIGHT;
            return chance() | K_FIRE;
        }
    } else if (me->map) {
        if (!g.map_time)
            g.map_time = 40;
        if (g.map_time < 2)
            return K_FIRE;
        --g.map_time;
        return K_NONE;
    } else {
        if (g.map_time == 1)
            --g.map_time;
        else if (g.p_with[P] != me->held) {
            g.s_at[0] = 0;
            if (me->under) {
                if (!beside())
                    g.t_with = chance() & 7;
                return O8(0x8687 + g.t_with);
            }
            return me->mind == 0xFF ? K_FIRE : K_NONE;
        }
    }
    me->mode = 0xFF;
    return K_NONE;
}

static uint8_t keys(void)
{
    uint8_t k;
    room_t *r;

    if (me->mode == 0xFF) {
        k = g.p_kind[P];
        if (k == P_LEAVE)
            return K_UP;
        if (k == P_GO && g.p_careful[P] && !FREE_HAND)
            return chance() | K_FIRE;
        aim_next();
    }
    for (;;) {
        k = g.p_kind[P];
        if (!k)
            return plain_keys();
        if (k == P_USE && trap_chance()) {
            aim_next();
            continue;
        }
        if (trap_seen()) {
            aim_take();
            continue;
        }
        break;
    }
    here = room_at(me->room);
    if (g.s_room[0] >= O8(0x80A3 + g.level))
        goto lost;
    k = g.s_at[0];
    if (k) {
        r = room_at(g.s_room[0]);
        if (k & 0x80)
            k = r->door[k & 7].to;
        else {
            if (--k >= r->things)
                goto lost;
            k = r->thing[k].kind;
        }
        if (k == 0xFF)
            goto lost;
    }
    return way_keys();
lost:
    mind_reset();
    return K_NONE;
}

void mind_think(void)
{
    uint8_t c;

    if (me->fate | me->dead) {
        me->mind = g.reset = K_NONE;
        return;
    }
    if (g.reset) {
        g.reset = 0;
        mind_reset();
    }
    if (me->wait) {
        me->mind = K_NONE;
        return;
    }
    me->stuck = 0;
    if ((me->mind & 15) != 15 && me->x == me->was[0] && me->y == me->was[1] && me->z == me->was[2]) {
        if (++me->still >= 2) {
            me->still = 0;
            ++me->stuck;
        }
    }
    me->was[0] = me->x;
    me->was[1] = me->y;
    me->was[2] = me->z;
    if (!(g.shared & 0x80))
        c = fight_keys();
    else {
        if (g.fighting)
            mind_reset();
        g.found = 0;
        for (c = 4; c; --c)
            if (!(g.in_case[c] & 0x80))
                ++g.found;
        c = keys();
    }
    me->mind = c;
    room_here();
}
