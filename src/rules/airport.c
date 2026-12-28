/* The end of a game: a spy with the briefcase is at the airport. */
#include "rules.h"

/* Seven points for each second on his clock. */
static void time_bonus(void)
{
    uint8_t seconds = me->clock[1], minutes = me->clock[2], low, c;

    while (seconds | minutes) {
        if (!seconds) {
            seconds = 0x59;
            low = minutes & 15;
            minutes -= low ? 1 : 7;
        } else {
            low = seconds & 15;
            seconds -= low ? 1 : 7;
        }
        c = 0;
        me->score[0] = bcd_add(me->score[0], 7, &c);
        me->score[1] = bcd_add(me->score[1], 0, &c);
        if (c) {
            if (me->owes & 0x80)
                me->owes = 0;
            else
                me->score[1] = 0x99;
        }
    }
    if (me->owes & 0x80)
        me->score[0] = me->score[1] = 0;
}

/* He walks to the left. In the middle he stops, and laughs. */
static uint8_t walk_on(void)
{
    if (me->wait)
        return 1;
    if (!g.waved && me->x < 4) {
        ++g.waved;
        me->wait = 20;
        return 1;
    }
    if (me->x & 0x80 && me->x < 0xEF) {
        g.scene = 0x81;
        return 0;
    }
    me->mind = 0xFB;
    return 1;
}

void airport_start(void)
{
    uint8_t i;

    spies[0].ticking = spies[1].ticking = 0;
    view_wipe(0);
    view_wipe(1);
    i = 0;
    do
        cells[0][i] = cells[1][i] = 0;
    while (++i);
    for (i = 0; i != 2; ++i) {
        spies[i].top = SPY_K(i, K_TOP);
        spies[i].bag = 0;
        spies[i].page = i;
        spies[i].bomb = 0;
    }
    me->held = me->pose = me->mind = 0xFF;
    g.front = g.drawn = APART;
    g.shared = K_NUMBER(me);
    me->wait = me->late = me->hits = me->moving = me->redraw = me->z = 0;
    ot->x = ot->y = 0;
    me->robot = 1;
    me->dir = 3;
    me->fire = 0x80;
    me->x = 14;
    me->y = 17;
    g.still = 0;
    me->frame = K_NUMBER(me) ? 17 : 5;
    g.scene = 0x80;
    time_bonus();
    g.waved = 0;
    g.plane_x = 0;
    g.plane_y = 45;
    view_airport(K_NUMBER(me));
    walk_on();
}

uint8_t airport_pass(void)
{
    rules_turn();
    g.wait += 24;
    return walk_on();
}

/* The plane goes 2 pixels on, and up by 1 in every 8. 0: it is gone. */
uint8_t airport_fly(void)
{
    g.plane_x += 2;
    if (g.plane_x >= 0xD2)
        return 0;
    if (g.plane_x >= 16 && !(g.plane_x & 7))
        --g.plane_y;
    return 1;
}
