/* The turn of one spy. docs/map.md has the rules in words. */
#include "rules.h"

#define PRESSED(s)   (!((s)->stick & 0x10))
#define TOWARDS(s)   O8(0x827F + ((s)->stick & 15))
#define LOOK(d)      O8(0x829F + (uint8_t)((d) + SPY_K(K_NUMBER(me), K_LOOK)))
#define AT_AIRPORT(d) ((d) == 2 && g.airport == me->room)

/* The picture of a spy who moves is in a table by the direction and the step. */
#define TURN_NONE 0xFF

static void show(uint8_t frame);

/* The other spy's room has changed too. */
static void lay_other(void)
{
    turn_to(g.other);
    room_lay();
    turn_to(g.turn);
}

static void score_other(uint8_t what)
{
    turn_to(g.other);
    score(what);
    turn_to(g.turn);
}

/* ------------------------------------------------------------- secrets -- */

/* What lies with the briefcase is in it. With all four, the airport shows. */
static void case_fill(void)
{
    uint8_t c;
    door_t *d;

    for (c = 4; c; --c)
        if (g.place[c] == g.place[0] && g.where[c] == g.where[0])
            g.in_case[c] = 1;
    for (c = 4; c; --c)
        if (g.in_case[c] & 0x80)
            return;
    d = &room_at(g.airport)->door[2];
    if (d->to != 0xFF)
        return;
    d->to = g.airport;
    if (!(g.shared & 0x80) || ot->over || ot->dead || ot->map || ot->room != g.airport)
        return;
    lay_other();
}

/* What is in the briefcase is where the briefcase is. */
static void case_carry(void)
{
    uint8_t c;

    for (c = 4; c; --c)
        if (!(g.in_case[c] & 0x80)) {
            g.place[c] = g.place[0];
            g.where[c] = g.where[0];
        }
}

/* He loses what he holds. A secret goes into some furniture of the room. */
static void drop(void)
{
    uint8_t c, f;

    if (me->held >= H_CASE && me->held < H_CASE + 5) {
        c = me->held - H_CASE;
        room_here();
        for (;;) {
            f = here->things;
            for (;;) {
                chance();
                --f;
                if (f & 0x80)
                    break;
                if (f && (g.random & 1))
                    continue;
                if ((here->thing[f].has & 3) < 2)
                    goto hidden;
            }
        }
hidden:
        g.where[c] = f;
        g.place[c] = me->room;
        case_fill();
        case_carry();
    }
    me->held = H_NONE;
}

static void bag_mark(uint8_t c)
{
    uint8_t bit = O8(0x8609 + c);

    me->bag |= bit;
    if (ot->bag & bit) {
        ot->bag &= ~bit;
        score(2);
    }
}

/* What take() did. */
#define NOTHING 0
#define DONE    1
#define PUT     2       /* he put a secret into empty furniture: his turn is over */

static void put(uint8_t f)
{
    uint8_t c = me->held - H_CASE;

    g.place[c] = me->room;
    g.where[c] = f;
    case_fill();
    case_carry();
    me->held = H_NONE;
}

/* Is a secret in the furniture g.place_used? He takes it, or changes it for
 * the one that he holds. `loose`: where the original puts one that he puts
 * into furniture with no secret. It takes a register with another value. */
static uint8_t take(uint8_t loose)
{
    uint8_t c, i;

    for (c = 0; c != 5; ++c)
        if (g.place[c] == me->room && g.where[c] == g.place_used)
            break;
    if (c == 5) {
        if (me->held < H_CASE || me->held & 0x80)
            return NOTHING;
        put(loose);                         /* Fault */
        return PUT;
    }
    if (c)
        bag_mark(c);
    else
        for (i = 4; i; --i)
            if (!(g.in_case[i] & 0x80))
                bag_mark(i);
    me->sound = 6;
    if (!(me->held & 0x80)) {
        if (me->held >= H_CASE) {
            put(g.place_used);
            return DONE;
        }
        drop();
    }
    me->held = c + H_CASE;
    g.where[c] = THING_CARRIED | K_NUMBER(me);
    case_carry();
    return DONE;
}

/* ----------------------------------------------------------- the views -- */

/* Each spy has his own view again. */
static void part(void)
{
    spy_t *s;

    if (g.shared & 0x80)
        return;
    s = &spies[g.shared ^ 1];
    g.front = g.shared = APART;
    s->top = SPY_K(K_NUMBER(s), K_TOP);
    s->page = K_NUMBER(s);
    lay_other();
}

/* He comes into the room of the other: both drop what they hold. */
static void meet(void)
{
    g.shared = g.other;
    turn_to(0);
    drop();
    turn_to(1);
    drop();
    spies[0].fire = spies[1].fire = 0;
    spies[0].map = spies[1].map = 0;
    spies[0].redraw = spies[1].redraw = 0;
    spies[0].menu = spies[1].menu = 1;
    turn_to(g.turn);
    view_wipe(K_NUMBER(me));
    room_lay();
    me->page = ot->page;
    me->top = SPY_K(g.other, K_TOP);
    g.front = g.drawn = spies[0].y < spies[1].y;
}

static void trail_add(uint8_t door)
{
    uint8_t *t = g.trail[K_NUMBER(me)];
    uint8_t v = O8(0x85F4 + door);
    uint8_t old = t[me->trail];

    if (!(old & 0x80) && O8(0x86C7 + old) == v) {
        t[me->trail] = 0xFF;
        me->trail = me->trail ? me->trail - 1 : 9;
    } else {
        me->trail = me->trail == 9 ? 0 : me->trail + 1;
        t[me->trail] = v;
    }
    view_trail(K_NUMBER(me));
}

static void enter(uint8_t door)
{
    if (me->held == H_STRING)
        me->held = H_NONE;
    me->room = here->door[door].to & 0x7F;
    trail_add(door);
    g.seen[K_NUMBER(me)][me->room] = 1;
    if (me->room == ot->room && !ot->dead && !me->dead) {
        meet();
        return;
    }
    part();
    room_lay();
}

/* ------------------------------------------------------------- walking -- */

/* The other spy is in the way. */
static uint8_t in_way(void)
{
    if (me->fate && (!(me->fate & 0x80) || (me->fate & 7) == 1))
        return 0;
    if (apart(g.nx + 25, ot->x + 25) >= 5 || apart(g.ny, ot->y) >= 2)
        return 0;
    g.nx = me->x;
    g.ny = me->y;
    g.nz = me->z;
    return 1;
}

static uint8_t door_blocked(uint8_t door)
{
    if (ot->dead | ot->over)
        return 0;
    if ((here->door[door].to & 0x7F) != ot->room)
        return 0;
    return in_way();
}

static uint8_t cell_new(void)
{
    return cells[me->page][cell_of(g.nx, g.ny)];
}

/* Furniture that he opened closes when he walks away. */
static uint8_t close_all(void)
{
    uint8_t i, open = 0;

    room_here();
    for (i = 0; i != 3; ++i) {
        open |= here->thing[i].has;
        here->thing[i].has &= 0x7F;
    }
    if (!(open & 0x80))
        return 0;
    me->sound = 2;
    return 1;
}

/* He stands and looks where he went. */
static void face(void)
{
    me->stand = LOOK(me->dir >= 4 ? 1 : me->dir);
    show(me->stand);
}

static void stop(void)
{
    uint8_t d = me->dir;

    if (d >= 6)
        --me->phase;
    me->stand = LOOK(d);
    show(me->stand);
}

static void go(void)
{
    uint8_t at = me->walk[1];

    me->x = g.nx;
    me->z = g.nz;
    me->y = g.ny;
    if ((at == 4 || at == 3 || at == 1) && me->sound != 6)
        me->sound = 0;
    show(ORIG(O16(0x83D8 + 2 * me->gait))[at]);
}

static void step(void);

/* He is in the cells of an open door. */
static void through(uint8_t k)
{
    door_t *d = &here->door[k];

    me->door = k;
    if (k < 2) {
        if (k)
            me->clip_right = d->clip + 4;
        else
            me->clip_left = d->clip;
        go();
        return;
    }
    if (k < 4) {
        if (AT_AIRPORT(k)) {
            if (me->held == H_CASE && !((g.in_case[1] | g.in_case[2] | g.in_case[3] | g.in_case[4]) & 0x80)) {
                airport_start();
                return;
            }
            me->fate = me->guard = 0xC1;
            score(4);
            stop();
            return;
        }
        g.ny = O8(0x81EC + k);
        if (door_blocked(k)) {
            stop();
            return;
        }
        enter(k);
        go();
        return;
    }
    if (!(g.shared & 0x80) || (d->to & 0x7F) == ot->room) {
        if (ot->climb) {
            stop();
            return;
        }
    }
    if (me->dir >= 6)
        stop();
    else {
        if (!me->climb) {
            me->climb = k;
            g.ny = O8(0x7FEF + k);
            g.nx = d->pos;
        }
        go();
    }
}

/* The next step of a walk: the original has tables of the distance, one for each step. */
static void step(void)
{
    uint8_t at, v, k;

    if (me->stand != TURN_NONE) {
        show(me->stand);
        return;
    }
    if (g.turning != TURN_NONE) {
        show(g.turning);
        return;
    }
    if (--me->walk[1] & 0x80)
        me->walk[1] = me->walk[0];
    at = me->walk[1];

    v = me->y + ORIG(O16(0x83C0 + 2 * me->path[2]))[at];
    g.ny = v & 0x80 ? 0 : v < 25 ? v : 24;

    v = me->x + ORIG(O16(0x8398 + 2 * me->path[0]))[at];
    if (v & 0x80 && v < 0xE7) {
        g.nx = 0x15;
        if (!door_blocked(0))
            enter(0);
    } else if (!(v & 0x80) && v >= 0x1A) {
        g.nx = 0xEB;
        if (!door_blocked(1))
            enter(1);
    } else
        g.nx = v;

    v = me->z + ORIG(O16(0x83B6 + 2 * me->path[1]))[at];
    if (!me->climb)
        g.nz = v;
    else {
        me->door = v & 0x80 ? 4 : 5;
        if (me->climb == 5) {
            if (!(v & 0x80)) {
                if (v < 24)
                    g.nz = v;
                else if (door_blocked(5))
                    me->climb = 4;
                else {
                    enter(5);
                    me->upstairs = 0;
                    g.nz = 0xF2;
                }
            } else if (v < 0xFD)
                g.nz = v;
            else
                goto off;
        } else if (!(v & 0x80)) {
            if (v >= 5)
                g.nz = v;
            else
                goto off;
        } else if (v >= 0xF2) {
            g.nz = v;
            if (!(here->door[4].to & 0x80))
                me->climb = 5;
        } else if (door_blocked(4)) {
            me->climb = 5;
            g.nz = v;
        } else {
            enter(4);
            me->upstairs = 1;
            g.nz = 24;
        }
        goto moved;
off:
        g.ny += 5;
        if (g.ny >= 25)
            g.ny = 24;
        me->dir = 1;
        me->climb = 0;
        me->moving = 0;
        g.nz = 0;
    }
moved:
    if (!(g.shared & 0x80))
        in_way();
    v = cell_new();
    if (me->climb) {
        go();
        return;
    }
    me->door = 0xFF;
    if (v) {
        if (v < 0x80 || v == 0xFF) {
            stop();
            return;
        }
        k = v & 7;
        if (k != 6) {
            if (here->door[k].to & 0x80) {
                through(k);
                return;
            }
            if (k < 4) {
                stop();
                return;
            }
        }
    }
    me->clip_right = me->clip_left = 0;
    if (close_all())
        room_lay();
    go();
}

/* A walk in his direction begins with the picture `turning`. */
static void walk(uint8_t turning)
{
    const uint8_t *p = ORIG(O16(0x8344 + 2 * me->dir));

    g.turning = turning;
    me->stand = TURN_NONE;
    me->moving = 0xFF;
    me->walk[0] = p[0];
    me->walk[1] = 0;
    me->gait = p[1] + SPY_K(K_NUMBER(me), K_GAIT);
    me->path[0] = p[2];
    me->path[1] = p[3];
    me->path[2] = p[4];
    step();
}

static void move(void)
{
    uint8_t to = TOWARDS(me);
    uint8_t old = me->dir;
    uint8_t v = TURN_NONE;

    if (to == 0xFF) {
        me->stand = LOOK(old >= 4 ? 1 : old);
        me->frame = me->stand;
        g.nx = me->x;
        g.ny = me->y;
        g.nz = me->z;
        if (cell_new() == 0x85 && here->door[5].to & 0x80)
            through(5);
        else
            show(me->frame);
        return;
    }
    menu_close();
    if (to == old && me->moving) {
        me->stand = TURN_NONE;
        step();
        return;
    }
    me->dir = to;
    if (old < 4) {
        v = O8(0x828F + 4 * old + to);
        if (v != 0xFF)
            v = LOOK(v);
    }
    walk(v);
}

/* ----------------------------------------------- doors and furniture -- */

static void caught(uint8_t how)
{
    me->fate = how | 0xC0;
    drop();
    score(4);
}

static void set_trap(void)
{
    drop();
    ++me->planted;
    score(1);
    me->sound = 6;
}

static uint8_t guarded(uint8_t k)
{
    if (!AT_AIRPORT(k))
        return 0;
    if (me->held != H_CASE || (g.in_case[1] | g.in_case[2] | g.in_case[3] | g.in_case[4]) & 0x80) {
        me->fate = me->guard = 0xC1;
        drop();
        score(4);
    }
    return 1;
}

static void use_door(uint8_t k)
{
    door_t *d = &here->door[k];
    door_t *e = &room_at(d->to & 0x7F)->door[k ^ 1];
    uint8_t v, was_open = d->to & 0x80;

    if (!guarded(k)) {
        if (!was_open) {
            v = d->trap & 0xF0;
            if (v) {
                if (me->held != (v == 0x60 ? 2 : v > 0x60 ? 3 : 1)) {
                    me->fate = ((v >> 4) - 4) | 0xC0;
                    score(4);
                }
                d->trap &= 15;
                e->trap &= 15;
                drop();
                score(3);
                goto swing;
            }
            if (k < 4 && (me->held == H_STRING || me->held == H_BUCKET)) {
                v = me->held << 4;
                d->trap |= v;
                e->trap |= v;
                set_trap();
                return;
            }
        }
        if (me->door == k)
            return;
        if (!(g.shared & 0x80)) {
            if (ot->door == k)
                return;
        } else if ((d->to & 0x7F) == ot->room && (ot->door ^ 1) == k)
            return;
        me->sound = 3;
    }
swing:
    if (!AT_AIRPORT(k))
        e->to ^= 0x80;
    d->to ^= 0x80;
    if ((d->to & 0x7F) != ot->room || ot->dead | ot->over | ot->map || !(g.shared & 0x80) || AT_AIRPORT(k))
        return;
    lay_other();
}

/* The gun hangs on the furniture by a string, and he holds the other end. */
static void tie(thing_t *t)
{
    const uint8_t *shape = ORIG(O16(0x7F96 + 2 * t->kind));
    uint8_t pic = shape[3];
    uint8_t x = screen_x(t->x, t->y);

    x = (uint8_t)(x + O8(0x7F2E + pic) + 4) & 0xFC;
    me->hook[0] = me->hook[2] = x << 1;
    me->hook[1] = t->y + O8(0x7F62 + pic) + me->top;
    me->hook[3] = t->y + me->top - 0x18;
    ++me->held;
}

/* 0: his turn is over at once. */
static uint8_t use_thing(uint8_t f)
{
    thing_t *t = &here->thing[f];
    uint8_t v = t->trap;
    uint8_t done;

    if (v & 0x80) {
        v = (v & 7) - 4;
        if (v >= 4)
            --v;
        if (v != me->held) {
            v = t->trap;
            t->trap = 0;
            caught((v & 7) - 4);
            return 1;
        }
        t->trap = 0;
        drop();
        score(3);
    } else if (!(me->held & 0x80)) {
        if (me->held == H_GUN) {
            tie(t);
            return 1;
        }
        if (me->held == H_BOMB || me->held == H_SPRING) {
            t->trap = me->held | 0x80;
            set_trap();
            return 1;
        }
        g.place_used = f;
        if ((t->has & 3) == 2) {
            if (me->held >= H_CASE)
                return 1;
        } else {
            done = take(0);
            if (done == PUT)
                return 0;
            if (done)
                return 1;
        }
        drop();
    }
    v = t->has;
    t->has ^= 0x80;
    g.place_used = f;
    done = take(v);
    if (done == PUT)
        return 0;
    if (done)
        me->sound = 6;
    else if ((v & 3) != 2)
        me->sound = 2;
    else {
        me->held = (v & 12) >> 2;
        me->sound = 6;
    }
    return 1;
}

/* Looks at the next cell in front of him, and uses what is there when he holds fire. */
#define THING  0        /* a door or furniture, and he does not use it */
#define USED   1
#define EMPTY  2        /* floor or wall */
static uint8_t feel(void)
{
    uint8_t v, k;

    v = g.nx + O8(0x8330 + me->dir);
    g.nx = v;
    v += 25;
    if (v & 0x80)
        v = 0;
    if (v >= 0x33)
        v = 0x32;
    v -= 25;
    g.ny += O8(0x833A + me->dir);
    k = g.ny & 0x80 ? 0 : g.ny < 25 ? g.ny : 24;
    v = cells[me->page][cell_of(v, k)];
    me->under = v;
    if (v == 0 || v == 0xFF)
        return EMPTY;
    if (!(me->fire & 1))
        return THING;
    if (v < 0x80) {
        if (!(g.shared & 0x80))
            return EMPTY;
        if (!use_thing(v - 1))
            return USED;
    } else {
        k = v & 7;
        if (k >= 6)
            --k;
        use_door(k);
    }
    room_lay();
    room_here();
    me->fire = 0;
    return USED;
}

/* What is left of a turn when he is on his feet. */
static void look_ahead(void)
{
    g.nx = me->x;
    g.ny = me->y;
    if (me->fire & 1) {
        if (feel() != EMPTY || feel() != EMPTY)
            return;
        drop();
        return;
    }
    if (feel() == THING || feel() == THING) {
        if (!me->bumped) {
            me->bumped = 1;
            me->sound = 5;
            me->flash = 2;
        }
    } else
        me->bumped = 0;
}

/* ---------------------------------------------------------- the picture -- */

static void show(uint8_t frame)
{
    uint8_t low = 0;

    me->frame = frame;
    me->redraw = 0;
    if (me->fate & 0x80) {
        if ((me->fate & 7) != 1)
            goto end;
        me->frame = O8(0x82A7 + (((me->dir - 6) & 7) << 1) + K_NUMBER(me));
    }
    if (me->z && !(me->z & 0x80))
        low = me->top + 17;
    me->clip_low = low;
    if (me->held == H_STRING)
        me->sound = 0;
    spies_place();
    if (g.scene)
        return;
end:
    if (!(me->fate & 0x80))
        look_ahead();
}

/* ------------------------------------------------------ death and traps -- */

static void fate_new(void)
{
    me->fate &= ~0x40;
    me->held = 9;
    me->phase = 8;
    me->beat = 12;
    if (!(g.shared & 0x80)) {
        spies[0].redraw = spies[1].redraw = 0;
        g.drawn = g.front;
        turn_to(g.front ^ 1);
        spies_place();
        turn_to(g.turn);
    } else if (me->redraw) {
        spies_place();
        me->redraw = 0;
    }
    if ((me->fate & 7) == 1) {
        me->dir += 6;
        me->beat = 2;
        return;
    }
    g.still = !(g.shared & 0x80) && (me->fate & 7) >= 2 && (me->fate & 7) < 5;
}

/* The guard shuts the door. */
static void guard_shut(void)
{
    door_t *d = &room_at(g.airport)->door[2];

    me->guard = 0;
    if (d->to == 0xFF)
        return;
    d->to &= 0x7F;
    me->sound = 3;
}

static void rise(void)
{
    me->fate = me->beat = 1;
    room_lay();
}

/* A trap does its work. The angel comes next. 1: the turn went on as a walk. */
static uint8_t caught_go(void)
{
    uint8_t k = me->fate & 7;
    uint8_t n;

    if (me->fate & 0x40) {
        fate_new();
        return 0;
    }
    if (!(--me->beat & 0x80))
        return 0;
    if (!(me->held & 0x80)) {
        ot->wait = 40;
        me->held = H_NONE;
        if (!k)
            me->sound = 7;
        else if (k == 1) {
            --me->phase;
            walk(TURN_NONE);
            return 1;
        }
    }
    if (k == 1) {
        me->beat = 0;
        if (me->phase != 7) {
            me->sound = 1;
            spies[0].flash = 0x84;          /* Fault: also when it is the black spy */
            me->dir -= 6;
            me->moving = 0;
            guard_shut();
            rise();
            return 0;
        }
        step();
        return 1;
    }
    if (--me->phase & 0x80) {
        g.still = 0;
        if (k == 2) {
            me->flash = 4;
            me->phase = 8;
            me->fate = me->beat = 2;
            room_lay();
        } else
            rise();
        return 0;
    }
    me->beat = 2;
    if (k == 3 && me->phase & 1)
        me->sound = 8;
    if (!k)
        spies[0].flash = 0x82;
    n = 8 * k + me->phase;
    k = 0;
    if (n >= 0x20 && n < 0x28) {
        k = 1;
        if (n & 1)
            me->sound = 8;
    }
    view_effect(K_NUMBER(me), n, k ? O8(0x85DA + n) : 0, k ? O8(0x85E2 + n) : 0);
    return 0;
}

static void angel(void)
{
    uint8_t v;

    if (--me->beat & 0x80) {
        me->beat = 1;
        --me->z;
    }
    if ((uint8_t)(me->top + me->y + me->z) >= (uint8_t)(me->top - 14)) {
        me->sound = 0;
        v = (me->beat & 1) + SPY_K(K_NUMBER(me), K_ANGEL);
        show(v);
        return;
    }
    me->fate = 0;
    part();
    view_wipe(K_NUMBER(me));
    me->grave = 0x90;
    ++me->dead;
    if (me->late) {
        me->over = me->late;
        view_late(K_NUMBER(me));
    }
}

/* The gun: he falls to pieces, then the angel. */
static void shot_go(void)
{
    if (--me->beat & 0x80) {
        me->beat = 3;
        if (--me->phase & 0x80) {
            --me->fate;
            room_lay();
            angel();
            return;
        }
        me->flash = O8(0x82B3 + me->phase);
        me->sound = 9;
    }
    show(O8(0x82C4 + 2 * me->phase + K_NUMBER(me)));
}

static void again(void)
{
    me->dead = me->z = me->x = me->upstairs = me->posing = 0;
    me->pose = 0xFF;
    trail_clear(K_NUMBER(me));
    me->y = 12;
    me->room = ot->room == 0;
    g.seen[K_NUMBER(me)][me->room] = 1;
    room_lay();
}

static void blow_up(void)
{
    me->fate = 0xC0;
    me->map = 0;
    menu_close();
    drop();
    if (me->y >= 12 && me->x >= 25) {
        if (me->x < 60)
            me->x = 24;
        else if (me->x < 0xEB)
            me->x = 0xEB;
    }
    room_lay();
}

/* 1: a time bomb goes off in his room. */
static uint8_t bombs(void)
{
    uint8_t n;

    if (me->bomb) {
        n = --me->bomb;
        if (me->bombed == me->room) {
            if (!--n)
                return 1;
            goto tick;
        }
    }
    if (ot->bombed != me->room || !ot->bomb)
        return 0;
    n = ot->bomb;
    if (n == 1)
        return 1;
tick:
    if ((n & 3) != 3)
        me->sound = 6;
    return 0;
}

/* ----------------------------------------------------------- the fight -- */

static void hit(uint8_t dx, uint8_t swing, uint8_t before)
{
    uint8_t n, v;

    if (!before || apart(before, swing) != 2)
        return;
    n = 4 * swing + me->side + K_NUMBER(me);
    v = O8(0x82FA + n);
    if (v == 0xFF || !reach(dx, O8(0x830E + n)) || ot->pose == v)
        return;
    ot->pose = v;
    ot->posing = 6;
    ot->heal = 25;
    ot->sound = 1;
    ++ot->hits;
    score_other(7);
}

static void club(uint8_t swing, uint8_t loud)
{
    uint8_t v = O8(0x82E6 + (uint8_t)(4 * swing + me->side + K_NUMBER(me)));

    if (v != me->club && swing) {
        if (loud)
            me->sound = 1;
        me->club = v;
    }
    show(me->club);
}

/* 0: he walks. */
static uint8_t fight(void)
{
    uint8_t dx, v, before;

    dx = (spies[1].x + 25) - (spies[0].x + 25);
    if ((uint8_t)(spies[1].x + 25) >= (uint8_t)(spies[0].x + 25)) {
        spies[0].side = 0;
        spies[1].side = 2;
    } else {
        spies[0].side = 2;
        spies[1].side = 0;
    }
    if (dx & 0x80)
        dx = -dx;
    if (me->pose & 0x80 && me->fire & 1) {
        me->fire = 0;
        me->swing = 1;
        club(1, 0);
        return 1;
    }
    me->moving = 0;
    me->dir = me->side;
    if (!(me->pose & 0x80)) {
        if (--me->posing) {
            show(me->pose);
            return 1;
        }
        me->pose = 0xFF;
        if (me->fire & 0x80)
            return 0;
    }
    v = O8(0x82D6 + (me->stick & 15));
    if (v && v != me->swing) {
        before = me->swing;
        me->swing = v;
        hit(dx, v, before);
    }
    club(v, 1);
    return 1;
}

/* -------------------------------------------------------- the trapulator -- */

static void trapulator(void)
{
    uint8_t k = me->stick & 15;
    uint8_t n;

    if (me->menu == 0x80) {
        me->menu_x = me->menu_y = 0;
        ++me->menu;
        me->menu_wait = 2;
    }
    if (--me->menu_wait)
        return;
    me->menu_wait = 4;
    if (TOWARDS(me) != 0xFF) {
        if (~k & 12)
            me->menu_x ^= 1;
        else if (k & 2)
            me->menu_y = me->menu_y ? me->menu_y - 1 : 2;
        else
            me->menu_y = me->menu_y == 2 ? 0 : me->menu_y + 1;
    }
    if (!PRESSED(me)) {
        me->menu = 0x82;
        return;
    }
    if (me->menu != 0x82)
        return;
    n = 2 * me->menu_y + me->menu_x;
    if (n == 5) {
        g.shared = APART;
        view_map(K_NUMBER(me));
        me->map = 1;
        score(6);
    } else if ((uint8_t)(2 * g.last_room) < me->planted)
        me->sound = 9;
    else if (n == 4) {
        if (!me->bomb) {
            me->bombed = me->room;
            me->bomb = 200;
        }
    } else
        me->held = O8(0x8B9C + n);
    menu_close();
    me->fire = 0;
}

/* ------------------------------------------------------------- the turn -- */

void rules_turn(void)
{
    uint8_t v;

    room_here();
    g.turning = TURN_NONE;
    if (me->wait)
        --me->wait;
    if (me->robot && !g.scene)
        rules_think();
    me->stick = me->robot ? me->mind : me->keys;
    if (me->over) {
        g.wait += 16;
        return;
    }
    if (me->dead) {
        me->climb = 0;
        g.wait += 16;
        if (--me->grave)
            return;
        again();
    }
    v = 0;
    if (me->late) {
        if (!(me->late & 0x80)) {
            me->late = 0x81;
            v = 1;
        }
    } else if (bombs()) {
        score(4);
        v = 1;
    }
    if (v) {
        blow_up();
    } else if (!me->late) {
        if (me->map) {
            if (PRESSED(me)) {
                me->map = 0;
                room_lay();
                view_trail(K_NUMBER(me));
            } else {
                g.wait += 11;
                me->blink ^= 1;
                view_blink(K_NUMBER(me));
                return;
            }
        }
        if (me->menu & 0x80) {
            g.wait += 10;
            trapulator();
            return;
        }
    }
    if (me->fate) {
        if (me->fate & 0x80) {
            if (!caught_go())
                face();
        } else if (me->fate >= 2)
            shot_go();
        else
            angel();
        return;
    }
    if (me->wait) {
        show(((me->wait & 2) >> 1) + SPY_K(K_NUMBER(me), K_LAUGH));
        return;
    }
    if (me->climb) {
        if (me->climb == me->dir)
            step();
        else {
            me->dir = me->climb;
            walk(TURN_NONE);
        }
        return;
    }
    if (!me->fire)
        me->menu = 1;
    if (!(me->fire & 0x80)) {
        if (!PRESSED(me))
            me->fire = 0x80;
    } else if (PRESSED(me)) {
        me->fire = 1;
        if (!(g.shared & 0x80)) {
            move();
            return;
        }
        if (me->held == H_NONE && TOWARDS(me) == 0xFF) {
            if (--me->menu & 0x80) {
                me->menu = 0x80;
                trapulator();
                return;
            }
        } else
            me->menu = 1;
    }
    if (me->hits >= 10) {
        me->hits = 0;
        score(5);
        ot->wait = 40;
        score_other(0);
        rise();
        face();
        return;
    }
    if (me->pose & 0x80) {
        if (me->hits && !--me->heal) {
            --me->hits;
            me->heal = 25;
        }
        if (g.shared & 0x80 || me->fire & 0x80) {
            move();
            return;
        }
    }
    if (!fight())
        move();
}

void rules_pass(void)
{
    g.other = g.turn;
    g.turn ^= 1;
    turn_to(g.turn);
    if (!(g.front & 0x80) && spies[0].y != spies[1].y)
        g.front = spies[0].y < spies[1].y;
    rules_turn();
}
