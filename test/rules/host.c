/* The rules on this computer, beside a log of the original.
 * host TAPE LOG LIST PLAYERS LEVEL IQ HIDE SEED FRAMES */
#include <stdio.h>
#include <stdlib.h>
#include <stddef.h>
#include <string.h>
#include "rules/rules.h"

uint8_t original[65536];
#define SIZE (0x1200 + 36 * 41 + 512)
static uint8_t want[SIZE];
static uint8_t rows[256];

/* What a turn has done, for test/rules/time.py. */
static int rooms_drawn, wipes, maps, effects, trails;

uint8_t entropy(void) { return 0x5A; }
void view_room(uint8_t n) { (void)n; rooms_drawn += 10 + rooms[spies[n].room].things; }
void view_wipe(uint8_t n) { (void)n; ++wipes; }
void view_map(uint8_t n) { (void)n; ++maps; }
void view_blink(uint8_t n) { (void)n; }
void view_effect(uint8_t n, uint8_t p, uint8_t x, uint8_t y) { (void)n; (void)p; (void)x; (void)y; ++effects; }
void view_late(uint8_t n) { (void)n; }
void view_spy(uint8_t n, uint8_t s) { (void)n; (void)s; }
void view_airport(uint8_t n) { (void)n; }
void view_trail(uint8_t n) { (void)n; ++trails; }
void rules_think(void) { mind_think(); }
void rules_unthink(void) { mind_reset(); }

static const struct { int from, n; size_t to; const char *name; } G[] = {
#define V(a, f) { a, sizeof g.f, offsetof(game_t, f), #f }
    V(0x87FA, airport), V(0x8802, other), V(0x8803, turn), V(0x8804, front), V(0x8805, shared), V(0x87FE, in_case[1]),
    V(0x87FF, in_case[2]), V(0x8800, in_case[3]), V(0x8801, in_case[4]), V(0x8806, trail), V(0x8846, seen[0]), V(0x886B, seen[1]),
    V(0x8F22, last_room), V(0x8F23, where), V(0x8F28, place), V(0x8F09, seed), V(0x8F0B, random), V(0x8820, busy),
    V(0x8821, fighting), V(0x8822, waited), V(0x8823, aim_door), V(0x8824, aim_room), V(0x89DA, map_time), V(0x8B10, reset),
    V(0x8B11, found), V(0x8B16, passed), V(0x8B0D, door_time), V(0x8AAC, p_kind), V(0x8ABC, p_x), V(0x8ACC, p_y),
    V(0x8ADC, p_room), V(0x8AEC, p_with), V(0x8AFC, p_at), V(0x8A14, s_x), V(0x8A3A, s_y), V(0x8A60, s_room), V(0x8A86, s_at),
    V(0x87FC, still),
};
/* bytes of a spy that only the original's drawing uses, or that this program does not keep */
static int unused(int i)
{
    return i == 4 || (i >= 31 && i <= 34) || i == 45 || (i >= 49 && i <= 51) || (i >= 60 && i <= 60) || (i >= 74 && i <= 81)
        || i == 42 || i == 8 || (i >= 101 && i <= 114);
}
#define AT(a) ((a) - 0x86E3)

static int compare(int turn)
{
    int n, i, bad = 0;

    for (n = 0; n != 2; ++n)
        for (i = 0; i != sizeof(spy_t); ++i) {
            uint8_t a = ((uint8_t *)&spies[n])[i], b = want[AT(0x86EE + 139 * n) + i];
            if (!unused(i) && a != b && ++bad < 12)
                printf("turn %d: spy %d byte %d is %02x, not %02x\n", turn, n, i, a, b);
        }
    for (n = 0; n != sizeof G / sizeof *G; ++n)
        for (i = 0; i != G[n].n; ++i) {
            uint8_t a = ((uint8_t *)&g)[G[n].to + i], b = want[AT(G[n].from) + i];
            if (a != b && ++bad < 12)
                printf("turn %d: g.%s + %d is %02x, not %02x\n", turn, G[n].name, i, a, b);
        }
    for (i = 0; i != 36 * 41; ++i)
        if (((uint8_t *)rooms)[i] != want[0x1200 + i] && ++bad < 12)
            printf("turn %d: room %d byte %d is %02x, not %02x\n", turn, i / 41, i % 41, ((uint8_t *)rooms)[i], want[0x1200 + i]);
    for (n = 0; n != 2; ++n)
        for (i = 0; i != 253; ++i)
            if (cells[n][i] != want[0x1200 + 36 * 41 + 256 * n + i] && spies[n].page == n && ++bad < 12)
                printf("turn %d: cell %d of view %d is %02x, not %02x\n", turn, i, n, cells[n][i], want[0x1200 + 36 * 41 + 256 * n + i]);
    return bad;
}

static uint8_t keys_of(int n)
{
    int i, c = 0;
    uint8_t *row = original + (n ? 0x87DE : 0x8753), *bit = row + 5;

    for (i = 0; i != 5; ++i)
        c = c << 1 | ((rows[row[i]] | bit[i]) == 0xFF);
    return c | 0xE0;
}

int main(int argc, char **argv)
{
    FILE *f = fopen(argv[1], "rb"), *log;
    int turn, i, frames;
    static struct { int turn, a, b, key; } todo[4096];
    int todos = 0;
    char line[200];
    uint32_t time;
    FILE *times = getenv("SPY_TIMES") ? fopen(getenv("SPY_TIMES"), "w") : 0;

    (void)argc;
    fseek(f, 221, SEEK_SET); fread(original + 0x4000, 1, 7168, f);
    fseek(f, 7414, SEEK_SET); fread(original + 0x5DC0, 1, 41535, f);
    fclose(f);
    memset(rows, 0xFF, 256);
    f = fopen(argv[3], "r");
    while (fgets(line, sizeof line, f)) {
        char w[20]; int t, a, b;
        if (sscanf(line, "open %d", &t) == 1) {
            todo[todos].turn = t; todo[todos++].key = 2;
        } else if (sscanf(line, "%19s %d %i %i", w, &t, &a, &b) == 4 && strcmp(w, "snap")) {
            todo[todos].turn = t; todo[todos].a = a; todo[todos].b = b; todo[todos++].key = !strcmp(w, "key");
        }
    }
    fclose(f);
    memcpy(rooms, original + 0xE200, sizeof rooms);
    memcpy(flips, original + 0x85B2, 66);
    memcpy(spies, original + 0x86EE, sizeof(spy_t));
    memcpy(spies + 1, original + 0x8779, sizeof(spy_t));
    memcpy(cells, original + 0xF5D8, 512);
    for (i = 0; i != sizeof G / sizeof *G; ++i)
        memcpy((uint8_t *)&g + G[i].to, original + G[i].from, G[i].n);
    g.level = atoi(argv[5]) - 1;
    g.iq = atoi(argv[6]);
    g.hide = atoi(argv[7]);
    g.seed = strtol(argv[8], 0, 0);
    frames = atoi(argv[9]);
    spies_clear();
    for (i = 0; i != 2; ++i)
        spies[i].clock[2] = original[0x8BAA + g.level];
    level_make();
    spies_start();
    spies[0].ticking = spies[1].ticking = 1;
    spies[1].robot = atoi(argv[4]) < 2;
    log = fopen(argv[2], "rb");
    for (turn = 0; fread(&time, 4, 1, log) == 1 && fread(want, 1, SIZE, log) == SIZE; ++turn) {
        if (times && turn)
            fprintf(times, "%u %d %d %d %d %d %d %d %d %d %d %d %d %d %d\n", time, g.wait, rooms_drawn, wipes, maps, effects, trails,
                    g.shared & 0x80 ? 0 : 1, g.front == g.turn, me->frame, ot->frame, me->robot, me->dead | me->over, me->map | (me->menu >> 7), me->fate);
        rooms_drawn = wipes = maps = effects = trails = 0;
        if (g.scene == 0x81) {
            printf("equal: %d turns, then the %s spy leaves\n", turn, g.turn ? "black" : "white");
            return 0;
        }
        if (spies[0].over && spies[1].over) {
            printf("equal: %d turns, then the time of both is up\n", turn);
            return 0;
        }
        if (compare(turn)) {
            printf("DIFFERENT at turn %d: spy %d, room %d, x %d y %d dir %d held %02x fate %02x mode %02x\n", turn, g.turn, me->room,
                   (int8_t)me->x, me->y, me->dir, me->held, me->fate, me->mode);
            return 1;
        }
        for (i = 0; i != todos; ++i)
            if (todo[i].turn == turn + 1) {
                if (todo[i].key == 2) {
                    for (int d = 0; d != 36 * 6; ++d)
                        if (rooms[d / 6].door[d % 6].to < 36)
                            rooms[d / 6].door[d % 6].to |= 0x80;
                } else if (todo[i].key)
                    rows[todo[i].a] = todo[i].b;
                else {
                    int a = todo[i].a, k, n, v = todo[i].b;
                    for (n = 0; n != 2; ++n)
                        if (a >= 0x86EE + 139 * n && a < 0x86EE + 139 * n + (int)sizeof(spy_t))
                            ((uint8_t *)&spies[n])[a - 0x86EE - 139 * n] = v;
                    for (k = 0; k != sizeof G / sizeof *G; ++k)
                        if (a >= G[k].from && a < G[k].from + G[k].n)
                            ((uint8_t *)&g)[G[k].to + a - G[k].from] = v;
                    if (a >= 0xE200)
                        ((uint8_t *)rooms)[a - 0xE200] = v;
                }
            }
        for (i = 0; i != frames; ++i) {
            clock_frame();
            spies[0].keys = keys_of(0);
            spies[1].keys = keys_of(1);
        }
        g.wait = 0;
        if (g.scene)
            airport_pass();
        else
            rules_pass();
    }
    printf("equal: %d turns\n", turn);
    return 0;
}
