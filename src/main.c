/* The start, the time, and what the rules ask for. */
#include <arch/zxn.h>
#include <intrinsic.h>
#include <z80.h>

#include "mem/mem.h"
#include "irq/irq.h"
#include "file/file.h"
#include "game.h"

#define RULES SP_BANK16(BANK_RULES)
#define MIND  SP_BANK16(BANK_MIND)
#define VIEW  SP_BANK16(BANK_VIEW)

uint8_t arg[8];
uint8_t setup[4] = { 1, 1, 1, 1 };
uint8_t demo;
uint8_t keymap[2][10];
uint8_t keyname[2][5];
uint8_t cycle = 4;

static uint8_t vectors[32 + 31];
static volatile uint8_t frames, ticks;
static uint8_t frames_seen;
static uint8_t sixty, sixth;
/* For the tests: 1 while a game runs, and 1 from a vertical blank to the next wait. */
uint8_t playing, working;

static void frame_interrupt(void)
{
    uint8_t in = 1;

    ++frames;
    if (sixty && ++sixth == 6) {        /* 50 ticks in 60 frames */
        sixth = 0;
        in = 0;
    }
    ticks += in;
    sound_frame(in);
}

/* Waits for the vertical blank, and sends the picture. Returns the ticks that have gone by. */
static uint8_t picture_next(void)
{
    uint8_t n;

    sp_far16((sp_far16_fn_t)view_frame, VIEW);
    working = 0;
    if (frames == frames_seen)
        while (frames == frames_seen)
            intrinsic_halt();
    frames_seen = frames;
    working = 1;
    sp_far16((sp_far16_fn_t)view_send, VIEW);
    intrinsic_di();
    n = ticks;
    ticks = 0;
    intrinsic_ei();
    return n;
}

uint8_t frame_next(void)
{
    uint8_t n = ticks;

    if (!n || frames == frames_seen)
        intrinsic_halt();
    frames_seen = frames;
    intrinsic_di();
    n = ticks;
    ticks = 0;
    intrinsic_ei();
    return n;
}

uint8_t orig_at(uint16_t address)
{
    address -= 0x4000;
    return sp_peek(address & 0x1FFF, PAGE_ORIG + (uint8_t)(address >> 13));
}

/* --- keys ------------------------------------------------------------------ */

uint8_t key_row(uint8_t row)
{
    return ~z80_inp((uint16_t)(uint8_t)~(1 << row) << 8 | 0xFE) & 31;
}

/* As the rules want them: up, down, left, right, fire in bits 0 to 4, 0 is pressed. */
static uint8_t keys_of(uint8_t n)
{
    uint8_t i, v = 0xFF, *k = keymap[n];

    for (i = 0; i != 5; ++i)
        if (key_row(k[i]) & k[i + 5])
            v &= ~(16 >> i);
    return v;
}

static uint8_t any_key(void)
{
    uint8_t i;

    for (i = 0; i != 8; ++i)
        if (key_row(i))
            return 1;
    return 0;
}

/* --- what the rules ask for ------------------------------------------------ *
 *
 * The time that the original needs for a picture goes to `work`. test/rules/time.py
 * fits these numbers of T-states to the original. */
#define T_TURN    5196U
#define T_ROBOT   4849U
#define T_ROOM    267326UL
#define T_THING   8063U
#define T_WIPE    779364UL
#define T_EFFECT  26622U
#define T_ROW     6460U         /* a row of a spy, when it is his turn */
#define T_ROW_2   5119U         /* a row of the other spy in the same view */
#define T_LESS    60413UL       /* what the first rows cost too much */
#define T_LESS_2  5987U
#define T_MAP     900000UL
#define T_FLY     185000UL      /* a step of the plane */
#define T_INTERRUPT 6310U

static uint32_t work;
static uint8_t placed;

uint8_t entropy(void)
{
    return ZXN_READ_REG(REG_ACTIVE_VIDEO_LINE_L) ^ frames;
}

void view_room(uint8_t n)
{
    work += T_ROOM + (uint16_t)rooms[spies[n].room].things * T_THING;
    arg[0] = n;
    sp_far16((sp_far16_fn_t)show_room, VIEW);
}

void view_wipe(uint8_t view)
{
    work += T_WIPE;
    arg[0] = view;
    sp_far16((sp_far16_fn_t)show_wipe, VIEW);
}

void view_map(uint8_t n)
{
    work += T_WIPE + T_MAP;
    arg[0] = n;
    sp_far16((sp_far16_fn_t)show_map, VIEW);
}

void view_blink(uint8_t n)
{
    arg[0] = n;
    sp_far16((sp_far16_fn_t)show_blink, VIEW);
}

#define EFFECTS 0xABE5          /* the picture for each step of a trap: 48 bytes */

static uint8_t effects[48];

void view_effect(uint8_t n, uint8_t step, uint8_t dx, uint8_t dy)
{
    work += T_EFFECT;
    arg[0] = n;
    arg[1] = effects[step];
    arg[2] = dx;
    arg[3] = dy;
    sp_far16((sp_far16_fn_t)show_effect, VIEW);
}

void view_late(uint8_t n)
{
    arg[0] = n;
    sp_far16((sp_far16_fn_t)show_late, VIEW);
}

void view_trail(uint8_t n)
{
    arg[0] = n;
    sp_far16((sp_far16_fn_t)show_trail, VIEW);
}

void view_airport(uint8_t n)
{
    arg[0] = n;
    sp_far16((sp_far16_fn_t)show_airport, VIEW);
}

void view_spy(uint8_t n, uint8_t shown)
{
    const uint8_t *f = ORIG(O16(0x8420 + 2 * spies[n].frame));
    uint8_t rows = 0, i = f[1];

    for (; i; --i, f += 2)
        rows += f[4] + 1;
    if (placed)
        work += (uint32_t)rows * T_ROW_2 - T_LESS_2;
    else
        work += (uint32_t)rows * T_ROW - T_LESS;
    placed = 1;
    arg[0] = n;
    arg[1] = shown;
    sp_far16((sp_far16_fn_t)show_spy, VIEW);
}

void rules_think(void)
{
    work += T_ROBOT;
    sp_far16((sp_far16_fn_t)mind_think, MIND);
}

void rules_unthink(void)
{
    sp_far16((sp_far16_fn_t)mind_reset, MIND);
}

/* --- a game ------------------------------------------------------------------ */

static uint32_t work_last;      /* of the turn before */
static uint32_t credit;         /* T-states that the original has had, and not used */

/* The work of a turn is known. */
static void turn_done(void)
{
    uint32_t t;

    work += T_TURN + (uint32_t)g.wait * WAIT_T;
    if (work & 0x80000000UL)
        work = T_TURN;
    t = (work + work_last) / (FRAME_T - T_INTERRUPT);
    cycle = t > 12 ? 12 : t < 1 ? 1 : (uint8_t)t;
    if (sixty)
        cycle += cycle / 5;
    work_last = work;
}

#define PLAY   0
#define ABORT  1

/* One picture. The clocks run, and the original gets its time. */
static uint8_t frame_play(void)
{
    static uint8_t paused, key_was, sound_was;
    uint8_t n = picture_next(), k;
    uint16_t lost;

    if (n > 5)
        n = 5;
    k = key_row(2);
    if (demo) {
        if (any_key())
            return ABORT;
    } else {
        if ((k & 24) == 24)                     /* R and T */
            return ABORT;
        if (k & 16 && !(key_was & 16))          /* T */
            paused ^= 1;
    }
    key_was = k;
    k = key_row(5) & 8;                         /* U */
    if (k && !sound_was)
        sound_off ^= 1;
    sound_was = k;
    if (paused)
        n = 0;
    for (; n; --n) {
        clock_frame();
        credit += FRAME_T - T_INTERRUPT;
    }
    intrinsic_di();
    lost = sound_lost;
    sound_lost = 0;
    intrinsic_ei();
    if (!paused)
        credit = credit > lost ? credit - lost : 0;
    if (!demo)
        spies[0].keys = keys_of(0);
    spies[1].keys = demo ? 0xFF : keys_of(1);
    sp_far16((sp_far16_fn_t)view_panel, VIEW);
    return PLAY;
}

static void game(void)
{
    uint32_t need = 0;
    uint8_t n;

    sp_far16((sp_far16_fn_t)spies_clear, RULES);
    sp_far16((sp_far16_fn_t)menu_run, VIEW);
    g.level = setup[1] - 1;
    g.iq = setup[2];
    g.hide = setup[3];
    if (demo)
        g.iq = 5;
    g.seed ^= (uint16_t)entropy() << 8 | frames;
    for (n = 0; n != 2; ++n)
        spies[n].clock[2] = O8(0x8BAA + g.level);
    sp_far16((sp_far16_fn_t)level_make, RULES);
    sp_far16((sp_far16_fn_t)view_start, VIEW);
    sp_far16((sp_far16_fn_t)spies_start, RULES);
    spies[0].ticking = spies[1].ticking = 1;
    spies[1].robot = demo || setup[0] < 2;
    credit = 0;
    work_last = 0;
    turn_to(0);
    placed = 0;
    view_spy(0, 1);
    playing = 1;

    for (;;) {
        if (frame_play() == ABORT)
            break;
        if (spies[0].over && spies[1].over)
            break;
        if (credit < need)
            continue;
        credit -= need;
        work = 0;
        g.wait = 0;
        placed = 0;
        if (g.scene == 0x81) {
            n = (uint8_t)(uint16_t)sp_far16((sp_far16_fn_t)airport_fly, RULES);
            sound_engine(n);
            if (!n)
                break;
            work = T_FLY;
        } else if (g.scene) {
            n = (uint8_t)(uint16_t)sp_far16((sp_far16_fn_t)airport_pass, RULES);
            if (!n) {
                arg[0] = 1;
                sp_far16((sp_far16_fn_t)show_plane, VIEW);
            }
        } else {
            sp_far16((sp_far16_fn_t)rules_pass, RULES);
            if (g.scene) {
                arg[0] = 0;
                sp_far16((sp_far16_fn_t)show_plane, VIEW);
            }
        }
        turn_done();
        need = work;
    }
    playing = 0;
    sound_engine(0);
    /* the last picture stays for a moment */
    for (n = 25; n; --n)
        picture_next();
}

/* The rooms and the airport from the NEX, and the rooms again for the lower view. */
static void scene_load(void)
{
    uint8_t page, old2 = sp_mmu_slot_get(2), old3 = sp_mmu_slot_get(3);
    uint8_t *p;
    uint16_t n;

    sp_nex_data_seek(0UL - SIZE_SCENE);
    for (page = 0; page != 12; ++page) {
        sp_mmu_slot_map(3, PAGE_SCENE + page);
        sp_nex_data_read((void *)0x6000, 8192);
        if (page > 8)
            continue;
        sp_mmu_slot_map(2, PAGE_SCENE2 + page);
        p = (uint8_t *)0x6000;
        for (n = 8192; n; --n, ++p)
            p[-0x2000] = *p >= 128 && *p < 144 ? *p + 16 : *p;
        sp_mmu_slot_map(2, old2);
    }
    sp_mmu_slot_map(3, old3);
}

int main(void)
{
    uint8_t n, i, b;

    intrinsic_di();
    ZXN_NEXTREG(REG_TURBO_MODE, 0x03);      /* 28 MHz */
    sp_far8(boot_run, SPO_PAGE_BOOT);
    load_group(GROUP_GAME);
    load_palette(SET_GAME, RPC_SELECT_LAYER_2_PALETTE_0);
    load_palette(SET_GAME, RPC_SELECT_SPRITES_PALETTE_0);
    scene_load();

    /* From here on the original is in MMU2 and MMU3, and no file is read. */
    ZXN_NEXTREGA(REG_MMU2, PAGE_ORIG + 1);
    ZXN_NEXTREGA(REG_MMU3, PAGE_ORIG + 2);
    for (n = 0; n != 2; ++n)
        for (i = 0; i != 10; ++i) {
            b = O8((n ? 0x87DE : 0x8753) + i);
            if (i < 5) {
                keyname[n][i] = O8(0x8BA0 + 5 * n + i);
                b = ~b;
                keymap[n][i] = 0;
                while (b >>= 1)
                    ++keymap[n][i];
            } else
                keymap[n][i] = ~b;
        }
    for (n = 0; n != 66; ++n)
        flips[n] = O8(0x85B2 + n);
    for (n = 0; n != 48; ++n)
        effects[n] = orig_at(EFFECTS + n);
    g.seed = 0xABCD;
    sixty = sp_video_is_60hz();
    sp_far16((sp_far16_fn_t)view_load, VIEW);
    sound_start();
    sp_irq_im2_on((void *)(((uint16_t)vectors + 31) & ~31), frame_interrupt);
    for (;;)
        game();
}
