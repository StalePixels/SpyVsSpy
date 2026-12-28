#ifndef RULES_H
#define RULES_H

/* The rules of the game: docs/map.md describes them. Nothing here draws or
 * touches the hardware. The functions at the end of this file are what the
 * rules ask of the rest of the program. The rules also compile for the
 * computer (-DHOST), and test/rules runs them beside the original. */

#include <stdint.h>

/* A byte or a word of the original's tables, by its address in the original. */
#ifdef HOST
extern uint8_t original[65536];
#define ORIG(a)   (original + (uint16_t)(a))
#else
/* MMU2 and MMU3 hold the original's 0x6000 to 0x9FFF during play. */
#define ORIG(a)   ((const uint8_t *)((uint16_t)(a) - 0x2000))
#endif
#define O8(a)     (*ORIG(a))
#define O16(a)    (*(const uint16_t *)ORIG(a))

/* One spy. The bytes have the order of the original's record. */
typedef struct {
    uint8_t owes;           /* 0: 0x80 when the score is below zero */
    uint8_t score[2];       /* 1: BCD, low first */
    uint8_t stuck;          /* 3: the computer walks around something */
    uint8_t spare4;
    uint8_t under;          /* 5: the cell in front */
    uint8_t bomb;           /* 6: passes until his time bomb goes off */
    uint8_t wait;           /* 7: passes that he laughs */
    uint8_t blink;          /* 8 */
    uint8_t map;            /* 9: looks at the map */
    uint8_t z;              /* 10: height on a ladder */
    uint8_t dir;            /* 11: 0 left, 1 down, 2 right, 3 up, 4 and 5 climb. +6 in a trap */
    uint8_t page;           /* 12: the view he is in */
    uint8_t dead;           /* 13 */
    uint8_t over;           /* 14: out of the game */
    uint8_t late;           /* 15: his time is up */
    uint8_t clip_left;      /* 16 */
    uint8_t clip_right;     /* 17 */
    uint8_t clip_low;       /* 18 */
    uint8_t climb;          /* 19: 4 up, 5 down, 0 not on a ladder */
    uint8_t moving;         /* 20 */
    uint8_t fate;           /* 21: 0x80 + trap: caught, then 2 and 1 */
    uint8_t planted;        /* 22: traps set */
    uint8_t bumped;         /* 23 */
    uint8_t posing;         /* 24 */
    uint8_t redraw;         /* 25: not used here */
    uint8_t hits;           /* 26 */
    uint8_t guard;          /* 27: the guard has the airport door */
    uint8_t x, y;           /* 28, 29 */
    uint8_t second;         /* 30: counts to the next second of `credit` */
    uint8_t box[4];         /* 31: not used here */
    uint8_t door;           /* 35: the door he stands in */
    uint8_t swing;          /* 36 */
    uint8_t pose;           /* 37: the picture of a blow he took */
    uint8_t fire;           /* 38: 0x80 up, 1 down, 0 used */
    uint8_t top;            /* 39: line of the screen where the floor starts */
    uint8_t club;           /* 40: the picture of his club */
    uint8_t room;           /* 41 */
    uint8_t colour;         /* 42: not used here */
    uint8_t plan;           /* 43: depth of the computer's list */
    uint8_t steps;          /* 44 */
    uint8_t spare45;
    uint8_t mode;           /* 46 */
    uint8_t trail;          /* 47 */
    uint8_t upstairs;       /* 48 */
    uint8_t icon[3];        /* 49: not used here */
    uint8_t ticking;        /* 52: the clock runs */
    uint8_t robot;          /* 53: the computer plays */
    uint8_t clock[3];       /* 54: hundredths, seconds, minutes, BCD */
    uint8_t credit;         /* 57: seconds to add, or 0x80 + seconds to take */
    uint8_t sx, sy;         /* 58, 59: his feet on the screen, sx in 2 pixels */
    uint8_t keys;           /* 60: what the player holds, active low */
    uint8_t held;           /* 61: H_ */
    uint8_t stick;          /* 62 */
    uint8_t mind;           /* 63: what the computer holds, as `keys` */
    uint8_t grave;          /* 64 */
    uint8_t bombed;         /* 65: the room with his time bomb */
    uint8_t sound;          /* 66: the sound he asks for */
    uint8_t menu;           /* 67: 0x80 and up: the trapulator is in use */
    uint8_t beat;           /* 68 */
    uint8_t phase;          /* 69 */
    uint8_t flash;          /* 70: frames that his view is white */
    uint8_t was[3];         /* 71 */
    uint8_t line[8];        /* 74: not used here */
    uint8_t hook[4];        /* 82: the string: x and y at the furniture, x and y above it */
    uint8_t bag;            /* 86: what he has had, for the panel */
    uint8_t stand;          /* 87 */
    uint8_t still;          /* 88 */
    uint8_t heal;           /* 89 */
    uint8_t blow;           /* 90 */
    uint8_t side;           /* 91: 0 faces right in a fight, 2 left */
    uint8_t frame;          /* 92: his picture */
    uint8_t walk[2];        /* 93: length, place */
    uint8_t tempo;          /* 95 */
    uint8_t gait;           /* 96 */
    uint8_t path[3];        /* 97: dx, dz, dy */
    uint8_t rounds;         /* 100 */
    uint8_t keymap[10];     /* 101: not used here */
    uint8_t spare111[4];
    uint8_t menu_x, menu_y; /* 115 */
    uint8_t menu_wait;      /* 117 */
} spy_t;

/* What a spy holds. */
#define H_CUTTER      0     /* 0 to 3: the cure of a trap */
#define H_BOMB        4
#define H_SPRING      5
#define H_BUCKET      6
#define H_GUN         7
#define H_STRING      8     /* the gun, with its string tied to furniture */
#define H_CASE        10    /* 10: the briefcase. 11 to 14: what belongs in it */
#define H_NONE        0xFF

/* A door of a room: 0 left, 1 right, 2 back, 3 front, 4 up, 5 down. */
typedef struct {
    uint8_t to;             /* the room behind it, + 0x80 when open. 0xFF: no door */
    uint8_t pos;
    uint8_t clip;
    uint8_t trap;           /* high half: 6 bucket, 8 gun */
} door_t;

typedef struct {
    uint8_t kind, x, y;
    uint8_t has;            /* low bits 2: a cure, its number * 4. 0x80: open */
    uint8_t trap;           /* 0x80 + H_BOMB or H_SPRING */
} thing_t;

typedef struct {
    door_t door[6];
    uint8_t things;
    thing_t thing[3];
    uint8_t colour;
} room_t;

#define ROOMS 36
#define THING_CARRIED 0x80
#define APART 0xFF

/* The computer's list of aims, and its way to the first. */
#define PLANS 16
#define STEPS 38

typedef struct {
    uint8_t scene;          /* 0 play, 0x80 at the airport, 0x81 the plane */
    uint8_t airport;
    uint8_t other, turn;
    uint8_t front;          /* the spy who is in front, or APART */
    uint8_t shared;         /* the view that both are in, or APART */
    uint8_t in_case[5];     /* 1 to 4: 1 in the briefcase, 0xFF not */
    uint8_t trail[2][10];
    uint8_t seen[2][ROOMS + 1];
    uint8_t last_room;
    uint8_t where[5];       /* the place of a secret: its furniture, or THING_CARRIED + spy */
    uint8_t place[5];       /* its room */
    uint8_t turning;        /* the picture between two directions */
    uint8_t level, iq, hide;
    uint16_t seed;
    uint8_t random;
    uint8_t nx, ny, nz;     /* where the spy wants to go */
    uint8_t place_used;     /* the furniture in use */
    uint8_t still;          /* a trap hides the spy in front */
    uint8_t waved, plane_x, plane_y;    /* the airport */
    uint8_t drawn;          /* `front` at the last placing */
    uint8_t wait;           /* what the pass has waited, in units of WAIT_T T-states */
    /* The computer player. test/rules/rules.py has the original's address of each. */
    uint8_t busy;           /* it goes on with its aim, and looks for no trap */
    uint8_t fighting;
    uint8_t waited, aim_door, aim_room, map_time, reset;
    uint8_t found;          /* secrets in the briefcase */
    uint8_t careful;        /* the new aim looks out for traps */
    uint8_t kind;           /* P_ of the new aim */
    uint8_t avoid;          /* the way goes round traps. + 0x80: there is no way */
    uint8_t goal, seek, passed, danger, gate, length, goal_room, seek_room, seek_thing;
    uint8_t door_time, door_door, tried, tries;
    uint8_t t_door, t_way, t_at, t_skip, t_with, t_x, t_y, gap;
    uint8_t p_kind[PLANS], p_careful[PLANS], p_x[PLANS], p_y[PLANS], p_room[PLANS], p_with[PLANS], p_at[PLANS];
    uint8_t s_x[STEPS], s_y[STEPS], s_room[STEPS], s_at[STEPS];
    uint8_t order[5];
    uint8_t dist[STEPS], from[STEPS], by[STEPS];
} game_t;

extern spy_t spies[2];
extern room_t rooms[ROOMS];
extern uint8_t cells[2][256];
extern game_t g;
extern uint8_t flips[66];
extern spy_t *me, *ot;
extern room_t *here;

/* Constants of a spy, just before his record in the original. */
#define SPY_K(n, k)   O8(0x86EE + (n) * 139 - (k))
#define K_NUMBER(s)   ((uint8_t)((s) == &spies[1]))
#define K_TOP     11
#define K_TEXT_Y  8
#define K_ANGEL   7
#define K_LOOK    5
#define K_LAUGH   4
#define K_GAIT    2

/* The unit of g.wait: the original's delay loop, 26 T-states 167 times. */
#define WAIT_T 4342

/* Common: main memory. */
uint8_t entropy(void);          /* the refresh register of the original */
uint8_t chance(void);
void turn_to(uint8_t n);
void room_here(void);
room_t *room_at(uint8_t n);
uint8_t cell_of(uint8_t x, uint8_t y);  /* the offset of a cell in cells[] */
void room_lay(void);            /* the cells of the room of `me`, and view_room */
void score(uint8_t what);
uint8_t bcd_add(uint8_t a, uint8_t b, uint8_t *carry);
void menu_close(void);
uint8_t reach(uint8_t dx, uint8_t blow);
uint8_t apart(uint8_t a, uint8_t b);
void spies_place(void);         /* where me, or both, are on the screen */
uint8_t screen_x(uint8_t x, uint8_t y);

/* Bank `rules`. */
void level_make(void);          /* level 0 to 7 in g.level */
void spies_clear(void);
void spies_start(void);
void trail_clear(uint8_t n);
void rules_pass(void);
void airport_start(void);
uint8_t airport_pass(void);     /* 0 when he is out of view */
uint8_t airport_fly(void);      /* the plane: 0 when it is gone */
void rules_turn(void);

/* Bank `mind`: what the computer does. */
void mind_think(void);
void mind_reset(void);

/* The clocks and the counters that the original changes in its interrupt. */
void clock_frame(void);

/* What the rules ask for. n is a spy. */
void view_room(uint8_t n);                      /* draw the room of spy n in view spies[n].page */
void view_wipe(uint8_t view);                   /* a view goes blank */
void view_map(uint8_t n);                       /* spy n looks at the map */
void view_blink(uint8_t n);
void view_effect(uint8_t n, uint8_t step, uint8_t dx, uint8_t dy);     /* step: 8 * trap + time, for the table at 0xABE5 */
void view_late(uint8_t n);                      /* his time is up */
void view_trail(uint8_t n);
void view_spy(uint8_t n, uint8_t shown);        /* he is at sx, sy. shown 0: with his last picture */
void view_airport(uint8_t n);                   /* spy n has won: the airport, his rank */
void rules_think(void);                         /* calls mind_think */
void rules_unthink(void);                       /* calls mind_reset */

#endif
