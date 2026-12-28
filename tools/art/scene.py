#!/usr/bin/env python3
"""Draws the walls of the rooms and the airport: gfx/scene/scene.bin. All of it is drawn here, from nothing.

The file has rows of 256 bytes. Four rooms of 72 rows, then the airport, 72 rows. Each uses 200 columns.
"""
import os

from common import ROOT, ramp, save

W, H = 200, 72
ROOM = 128
WALL, TRIM, FLOOR, CEILING = ROOM, ROOM + 6, ROOM + 9, ROOM + 14

# the corners of the back wall, and where the side walls meet the front of the room
L, R, TOP, LOW = 39, 160, 4, 40
FRONT, SIDE_TOP = 65, 21


def floor(kind, x, y):
    """The floor, in rows that get wider to the front."""
    u = (y - LOW) / (FRONT - LOW)
    depth = 1 / (1.42 - u)                          # rows of the same depth
    across = (x - 99.5) / (61 + 35 * u)             # -1 to 1
    if kind == 0:                                   # boards to the back
        n = int((across + 1) * 9)
        joint = abs((across + 1) * 9 - n) < .07 + .05 * (1 - u)
        end = abs((depth * 2.2 + n * .37) % 1) < .06
        return FLOOR + (0 if joint or end else 2 + (n * 5 % 3 == 0) + (u > .6))
    if kind == 1:                                   # tiles
        return FLOOR + (3 if (int((across + 1) * 7) + int(depth * 3.4)) % 2 else 1) + (u > .7)
    if kind == 2:                                   # a carpet with a border
        a = abs(across)
        if a < .8 and .16 < u < .86:
            edge = a > .74 or u < .24 or u > .78
            return TRIM + 1 + (edge or (int(a * 20) + int(u * 9)) % 4 == 0)
        return FLOOR + 2 + (int((across + 1) * 12) % 2)
    n = int((across + 1) * 5 + (int(depth * 2.6) % 2) * .5)     # slabs
    crack = abs((across + 1) * 5 + (int(depth * 2.6) % 2) * .5 - n) < .05 or depth * 2.6 % 1 < .09
    return FLOOR + (0 if crack else 2 + (n * 3 + int(depth * 2.6)) % 3 % 2)


def wall(kind, u, w, side):
    """u: along the wall, in dots of the back wall. w: 0 at the top, 1 at the floor. side: -1 left, 0 back, 1 right."""
    tone = 3 + side
    down = int(w * 36)
    if w > .93:
        return TRIM + 1 + (w < .96)
    if kind == 0:                                   # striped paper
        return WALL + tone + (int(u) % 8 < 3) - (down < 2)
    if kind == 1:                                   # paper above panels
        if down == 21 or down == 22:
            return TRIM + 2 - (down == 22)
        if down > 22:
            x = int(u) % 15
            return TRIM + (0 if x == 0 or down == 23 else 2 if x == 1 or down == 24 else 1)
        return WALL + tone + ((int(u) + 3 * (down // 5 % 2)) % 6 == 0 and down % 5 == 2) - (down < 2)
    if kind == 2:                                   # bricks
        row = down // 4
        if down % 4 == 3 or (int(u) + 5 * (row % 2)) % 10 == 0:
            return WALL + tone - 2
        return WALL + tone + ((int(u) + 5 * (row % 2)) // 10 * 7 + row * 3) % 5 // 4
    if down in (6, 7):                              # plaster with a rail
        return TRIM + 3 - down % 2 - 1
    return WALL + tone + (down < 6) - (down in (8, 9))


def room(kind):
    rows = []
    for y in range(H):
        line = []
        for x in range(W):
            m = min(x, W - 1 - x)                   # both sides are the same
            side = -1 if x < L else 1 if x > R else 0
            u = (m - 4) / (L - 4)                   # 0 at the front of a side wall, 1 at the back
            top = SIDE_TOP + (TOP - SIDE_TOP) * u if side else TOP
            low = FRONT + (LOW - FRONT) * u if side else LOW
            if y > 69 or m < 2:
                i = ramp('black', 0)
            elif y >= FRONT:                        # the step at the front
                i = TRIM + (2 if y == FRONT else 0 if y > 67 else 1)
            elif m < 4:
                i = TRIM + (m == 3) if y >= SIDE_TOP - 1 else CEILING
            elif y < top - 4:
                i = CEILING + (y + (x // 9 + y // 3) % 2 > 6)
            elif y < top:                           # the beam under the ceiling
                i = TRIM + (2 if y >= top - 1 or y < top - 3 else 1)
            elif y > low:
                i = floor(kind, x, y)
            elif side and m == L - 1 or not side and m == L:
                i = WALL                            # the corner
            else:
                w = (y - top) / (low - top)
                i = wall(kind, x - L if not side else 122 * (1.7 * u / (1 + .7 * u)), w, side)
            line.append(i)
        rows.append(line)
    return rows


def airport():
    rows = [[0] * W for _ in range(H)]

    def put(x, y, i):
        if 0 <= x < W and 0 <= y < H:
            rows[y][x] = i

    for y in range(H):
        for x in range(W):
            if y < 11:                              # the evening
                put(x, y, ramp('sky', 1 + y // 3))
            elif y < 14:
                put(x, y, ramp('green', 1 + (y == 11 and x * 7 % 5 < 2)))
            else:
                put(x, y, ramp('grass', 3 - (y > 40) + ((x * 13 + y * 7) % 17 == 0) - ((x * 5 + y * 11) % 23 == 0)))
    for x in range(W):                              # the fence
        for y in range(7, 13):
            if x % 5 == 0 or y in (8, 11):
                put(x, y, ramp('grey', 4 if y == 8 else 2))
    # the way from the hangar, and the runway
    for y in range(32, H):
        left, right = 82 - (y - 32) * 2.4, 122 - (y - 32) * 1.6
        for x in range(W):
            if y >= 52 or left <= x <= right:
                n = ramp('tar', 3 - (y > 60) + ((x * 7 + y * 5) % 13 == 0))
                if y == 52 and x > right or y < 52 and (abs(x - left) < 1.5 or abs(x - right) < 1):
                    n = ramp('tar', 5)
                if y in (62, 63) and x % 24 < 13:
                    n = ramp('grey', 6)
                put(x, y, n)
    # the hangar
    for y in range(1, 34):
        for x in range(66, 166):
            back = 164 - max(0, y - 18) * 1.6
            slant = 96 - (y - 1) * 3.2
            if y < 11 and slant <= x < back - max(0, 10 - y) * 0 and x < 164:
                put(x, y, ramp('steel', 2 + (int(x + y * 3.2) % 8 == 0)))
            elif y >= 11 and 66 <= x < 140 - max(0, 11 - y):
                put(x, y, ramp('brick', 3 + (x + 3 * (y // 3 % 2)) % 7 // 6 - (y % 3 == 2)))
            if y >= 11 - (x - 140) * .42 and 140 <= x <= 164 and y < 33 - (x - 140) * .6 and y > 1:
                put(x, y, ramp('brick', 1 + (y % 3 == 2) + (x % 9 == 0)))
    for y in range(13, 34):
        for x in range(82, 124):
            if y > 13 or 86 < x < 120:
                put(x, y, ramp('ink', 0) if x < 116 else ramp('tar', 0))
    for x in range(80, 126):
        put(x, 12, ramp('gold', 4))
    for y in range(12, 34):
        put(80, y, ramp('gold', 3))
        put(81, y, ramp('gold', 4))
        put(125, y, ramp('gold', 2))
    # the tower
    for y in range(2, 30):
        half = 5 + (y - 8) * .3 if y > 8 else 5
        for x in range(10, 40):
            m = x - 22.5
            if abs(m) > half:
                continue
            if y < 9:
                put(x, y, ramp('red', 3) if y < 4 else ramp('teal', 5 - (m > 1)) if x % 4 else ramp('grey', 2))
            else:
                put(x, y, ramp('red' if (y - 9) // 4 % 2 == 0 else 'grey', (4 if m < -1 else 3) + 2 * ((y - 9) // 4 % 2) - (m > 3)))
    return rows


rooms = [room(k) for k in range(4)] + [airport()]
out = b''.join(bytes(row) + bytes(256 - W) for r in rooms for row in r)
os.makedirs(os.path.join(ROOT, 'gfx', 'scene'), exist_ok=True)
open(os.path.join(ROOT, 'gfx', 'scene', 'scene.bin'), 'wb').write(out + bytes(-len(out) % 8192))
save('build/map/scene.png', [row for r in rooms for row in r])
