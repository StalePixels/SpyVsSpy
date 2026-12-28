#ifndef VIEW_H_
#define VIEW_H_

/* Shared by the files of bank view. */

#include <arch/zxn.h>
#include "game.h"

#define CLEAR PIC_TRANSPARENT

/* Colours: tools/art/palette.py. */
#define C_BLACK   0
#define C_GREY    1             /* 7 steps */
#define C_INK     12
#define C_GOLD    34
#define C_GREEN   40
#define C_BLUE    46
#define C_TAR     102
#define C_STEEL   72
#define C_ROOM    128           /* 16 for each view */
#define C_CURSOR  225
#define C_LAMP_ON 226
#define C_WHITE   228
#define C_LAMP_RED 229
#define C_STRING  235

typedef struct {
    uint8_t page;
    uint16_t at;                /* in WIN1 */
    uint8_t w, h;
} image_t;

/* state.c, in main memory */
#define SPRITES 32
extern uint8_t sprites_[SPRITES * 5];
extern uint8_t effect_on[2], effect_send[2], effect_x[2], effect_y[2], flashing[2];
extern uint8_t strings[2];      /* 1: a spy has a string to some furniture */
extern uint8_t clock_shown[2][3], held_shown[2], lamp_shown[2], bag_shown[2], trail_shown[2][10], beat;     /* the panel */
extern uint8_t ends[2][6];      /* its corners, as it was drawn */

extern image_t rooms_image[52], parts_image[66], held_image[11], font_image, plane_image[3];

/* view.c */
void view_flash(uint8_t v, uint8_t on);
void win0(uint8_t page);
void win1(uint8_t page);
void row_masked(const uint8_t *from, uint8_t *to, uint8_t n) __z88dk_callee;
void box(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t colour);
void image_put(const image_t *i, uint8_t x, uint8_t y);     /* on Layer 2 */
void sprites_hide(void);
void spy_jump(uint8_t n);       /* he is somewhere else now */
void spy_hide(uint8_t n);
void effect_hide(uint8_t n);

/* room.c */
void canvas_show(uint8_t v);
void string_off(uint8_t n);
void string_show(uint8_t n);

/* text.c. x and y in cells of 8 dots. A letter has 8 x 5 dots, 2 dots below the top of its cell. */
extern uint8_t text_ink, text_paper;            /* text_paper CLEAR: what is behind stays */
void letter(uint8_t x, uint8_t y, uint8_t c);
void letter_at(uint8_t x, uint8_t y, uint8_t c);        /* in dots */
void text(uint8_t x, uint8_t y, uint8_t n);     /* text n of the original */
uint8_t text_length(uint8_t n);
void digits_put(uint8_t x, uint8_t y, uint8_t bcd);

#endif
