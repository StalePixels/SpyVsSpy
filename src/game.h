#ifndef GAME_H
#define GAME_H

/* What the parts of the program share. */

#include <stdint.h>
#include "spooge.h"
#include "rules/rules.h"

/* --- 8K pages ------------------------------------------------------------ *
 *
 * 18 to 23    Layer 2
 * 32, 33      code: bank rules (16)
 * 34, 35      code: bank mind (17)
 * 38, 39      code: bank view (19)
 * 48 to 53    the original, 0x4000 to 0xFFFF: gfx/pictures.json
 * 54 to 60    its pictures: gfx/pictures.json
 * 61 to 72    gfx/scene/scene.bin: four rooms and the airport, 256 bytes a row
 * 73 to 81    the four rooms again, in the colours of the lower view
 * 82 to 86    the two views as they are without the spies, 256 bytes a row
 * 87          the copper's list
 * 88          the pictures of the spies and the effects, as sprite patterns
 */
#define PAGE_L2     SPO_PAGE_L2
#define PAGE_ORIG   DATA_GAME
#define PAGE_SCENE  61
#define PAGE_SCENE2 73
#define PAGE_CANVAS 82
#define PAGE_COPPER 87
#define PAGE_TILES  88
#define SIZE_SCENE  98304UL     /* gfx/scene/scene.bin */
#define BANK_RULES  16
#define BANK_MIND   17
#define BANK_VIEW   19

/* During play, MMU0 and MMU1 are windows, and MMU2 and MMU3 hold 0x6000 to
 * 0x9FFF of the original. No file can be read then. */
#define WIN0 ((uint8_t *)0x0000)
#define WIN1 ((uint8_t *)0x2000)

/* A view: 200 x 72 dots of the screen. */
#define VIEW_X     8
#define VIEW_W     200
#define VIEW_H     72
#define VIEW_Y(v)  ((v) ? 112 : 16)

/* --- main.c -------------------------------------------------------------- */

#define FRAME_T 69888UL         /* T-states of a 48K Spectrum in a frame */

extern uint8_t arg[8];          /* arguments of a function in another bank */
extern uint8_t setup[4];        /* the menu: players, level, IQ, hide the airport */
extern uint8_t demo;            /* 1: nobody pressed a key in the menu */
extern uint8_t keymap[2][10];   /* rows, then bits: fire, right, left, down, up */
extern uint8_t keyname[2][5];   /* the letters: up, down, left, right, fire */
extern uint8_t cycle;           /* frames between two turns of a spy */

uint8_t frame_next(void);       /* waits for the next frame. Returns 1 when it is one of the 50 in a second */
uint8_t key_row(uint8_t row);   /* 5 bits, 1 is pressed */
uint8_t orig_at(uint16_t address);

/* --- sound.c ------------------------------------------------------------- */

#define SOUND_CLICK  10         /* the menu: another line */
#define SOUND_CHANGE 11         /* another setting */

extern uint8_t sound_off;

void sound_start(void);
void sound_play(uint8_t n);     /* a sound of the original, 1 to 9, or SOUND_ */
void sound_engine(uint8_t on);
extern volatile uint16_t sound_lost; /* T-states that the original spent on sound since this was last 0 */
void sound_frame(uint8_t tick); /* the interrupt. tick: 1 in 50 of a second */

/* --- bank view: call with sp_far16 ----------------------------------------- */

void view_load(void);           /* once, after the pictures are in */
void view_start(void);          /* a new game */
void view_frame(void);          /* the next picture. arg[0]: 1 in 50 of a second */
void view_send(void);           /* what it made goes to the hardware */
void view_panel(void);          /* clocks, lamps, what they hold */
void show_room(void);           /* arg[0]: a spy, for these */
void show_wipe(void);           /* arg[0]: a view */
void show_map(void);
void show_blink(void);
void show_effect(void);         /* picture, dx, dy */
void show_late(void);
void show_trail(void);
void show_airport(void);
void show_spy(void);            /* arg[1]: 0 when his picture stays */
void show_plane(void);          /* arg[0]: 1 when it flies */
void menu_run(void);            /* sets setup, demo and keymap */

#endif
