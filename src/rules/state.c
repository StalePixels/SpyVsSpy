#include "rules.h"

spy_t spies[2];
room_t rooms[ROOMS];
uint8_t cells[2][256];
game_t g;
uint8_t flips[66];
spy_t *me, *ot;
room_t *here;
