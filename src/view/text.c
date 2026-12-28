/* Letters and texts of the original. */
#include "view.h"

uint8_t text_ink, text_paper;

void letter_at(uint8_t x, uint8_t y, uint8_t c)
{
    const uint8_t *from = WIN1 + font_image.at;
    uint8_t *to;
    uint8_t row, i, old0 = ZXN_READ_REG(REG_MMU0), old1 = ZXN_READ_REG(REG_MMU1);

    if (c == ' ')
        c = 0;
    from += (uint16_t)(c & 63) * 40;
    win1(font_image.page);
    for (row = 0; row != 5; ++row, ++y) {
        win0(PAGE_L2 + (y >> 5));
        to = WIN0 + ((uint16_t)(y & 31) << 8 | x);
        for (i = 8; i; --i, ++from, ++to)
            if (*from != CLEAR)
                *to = text_ink;
            else if (text_paper != CLEAR)
                *to = text_paper;
    }
    win0(old0);
    win1(old1);
}

void letter(uint8_t x, uint8_t y, uint8_t c)
{
    letter_at(x << 3, (y << 3) + 2, c);
}

uint8_t text_length(uint8_t n)
{
    return O8(0x8BE4 + 3 * n);
}

void text(uint8_t x, uint8_t y, uint8_t n)
{
    const uint8_t *p = ORIG(O16(0x8BE2 + 3 * n));
    uint8_t i;

    for (i = text_length(n); i; --i)
        letter(x++, y, *p++);
}

void digits_put(uint8_t x, uint8_t y, uint8_t bcd)
{
    letter(x, y, 0x5B + (bcd >> 4));
    letter(x + 1, y, 0x5B + (bcd & 15));
}
