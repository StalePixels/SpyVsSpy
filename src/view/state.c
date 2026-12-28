/* What the view keeps in main memory.
 * WORKAROUND(z88dk bank-array-integer-range): the plain form is an array in the file that uses
 * it. In a bank, z80asm warns about its address. */
#include "view.h"

image_t rooms_image[52], parts_image[66], held_image[11], font_image, plane_image[3];
uint8_t sprites_[SPRITES * 5];
uint8_t effect_on[2], effect_send[2], effect_x[2], effect_y[2], flashing[2];
uint8_t strings[2], ends[2][6];
uint8_t clock_shown[2][3], held_shown[2], lamp_shown[2], bag_shown[2], trail_shown[2][10], beat;
