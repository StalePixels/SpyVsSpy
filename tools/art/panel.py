#!/usr/bin/env python3
"""Paints the loading screen. The machine around the two views stays on the screen during play."""
from common import data_of, picture, ramp

d = data_of('loading/screen')
W, H = 256, 192


def ink(x, y):
    return 0 <= x < W and 0 <= y < H and d[(y & 0xC0) << 5 | (y & 7) << 8 | (y & 0x38) << 2 | x // 8] >> (7 - x % 8) & 1


from orig import mem  # noqa: E402


def colour(x, y):
    """0 to 7 of the Spectrum, the bright bit left out."""
    if not (0 <= x < W and 0 <= y < H):
        return -1
    a = mem[0x5800 + (y >> 3) * 32 + x // 8]
    return a & 7 if ink(x, y) else a >> 3 & 7


BLACK, BLUE, RED, MAGENTA, GREEN, CYAN, YELLOW, WHITE = range(8)
rows = [[0] * W for _ in range(H)]


def lit(x, y):
    """+1 on an edge towards the light, -1 on one away from it."""
    c = colour(x, y)
    return (colour(x - 1, y) != c or colour(x, y - 1) != c) - (colour(x + 1, y) != c or colour(x, y + 1) != c)


ICONS = [('ink', 'fire'), ('steel', 'steel'), ('blue', 'gold'), ('steel', 'pine'), ('red', 'gold'), ('green', 'pine')]

for y in range(H):
    v, t = y // 96, y % 96
    for x in range(W):
        c = colour(x, y)
        i = None
        if 8 <= x < 208 and 16 <= t < 88:                       # inside a view
            u = x - 8
            if v == 0:
                far = ((x - 108) / 100) ** 2 + ((t - 52) / 36) ** 2
                if c == GREEN:
                    i = ramp('green', 4 - int(2.2 * far)) if not 24 <= t < 32 else ramp('green', 1 + (t < 27))
                elif c == WHITE:
                    i = ramp('white', 3 + min(0, lit(x, y)) - (t > 62) - (t > 72))
                elif c == YELLOW:
                    i = ramp('gold', 5 - (t - 48) // 3)
                else:
                    i = ramp('ink', 3 if lit(x, y) > 0 else 1 + (t < 48))
            else:
                i = ramp('teal', 5 - t % 8 // 2) if c == CYAN else ramp('blue', 3 - abs(t - 52) // 14)
        elif x >= 216 and 8 <= t < 64:                          # the trapulator
            if x > 253 or t < 9 or t > 62 or c == RED:
                i = ramp('steel', 1)
            else:
                n = 2 * min(2, (t - 11) // 17) + (x > 235)
                body, other = ICONS[n]
                if c == BLUE:
                    solid = sum(colour(x + dx, y + dy) == BLUE for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)))
                    i = ramp(body, 1 if solid < 4 else 3 - (y % 17 > 12))
                    if n == 0 and x < 220:
                        i = ramp('fire', 2)
                    if n == 3 and t > 34:
                        i = ramp(other, 1)
                    if n == 5:
                        i = ramp(body, 2 + (x // 3) % 2)
                else:
                    paper = ('grey', 6) if v == 0 else ('gold', 5)
                    i = ramp(paper[0], paper[1] - (t > 55 or x > 250))
        elif x >= 216 and 64 <= t < 72:                         # the name
            i = (ramp('grey', 6) if c == WHITE else ramp('ink', 1)) if x < 255 else ramp('steel', 0)
        elif 216 <= x < 232 and 72 <= t < 88:                   # what he holds
            i = ramp('green', 1 + (x == 216 or t == 72) - (x == 231 or t == 87))
        elif c == CYAN and (t < 8 or x >= 216):                 # behind the machine
            i = ramp('night', 5 - y * 5 // H - ((x * 7 + y * 3) % 23 == 0))
        elif c == RED:
            i = ramp('red', 3 + lit(x, y) - (t > 5))
        elif c == YELLOW:
            i = ramp('gold', 4)
        elif c == GREEN:
            i = ramp('green', 2)
        elif x >= 232 and 72 <= t < 90:                         # the pipe
            i = ramp('steel', 1 + (x + t) % 3 * 2) if c == BLACK else ramp('night', 4)
        elif t < 8:                                             # the strip with the clock
            i = ramp('tar', 1 + (t == 0) - (t == 7))
        else:                                                   # the frame of a view
            left, right, top, low = x - 1, 214 - x, t - 8, 95 - t
            near = min(left, right, top, low)
            shade = 1 if near in (left, top) else -1
            if 38 <= x < 194 and 88 <= t < 94:                  # the slot with his way through the rooms
                i = ramp('steel', 0 if t > 88 else 1)
            elif c == WHITE:
                i = ramp('steel', 4 + shade if near < 3 else 3 - shade)
            else:
                i = ramp('steel', 1 if near < 4 else 0)
                if x < 1 or 212 < x < 216:
                    i = ramp('steel', 0)
        rows[y][x] = i
picture('loading/screen', rows)
