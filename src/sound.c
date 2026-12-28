/* The beeper of the original, on the DAC.
 *
 * The original makes its sounds in the interrupt: in each frame of a sound it
 * switches the speaker some times, and the game gets only what is left of the
 * frame. Here the interrupt works out when the speaker changes and makes a
 * level for each video line, and the copper writes one to the DAC on each line.
 * sound_lost tells how long the game stood still in the original. */
#include <arch/zxn.h>

#include "copper/copper.h"
#include "irq/irq.h"
#include "game.h"

#define DAC_REG    0x2D         /* DACs A and D */
#define LINE_T     224
#define LINES_MAX  320
#define AHEAD      8            /* lines from the beam to the first new level */
#define SILENCE    0x80
#define LOUD       0x50         /* over SILENCE */

/* A sound: noise or tone, frames less 1, changes in a frame, a delay as the
 * original counts it: 16 T-states low times, and 256 times that for each high above 1. */
typedef struct {
    uint8_t noise, frames, changes, low, high;
} voice_t;

#define VOICES 0xCAB2           /* sound 1 */

static voice_t voices[9];
static const voice_t menu_voice[2] = { { 0, 0, 64, 4, 2 }, { 0, 0, 80, 211, 1 } };

uint8_t sound_off;
volatile uint16_t sound_lost;

static voice_t now;
static uint8_t owner = 0xFF;    /* the spy with the sound. 2: the menu. 0xFF: nobody */
static uint8_t asked;           /* of the menu */
static uint8_t engine;
static uint16_t period, edge;   /* T-states between two changes, and to the next one */
static uint8_t changes;         /* that are left */
static uint8_t level;
static uint16_t noise = 0xACE1;
static uint8_t silent = 2;      /* frames of silence that the copper has: 2 is enough */

/* The copper's list: for each line a wait, and a move to the DAC with the level
 * in the last of its 4 bytes. It is at the start of PAGE_COPPER, in WIN1. */
static uint8_t made[LINES_MAX];
static uint16_t lines;

void sound_play(uint8_t n)
{
    asked = n;
}

void sound_engine(uint8_t on)
{
    engine = on;
}

static uint16_t line_now(void)
{
    uint8_t high, low;

    /* the two bytes can change between two reads */
    do {
        high = ZXN_READ_REG(REG_ACTIVE_VIDEO_LINE_H);
        low = ZXN_READ_REG(REG_ACTIVE_VIDEO_LINE_L);
    } while (high != ZXN_READ_REG(REG_ACTIVE_VIDEO_LINE_H));
    return (uint16_t)(high & 1) << 8 | low;
}

/* What the original's interrupt does about sound in a frame. */
static void tick(void)
{
    uint8_t w, b;

    if (sound_off) {
        changes = 0;
        return;
    }
    if (owner == 0xFF) {
        if (asked) {
            owner = 2;
            now = menu_voice[asked - SOUND_CLICK];
            asked = 0;
        } else {
            w = spies[0].sound;
            b = spies[1].sound;
            if (!(w | b))
                goto off;
            /* the higher number wins */
            owner = b > w;
            now = voices[(owner ? b : w) - 1];
        }
    }
    period = ((uint16_t)now.low << 4) + ((uint16_t)(now.high - 1) << 12) + (now.noise ? 190 : 170);
    changes = now.changes;
    edge = 1;
    if (!(owner & 2))
        sound_lost += period * changes;
    if (now.frames--)
        return;
    if (!(owner & 2))
        spies[owner].sound = 0;
    owner = 0xFF;
    return;
off:
    if (engine) {               /* the plane: one change in each frame */
        changes = 1;
        edge = 1;
        period = 1;
        now.noise = 0;
    }
}

/* The next change of the speaker. */
static void change(void)
{
    if (!changes) {
        if (!engine)
            level = 0;
        edge = 0x7FFF;
        return;
    }
    --changes;
    edge = period;
    if (now.noise) {
        noise = noise >> 1 ^ (noise & 1 ? 0xB400 : 0);
        level = (uint8_t)noise & 1;
    } else
        level ^= 1;
}

/* The level of a line in which the speaker changes. */
static uint8_t line_split(void)
{
    uint8_t room = LINE_T, on = 0;

    while (edge <= room) {
        if (level)
            on += (uint8_t)edge;
        room -= (uint8_t)edge;
        change();
    }
    edge -= room;
    if (level)
        on += room;
    return SILENCE + (uint8_t)((uint16_t)on * LOUD / LINE_T);
}

/* The levels of `lines` lines, to `made`. */
static void levels_make(void) __naked __preserves_regs(iyl,iyh)
{
__asm
    ld bc,(_lines)
    ld de,_made
levels_fresh:                   ; the speaker can be another way now
    ld a,(_level)
    or a
    ld a,0x80
    jr z,levels_quiet
    ld a,0xD0
levels_quiet:
    ld (levels_store+1),a
    ld hl,(_edge)
levels_line:
    ld a,h
    or a
    jr nz,levels_whole
    ld a,l
    cp 225
    jr c,levels_split
levels_whole:
    ld a,l
    sub 224
    ld l,a
    jr nc,levels_store
    dec h
levels_store:
    ld a,0
    ld (de),a
    inc de
    dec bc
    ld a,b
    or c
    jr nz,levels_line
    ld (_edge),hl
    ret
levels_split:
    ld (_edge),hl
    push bc
    push de
    call _line_split
    ld a,l
    pop de
    pop bc
    ld (de),a
    inc de
    dec bc
    ld a,b
    or c
    jr nz,levels_fresh
    ret
__endasm;
}
/* The same in C:
static void levels_make(void)
{
    uint8_t *to = made;
    uint16_t n;

    for (n = lines; n; --n)
        if (edge > LINE_T) {
            edge -= LINE_T;
            *to++ = level ? SILENCE + LOUD : SILENCE;
        } else
            *to++ = line_split();
}
 */

static uint8_t *send_to;
static uint16_t send_count;

/* Puts send_count levels from `from` in the list at send_to, and sends these
 * lines of it to the copper, from the place that is set. */
static void levels_send(const uint8_t *from) __naked __z88dk_fastcall __preserves_regs(iyl,iyh)
{
    (void)from;
__asm
    ld bc,0x243B
    ld a,0x60                 ; the copper data, with a step after each byte
    out (c),a
    inc b
    ld de,(_send_count)
    ld a,d
    or e
    ret z
    push de
    ld de,(_send_to)
    ex (sp),hl                ; hl: the count, then the source on the stack
    ex de,hl                  ; de: the count, hl: the list
levels_out:
    ex (sp),hl
    ld a,(hl)
    inc hl
    ex (sp),hl
    outinb
    outinb
    outinb
    ld (hl),a
    outinb
    dec de
    ld a,d
    or e
    jr nz,levels_out
    pop hl
    ret
__endasm;
}
/* The same in C:
static void levels_send(const uint8_t *from)
{
    uint16_t n;
    uint8_t i;

    for (n = send_count; n; --n) {
        send_to[3] = *from++;
        for (i = 4; i; --i)
            ZXN_NEXTREGA(REG_COPPER_DATA, *send_to++);
    }
}
 */

static void send_from(uint16_t line, uint16_t n, const uint8_t *from)
{
    uint16_t at = line << 2;

    ZXN_NEXTREGA(REG_COPPER_CONTROL_H, 0xC0 | (uint8_t)(at >> 8));
    ZXN_NEXTREGA(REG_COPPER_CONTROL_L, (uint8_t)at);
    send_to = WIN1 + at;
    send_count = n;
    levels_send(from);
}

void sound_frame(uint8_t in_tick)
{
    uint16_t line;
    uint8_t slot1;

    if (in_tick)
        tick();
    if (!changes && !level) {
        if (silent == 2)
            return;
        ++silent;
        edge = 0x7FFF;
    } else
        silent = 0;
    levels_make();
    line = line_now() + AHEAD;
    if (line >= lines)
        line = 0;
    slot1 = ZXN_READ_REG(REG_MMU1);
    ZXN_NEXTREGA(REG_MMU1, PAGE_COPPER);
    send_from(line, lines - line, made);
    if (line)
        send_from(0, line, made + (lines - line));
    ZXN_NEXTREGA(REG_MMU1, slot1);
}

void sound_start(void)
{
    uint16_t *pair = (uint16_t *)WIN1;
    uint16_t n, last = 0;
    uint8_t *to = (uint8_t *)voices, slot1;

    for (n = 0; n != sizeof voices; ++n)
        *to++ = orig_at(VOICES + n);
    sp_scanline_wait(1);
    for (;;) {
        n = line_now();
        if (n < last)
            break;
        last = n;
    }
    lines = last + 1;
    if (lines > LINES_MAX)
        lines = LINES_MAX;
    ZXN_WRITE_REG(REG_PERIPHERAL_3, ZXN_READ_REG(REG_PERIPHERAL_3) | 0x08);
    sp_copper_mode(SP_COPPER_STOP);
    slot1 = ZXN_READ_REG(REG_MMU1);
    ZXN_NEXTREGA(REG_MMU1, PAGE_COPPER);
    for (n = 0; n != lines; ++n, pair += 2) {
        pair[0] = SP_COPPER_WAIT(n, 0);
        pair[1] = SP_COPPER_MOVE(DAC_REG, SILENCE);
    }
    sp_copper_load(0, (uint16_t *)WIN1, lines << 1);
    n = SP_COPPER_HALT;
    sp_copper_load(lines << 1, &n, 1);
    ZXN_NEXTREGA(REG_MMU1, slot1);
    edge = 0x7FFF;
    sp_copper_mode(SP_COPPER_FRAME);
}
