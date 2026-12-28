/* The spies, the effects and the plane as sprites, and what every file of the bank uses. */
#include "view.h"
#include "sprite/sprite.h"
#include "dma/dma.h"

void win0(uint8_t page)
{
    ZXN_NEXTREGA(REG_MMU0, page);
}

void win1(uint8_t page)
{
    ZXN_NEXTREGA(REG_MMU1, page);
}

/* n dots from `from` to `to`. A clear dot is left out. */
void row_masked(const uint8_t *from, uint8_t *to, uint8_t n) __naked __z88dk_callee __preserves_regs(iyl,iyh)
{
    (void)from;
    (void)to;
    (void)n;
__asm
    pop bc
    pop hl
    pop de
    dec sp
    pop af                      ; a = n
    push bc
    ld c,a
    ld b,0
    ld a,0xE3
    ldirx
    ret
__endasm;
}
/* The same in C:
void row_masked(const uint8_t *from, uint8_t *to, uint8_t n)
{
    for (; n; --n, ++from, ++to)
        if (*from != CLEAR)
            *to = *from;
}
 */

/* The same from the right: `from` is the last dot, and goes down. */
static void row_mirrored(const uint8_t *from, uint8_t *to, uint8_t n) __naked __z88dk_callee __preserves_regs(iyl,iyh)
{
    (void)from;
    (void)to;
    (void)n;
__asm
    pop bc
    pop hl
    pop de
    dec sp
    pop af                      ; a = n
    push bc
    ld c,a
    ld b,0
    ld a,0xE3
    lddrx
    ret
__endasm;
}
/* The same in C:
static void row_mirrored(const uint8_t *from, uint8_t *to, uint8_t n)
{
    for (; n; --n, --from, ++to)
        if (*from != CLEAR)
            *to = *from;
}
 */

void box(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t colour)
{
    uint8_t *to;
    uint8_t i;

    for (; h; --h, ++y) {
        win0(PAGE_L2 + (y >> 5));
        to = WIN0 + ((uint16_t)(y & 31) << 8 | x);
        if (w > 24)
            sp_dma_fill(to, w, colour);
        else
            for (i = w; i; --i)
                *to++ = colour;
    }
}

void image_put(const image_t *i, uint8_t x, uint8_t y)
{
    const uint8_t *from = WIN1 + i->at;
    uint8_t h;

    win1(i->page);
    for (h = i->h; h; --h, ++y, from += i->w) {
        win0(PAGE_L2 + (y >> 5));
        row_masked(from, WIN0 + ((uint16_t)(y & 31) << 8 | x), i->w);
    }
}

/* --- pictures of 32 x 32 dots, as four patterns ---------------------------- */

/* Pattern slots: a spy has four, an effect has four, then the cursor and the plane. */
#define SLOT_SPY(n)     ((n) << 2)
#define SLOT_EFFECT(n)  (8 + ((n) << 2))
#define SLOT_CURSOR     16
#define SLOT_PLANE      20

/* Sprites. The lowest number is in front. */
#define SPRITE_EFFECT(n) ((n) << 2)
#define SPRITE_FRONT    8
#define SPRITE_BACK     12
#define SPRITE_CURSOR   16
#define SPRITE_PLANE    24

typedef struct {
    uint8_t shown;
    uint8_t frame;
    uint8_t view;
    uint8_t jump;               /* the next place is not a way from the last */
    uint16_t x, y;              /* 8.8, the upper left corner on the screen */
    int16_t dx, dy;             /* for each frame */
    uint8_t to_x, to_y, left;   /* the end, and the frames until then */
    uint8_t clip_left, clip_right, clip_low;
    uint8_t made_x, made_y;     /* where the picture was made, if it is cut */
    uint8_t dirty, send;
} actor_t;

static actor_t actors[2];

/* The pictures of the two spies and of the two effects, in PAGE_TILES. */
#define TILES(n) (WIN0 + ((uint16_t)(n) << 10))

static uint8_t plane_on, plane_phase;

/* A row of dots into a picture of four patterns, at column x of row y. */
static void row_put(uint8_t *tile, const uint8_t *from, uint8_t x, uint8_t y, uint8_t n, uint8_t mirrored)
{
    uint8_t k;

    if (y & 16)
        tile += 512;
    tile += (uint16_t)(y & 15) << 4;
    if (x & 16)
        tile += 256;
    k = 16 - (x & 15);
    if (k > n)
        k = n;
    if (mirrored)
        row_mirrored(from, tile + (x & 15), k);
    else
        row_masked(from, tile + (x & 15), k);
    n -= k;
    if (!n || x & 16)
        return;
    tile += 256;
    if (mirrored)
        row_mirrored(from - k, tile, n);
    else
        row_masked(from + k, tile, n);
}

static void tile_clear(uint8_t *t)
{
    sp_dma_fill(t, 1024, CLEAR);
}

/* Makes the picture of a spy at its place, cut at doors, at the floor and at the view. */
static void actor_make(uint8_t n)
{
    actor_t *a = &actors[n];
    const uint8_t *f = ORIG(O16(0x8420 + 2 * a->frame));
    const image_t *i;
    const uint8_t *from;
    uint8_t *t = TILES(n);
    uint8_t parts = f[1], mirrored = f[3] == 2, rows, y = 0, line, top, low, x, m, k, col, v;

    win0(PAGE_TILES);
    tile_clear(t);
    top = VIEW_Y(a->view);
    low = top + VIEW_H;
    if (a->clip_low && a->clip_low < low)
        low = a->clip_low;
    x = (uint8_t)(a->x >> 8);
    line = (uint8_t)(a->y >> 8);
    f += 4;
    for (; parts; --parts, f += 2) {
        i = &parts_image[f[1]];
        rows = f[0] + 1;
        from = WIN1 + i->at;
        if (f[1]) {
            win1(i->page);
            for (k = 0; k != rows && k != i->h && y + k < 32; ++k, from += i->w) {
                v = line + y + k;
                if (v < top || v >= low)
                    continue;
                if (mirrored)
                    row_put(t, from + i->w - 1, 0, y + k, i->w, 1);
                else
                    row_put(t, from, 0, y + k, i->w, 0);
            }
        }
        y += rows;
    }
    if (a->clip_left || a->clip_right) {
        k = a->clip_left ? (a->clip_left << 1) + 2 : 0;
        m = a->clip_right ? a->clip_right << 1 : 255;
        for (col = 0; col != 32; ++col) {
            v = x + col;
            if (v >= k && v < m)
                continue;
            from = t + (col & 16 ? 256 : 0) + (col & 15);
            for (y = 16; y; --y, from += 16) {
                *(uint8_t *)from = CLEAR;
                *((uint8_t *)from + 512) = CLEAR;
            }
        }
    }
    a->made_x = x;
    a->made_y = line;
    a->dirty = 0;
    a->send = 1;
}

void spy_jump(uint8_t n)
{
    actors[n].jump = 1;
}

void spy_hide(uint8_t n)
{
    actors[n].shown = 0;
    actors[n].jump = 1;
}

void show_spy(void)
{
    uint8_t n = arg[0], x, y, u;
    spy_t *s = &spies[n];
    actor_t *a = &actors[n];
    const uint8_t *f = ORIG(O16(0x8420 + 2 * s->frame));

    if (!arg[1])
        return;
    x = s->sx - (f[0] >> 1);
    if (f[3] == 2 && (O8(0x852E + 2 * f[5]) & 3) == 2) {
        /* Fault: a narrow part that looks left is a step to the left, or three to the right */
        u = x & 3;
        x = (x & 0xFC) | ((u - 1) & 3);
    }
    x <<= 1;
    y = s->sy - 12 + f[2];
    if (a->frame != s->frame || a->view != s->page)
        a->dirty = 1;
    if (a->clip_left != s->clip_left || a->clip_right != s->clip_right || a->clip_low != s->clip_low)
        a->dirty = 1;
    a->frame = s->frame;
    a->view = s->page;
    a->clip_left = s->clip_left;
    a->clip_right = s->clip_right;
    a->clip_low = s->clip_low;
    if (!a->shown || a->jump || apart(x, a->to_x) > 24 || apart(y, a->to_y) > 24) {
        a->x = (uint16_t)x << 8;
        a->y = (uint16_t)y << 8;
        a->left = 0;
        a->dirty = 1;
    } else {
        a->left = cycle;
        a->dx = (int16_t)(((uint16_t)x << 8) - a->x) / cycle;
        a->dy = (int16_t)(((uint16_t)y << 8) - a->y) / cycle;
    }
    a->to_x = x;
    a->to_y = y;
    a->jump = 0;
    a->shown = 1;
    if (s->held == H_STRING)
        string_show(n);
    else
        string_off(n);
}

/* Four sprites for a picture of 32 x 32 dots. */
static void quad(uint8_t first, uint8_t slot, uint8_t x, uint8_t y)
{
    uint8_t *p = sprites_ + 5 * first;
    uint16_t sx;
    uint8_t i;

    for (i = 0; i != 4; ++i, p += 5) {
        sx = (uint16_t)x + 32 + (i & 1 ? 16 : 0);
        p[0] = (uint8_t)sx;
        p[1] = y + 32 + (i & 2 ? 16 : 0);
        p[2] = (uint8_t)(sx >> 8);
        p[3] = 0xC0 | (slot + i);
        p[4] = 0;
    }
}

static void quad_hide(uint8_t first)
{
    uint8_t *p = sprites_ + 5 * first + 3;
    uint8_t i;

    for (i = 0; i != 4; ++i, p += 5)
        *p = 0x40;
}

/* --- effects: the work of a trap ------------------------------------------- */

void effect_hide(uint8_t n)
{
    effect_on[n] = 0;
}

void show_effect(void)
{
    uint8_t n = arg[0], pic = arg[1], y;
    spy_t *s = &spies[n];
    const image_t *i = &rooms_image[pic];
    const uint8_t *from = WIN1 + i->at;

    win0(PAGE_TILES);
    tile_clear(TILES(2 + n));
    win1(i->page);
    for (y = 0; y != i->h; ++y, from += i->w)
        row_put(TILES(2 + n), from, 0, y, i->w, 0);
    effect_x[n] = (uint8_t)((O8(0x7F2E + pic) + screen_x(s->x, s->y)) << 1) + arg[2];
    effect_y[n] = s->y + s->top + O8(0x7F62 + pic) + arg[3];
    effect_on[n] = 1;
    effect_send[n] = 1;
}

/* --- the plane -------------------------------------------------------------- */

void show_plane(void)
{
    if (!plane_on || (arg[0] && plane_phase == 0))
        plane_phase = arg[0] ? 2 : 1;           /* to send */
    plane_on = 1;
    if (arg[0]) {                               /* he is on board */
        spy_hide(K_NUMBER(me));
        sp_spr_clip_set(VIEW_X, (uint8_t)(VIEW_X + VIEW_W - 1), 0, 191);
    }
}

static void plane_place(void)
{
    uint8_t *p = sprites_ + 5 * SPRITE_PLANE, i, v = !(g.shared & 0x80) && g.shared;
    uint16_t x;

    for (i = 0; i != 8; ++i, p += 5) {
        x = (uint16_t)g.plane_x + 32 + 8 + ((i & 3) << 4);
        p[0] = (uint8_t)x;
        p[1] = 32 + VIEW_Y(v) + g.plane_y - 16 + (i & 4 ? 16 : 0);
        p[2] = (uint8_t)(x >> 8);
        p[3] = 0xC0 | (SLOT_PLANE + i);
        p[4] = 0;
    }
}

/* --- the cursor of the trapulator -------------------------------------------- */

static void cursor(uint8_t n)
{
    static uint8_t slow;
    spy_t *s = &spies[n];
    uint8_t *p = sprites_ + 5 * SPRITE_CURSOR + (n ? 20 : 0), i;
    uint8_t x = 216 + 18 * s->menu_x, y = (n ? 96 : 0) + 9 + 17 * s->menu_y;
    uint16_t sx;

    ++slow;
    for (i = 0; i != 4; ++i, p += 5) {
        sx = (uint16_t)x + 32 + (i & 1 ? 3 : 0);
        p[0] = (uint8_t)sx;
        p[1] = y + 32 + (i & 2 ? 2 : 0);
        p[2] = (i & 1 ? 8 : 0) | (i & 2 ? 4 : 0) | (uint8_t)(sx >> 8);
        p[3] = s->menu & 0x80 && slow & 16 ? 0xC0 | SLOT_CURSOR : 0x40;
        p[4] = 0;
    }
}

/* --- a frame ------------------------------------------------------------------ */

static void actor_frame(uint8_t n)
{
    actor_t *a = &actors[n];
    uint8_t first = SPRITE_FRONT, x, y;

    if (g.front & 0x80 ? n : g.front != n)
        first = SPRITE_BACK;
    if (!a->shown) {
        quad_hide(first);
        return;
    }
    if (a->left) {
        if (--a->left) {
            a->x += a->dx;
            a->y += a->dy;
        } else {
            a->x = (uint16_t)a->to_x << 8;
            a->y = (uint16_t)a->to_y << 8;
        }
    }
    x = (uint8_t)(a->x >> 8);
    y = (uint8_t)(a->y >> 8);
    if (!a->dirty) {
        if (x != a->made_x && a->clip_left | a->clip_right)
            a->dirty = 1;
        if (y != a->made_y && (a->clip_low || y < VIEW_Y(a->view) + 2 || y > VIEW_Y(a->view) + VIEW_H - 30))
            a->dirty = 1;
    }
    if (a->dirty)
        actor_make(n);
    quad(first, SLOT_SPY(n), x, y);
}

void view_frame(void)
{
    uint8_t n, on;

    actor_frame(0);
    actor_frame(1);
    for (n = 0; n != 2; ++n) {
        if (effect_on[n] && !(spies[n].fate & 0x80))
            effect_on[n] = 0;
        if (effect_on[n])
            quad(SPRITE_EFFECT(n), SLOT_EFFECT(n), effect_x[n], effect_y[n]);
        else
            quad_hide(SPRITE_EFFECT(n));
        cursor(n);
        on = spies[n].flash && !(spies[n].flash & 0x80);
        if (on != flashing[n]) {
            flashing[n] = on;
            view_flash(spies[n].page, on);
        }
    }
    if (plane_on)
        plane_place();
}

/* 256 bytes of a pattern to the port. */
static void patterns_out(const uint8_t *from, uint8_t count) __naked __z88dk_callee __preserves_regs(iyl,iyh)
{
    (void)from;
    (void)count;
__asm
    pop de
    pop hl
    dec sp
    pop af
    push de
    ld d,a
    ld bc,0x5B
patterns_next:
    ld e,32
patterns_block:
    outinb
    outinb
    outinb
    outinb
    outinb
    outinb
    outinb
    outinb
    dec e
    jp nz,patterns_block
    dec d
    jp nz,patterns_next
    ret
__endasm;
}
/* The same in C:
static void patterns_out(const uint8_t *from, uint8_t count)
{
    uint16_t n;

    for (n = count << 8; n; --n)
        IO_SPRITE_PATTERN = *from++;
}
 */

static void sprites_out(const uint8_t *from, uint8_t count) __naked __z88dk_callee __preserves_regs(iyl,iyh)
{
    (void)from;
    (void)count;
__asm
    pop de
    pop hl
    dec sp
    pop af
    push de
    ld b,a
    ld c,0x57
    otir
    ret
__endasm;
}
/* The same in C:
static void sprites_out(const uint8_t *from, uint8_t count)
{
    for (; count; --count)
        IO_SPRITE_ATTRIBUTE = *from++;
}
 */

/* One of the plane's pictures, 64 x 30 dots, as 8 patterns. */
static void plane_out(uint8_t which)
{
    const image_t *i = &plane_image[which];
    const uint8_t *from;
    uint8_t tile, y, x;

    win1(i->page);
    IO_SPRITE_SLOT = SLOT_PLANE;
    for (tile = 0; tile != 8; ++tile)
        for (y = 0; y != 16; ++y) {
            from = WIN1 + i->at + ((uint16_t)(y + (tile & 4 ? 16 : 0)) << 6) + ((tile & 3) << 4);
            for (x = 16; x; --x)
                IO_SPRITE_PATTERN = tile & 4 && y > 13 ? CLEAR : *from++;
        }
}

void view_send(void)
{
    uint8_t n;

    win0(PAGE_TILES);
    IO_SPRITE_SLOT = 0;
    sprites_out(sprites_, SPRITES * 5);
    for (n = 0; n != 2; ++n) {
        if (actors[n].send) {
            IO_SPRITE_SLOT = SLOT_SPY(n);
            patterns_out(TILES(n), 4);
            actors[n].send = 0;
        }
        if (effect_send[n]) {
            IO_SPRITE_SLOT = SLOT_EFFECT(n);
            patterns_out(TILES(2 + n), 4);
            effect_send[n] = 0;
        }
    }
    if (plane_phase) {
        plane_out(plane_phase - 1);
        plane_phase = 0;
    }
}

/* --- the start --------------------------------------------------------------- */

static pic_t pic;

static void image_get(image_t *i, uint16_t n)
{
    pic_get(n, &pic);
    i->page = pic.page;
    i->at = pic.off;
    i->w = (uint8_t)pic.w;
    i->h = (uint8_t)pic.h;
}

/* The picture with the bitmap at an address of the original. */
static void image_find(image_t *i, uint16_t address)
{
    uint16_t n;

    address -= 0x4000;
    for (n = PICS_GAME; n != PICS_GAME + PICS_GAME_COUNT; ++n) {
        pic_get(n, &pic);
        if (pic.src == address) {
            image_get(i, n);
            return;
        }
    }
    i->h = 0;
}

void view_load(void)
{
    uint8_t n, h, y;

    for (n = 0; n != 52; ++n) {
        image_find(&rooms_image[n], O16(0x7E5E + 2 * n));
        /* some pictures use only the start of a taller one */
        h = O8(0x7EFA + n) + 1;
        if (h < rooms_image[n].h)
            rooms_image[n].h = h;
    }
    for (n = 0; n != 66; ++n)
        image_find(&parts_image[n], O16(0x84AA + 2 * n));
    for (n = 0; n != 11; ++n)
        image_find(&held_image[n], orig_at(0xA4C2 + 2 * n) | (uint16_t)orig_at(0xA4C3 + 2 * n) << 8);
    image_get(&font_image, PIC_TEXT_FONT);
    image_get(&plane_image[0], PIC_PLANE_STANDS);
    image_get(&plane_image[1], PIC_PLANE_FLIES1);
    image_get(&plane_image[2], PIC_PLANE_FLIES2);
    for (n = 0; n != SPRITES; ++n)
        sprites_[5 * n + 3] = 0x40;
    /* the cursor: one corner of a frame */
    IO_SPRITE_SLOT = SLOT_CURSOR;
    for (y = 0; y != 16; ++y)
        for (n = 0; n != 16; ++n)
            IO_SPRITE_PATTERN = (y < 2 && n < 6) || (n < 2 && y < 6) ? C_CURSOR + 5 : CLEAR;
    sp_spr_transparency_set(CLEAR);
    sp_spr_clip_set(0, 255, 0, 191);
    sp_spr_layers_set(RSLS_SPRITES_VISIBLE | RSLS_LAYER_PRIORITY_SLU | 0x40);
}

/* No sprites: for the menu. */
void sprites_hide(void)
{
    uint8_t n;

    plane_on = 0;
    for (n = 0; n != SPRITES; ++n)
        sprites_[5 * n + 3] = 0x40;
    view_send();
    sp_spr_clip_set(0, 255, 0, 191);
}

void view_start(void)
{
    uint8_t n;

    for (n = 0; n != 2; ++n) {
        spy_hide(n);
        effect_hide(n);
        arg[0] = n;
        show_wipe();
    }
}
