#!/usr/bin/env python3
"""Paints the parts of the two spies."""
from common import CLEAR, DARK, ITEMS, LIGHT, MID, at, edge, fine, inside, levels, picture, ramp

# the parts of the black spy. Those of the angels are blue
BLACK = {13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 28, 29, 30, 34, 35, 36, 46, 47, 48, 49, 50, 51, 52, 53, 54, 57, 59, 61, 63, 64, 65}
ANGELS = {31, 32, 33, 34, 35, 36}
BONES = {55, 56}


def dot(n, a, x, y, v):
    low = len(a) - y
    if n in BONES:
        if v == DARK:
            return ramp('ink', 0)
        return ramp('gold', 5) if n == 56 and (y < 4 or x < 4 or x > 27) else ramp('grey', 5 + (edge(a, x, y) > 0))
    if v == MID:
        # the long nose and the hands
        return ramp('skin', 2 + (edge(a, x, y) > 0) - (at(a, x, y + 1) not in (MID,)))
    if n in ANGELS:
        if v == LIGHT:
            return ramp('grey', 6)
        return ramp('sky', 2) if not inside(a, x, y) else ramp('ink', 2)
    if v == LIGHT:
        return ramp('white', 3 + min(0, edge(a, x, y)) - (at(a, x, y + 1) == DARK and at(a, x + 2, y) == DARK))
    if n in BLACK:
        top = at(a, x, y - 1)
        if top != DARK and (at(a, x, y + 1) == DARK or at(a, x + 1, y + 1) == DARK):
            return ramp('ink', 3)
        return ramp('ink', 2 if inside(a, x, y) and at(a, x, y - 2, DARK) != DARK else 1)
    return ramp('ink', 2 if inside(a, x, y) else 1)


for name, item in ITEMS.items():
    if not name.startswith('spy/part'):
        continue
    n = item['number']
    a = fine(levels(name))
    rows = [[dot(n, a, x, y, v) if v else CLEAR for x, v in enumerate(row)] for y, row in enumerate(a)]
    # a flat dark line under the feet is the shadow
    for y in range(len(a)) if n not in (1, 5, 9, 13, 17, 21) else ():
        solid = [x for x in range(len(a[0])) if a[y][x]]
        if solid and y >= len(a) - 2 and all(a[y][x] == DARK for x in range(solid[0], solid[-1] + 1)) and solid[-1] - solid[0] > 10 \
                and all(at(a, x, y - 1) != DARK or y == len(a) - 1 for x in (solid[0], solid[-1])):
            for x in solid:
                rows[y][x] = ramp('grey', 1)
    picture(name, rows)
