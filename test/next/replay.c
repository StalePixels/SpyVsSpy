/* Plays each turn of a log of turns.lua again, from the state at its start, and compares the end
 * with the start of the next one. With no arguments it writes where some of the state is. */
#include <stdio.h>
#include <stddef.h>
#include <string.h>
#include "rules/rules.h"

uint8_t original[65536];
uint8_t entropy(void) { return 0x5A; }
void view_room(uint8_t n) { (void)n; }
void view_wipe(uint8_t n) { (void)n; }
void view_map(uint8_t n) { (void)n; }
void view_blink(uint8_t n) { (void)n; }
void view_effect(uint8_t n, uint8_t p, uint8_t x, uint8_t y) { (void)n; (void)p; (void)x; (void)y; }
void view_late(uint8_t n) { (void)n; }
void view_spy(uint8_t n, uint8_t s) { (void)n; (void)s; }
void view_airport(uint8_t n) { (void)n; }
void view_trail(uint8_t n) { (void)n; }
void rules_think(void) { mind_think(); }
void rules_unthink(void) { mind_reset(); }

#define SIZE (2 * sizeof(spy_t) + sizeof rooms + sizeof cells + sizeof g + sizeof flips)
static uint8_t was[SIZE], is[SIZE], now[SIZE];

static void state(uint8_t *p, int set)
{
    struct { void *at; size_t n; } part[] = { { spies, sizeof spies }, { rooms, sizeof rooms }, { cells, sizeof cells }, { &g, sizeof g }, { flips, sizeof flips } };
    for (int i = 0; i != 5; p += part[i++].n)
        if (set) memcpy(part[i].at, p, part[i].n); else memcpy(p, part[i].at, part[i].n);
}

/* what the interrupt and the keys change between two turns */
static int free_byte(size_t i)
{
    if (i >= 2 * sizeof(spy_t))
        return i == 2 * sizeof(spy_t) + sizeof rooms + sizeof cells + offsetof(game_t, wait);
    i %= sizeof(spy_t);
    return i == 15 || i == 30 || i == 52 || (i >= 54 && i <= 57) || i == 60 || i == 66 || i == 70;
}

int main(int argc, char **argv)
{
    int turn, bad = 0;
    FILE *f;

    if (argc < 3) {
        printf("size %zu\nseed %zu\nother %zu\n", sizeof g, offsetof(game_t, seed), offsetof(game_t, other));
        return 0;
    }
    f = fopen(argv[1], "rb");
    fseek(f, 221, SEEK_SET); fread(original + 0x4000, 1, 7168, f);
    fseek(f, 7414, SEEK_SET); fread(original + 0x5DC0, 1, 41535, f);
    fclose(f);
    f = fopen(argv[2], "rb");
    if (!f || fread(was, 1, SIZE, f) != SIZE) { printf("no turn came\n"); return 1; }
    for (turn = 1; fread(is, 1, SIZE, f) == SIZE; ++turn) {
        state(was, 1);
        rules_pass();
        state(now, 0);
        for (size_t i = 0; i != SIZE; ++i)
            if (now[i] != is[i] && !free_byte(i) && ++bad < 10)
                printf("turn %d: byte %zu is %02x, not %02x\n", turn, i, is[i], now[i]);
        if (bad) { printf("DIFFERENT at turn %d\n", turn); return 1; }
        memcpy(was, is, SIZE);
    }
    printf("equal: %d turns\n", turn);
    return 0;
}
