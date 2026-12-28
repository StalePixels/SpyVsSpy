#!/usr/bin/env python3
"""Paints the doors, the furniture, the effects, what a spy holds, the plane, and the letters."""
from common import CLEAR, DARK, LIGHT, MID, OUT, at, data_of, edge, fine, inside, levels, paint, picture, ramp, ITEMS


def door_dot(sheet):
    """A wooden door with two panels. `sheet` gives (across, down) of a dot in the leaf, 0 to 1, or None."""
    def dot(a, x, y, v):
        if v == DARK:
            if inside(a, x, y):
                return ramp('wood', 1)
            # the knob is the dark that is all inside the leaf
            around = [at(a, x + dx, y + dy) for dx in (-3, 3) for dy in (-3, 3)]
            if around.count(MID) == 4 or (around.count(MID) >= 3 and at(a, x, y - 3) == MID and at(a, x, y + 3) == MID):
                return ramp('gold', 5 if at(a, x, y - 1) == MID else 3)
            return ramp('wood', 0)
        place = sheet(x, y)
        tone = 4
        if place:
            u, w = place
            for top, low in ((.10, .42), (.54, .90)):
                if .18 <= u <= .82 and top <= w <= low:
                    tone = 3
                    if u < .28 or w < top + .05:
                        tone = 2
                    elif u > .74 or w > low - .05:
                        tone = 5
        return ramp('wood', tone + (1 if edge(a, x, y) > 0 else 0))
    return dot


def door(name, sheet):
    paint(name, door_dot(sheet))


def slope(x0, x1, top0, top1, low0, low1):
    """A leaf in the side wall: its upper and lower edge go from the first to the second line."""
    def place(x, y):
        u = (x - x0) / (x1 - x0)
        if not 0 <= u <= 1:
            return None
        top, low = top0 + (top1 - top0) * u, low0 + (low1 - low0) * u
        return u, (y - top) / (low - top)
    return place


door('door/left', slope(2, 10, 5, 1, 36, 30))
door('door/right', slope(8, 16, 1, 5, 32, 38))
door('door/back', slope(2, 21, 1, 1, 28, 28))
door('door/front', lambda x, y: None)


def frame_dot(a, x, y, v):
    """An open door: the frame, and the dark way behind it."""
    if v == DARK:
        return ramp('wood', 3 if edge(a, x, y) > 0 else 1)
    return ramp('wood', 4)


def way(name, dot, first=0):
    """An open door, with the dark behind it in the places that the original leaves clear."""
    a = fine(levels(name))
    rows = []
    for y, row in enumerate(a):
        solid = [x for x, v in enumerate(row) if v]
        line = [dot(a, x, y, v) if v else CLEAR for x, v in enumerate(row)]
        if solid and y >= first:
            for x in range(solid[0], solid[-1]):
                if not row[x]:
                    line[x] = ramp('ink', 1 if y > len(a) * 3 // 4 or x > solid[-1] - 3 else 0)
        rows.append(line)
    picture(name, rows)


way('door/back_open', frame_dot)
way('door/front_open', frame_dot)
way('door/left_open', door_dot(slope(12, 18, 4, 1, 32, 29)))
way('door/right_open', door_dot(slope(6, 12, 1, 5, 32, 38)))


def ladder_dot(a, x, y, v):
    rung = at(a, x - 2, y) == DARK and at(a, x + 2, y) == DARK
    return ramp('gold', 3 if rung else 4 if edge(a, x, y) > 0 else 2)


paint('door/up_open', ladder_dot)


def hatch_dot(a, x, y, v):
    """The mat over the hole."""
    if v == DARK:
        return ramp('red', 0)
    return ramp('red', 2 + (x // 2 + y) % 2 + (y < 2))


def hatch():
    a = fine(levels('door/down'))
    rows = [[hatch_dot(a, x, y, v) if v else CLEAR for x, v in enumerate(row)] for y, row in enumerate(a)]
    # the weave of the original has holes in it. They are the mat too
    for y, row in enumerate(a):
        solid = [x for x, v in enumerate(row) if v]
        if solid and y:
            for x in range(solid[0], solid[-1] + 1):
                if not row[x]:
                    rows[y][x] = ramp('gold', 3 + (y < 3)) if (x // 2 + y) % 4 == 0 else ramp('red', 3)
    picture('door/down', rows)


hatch()


def hole_dot(a, x, y, v):
    if inside(a, x, y):
        return ramp('black', 0)
    return ramp('grey', 1 if y > 3 else 3)


def hole():
    a = fine(levels('door/down_open'))
    rows = []
    for y, row in enumerate(a):
        solid = [x for x, v in enumerate(row) if v]
        line = []
        for x, v in enumerate(row):
            if v:
                line.append(ramp('black', 0) if 4 < y < len(a) - 1 or inside(a, x, y) else ramp('grey', 3 if y < 2 else 2))
            elif solid and solid[0] < x < solid[-1] and y:
                line.append(ramp('grey', 0) if y > 2 else ramp('wood', 1))      # the side of the hole
            else:
                line.append(CLEAR)
        rows.append(line)
    picture('door/down_open', rows)


hole()


def airport_dot(a, x, y, v):
    """A steel door with a plane on it."""
    if v == DARK:
        if 3 < x < 20 and 2 < y < 28:
            return ramp('blue', 3)
        return ramp('steel', 0 if x < 2 or x > 21 else 1)
    if v == LIGHT:
        return ramp('grey', 6)
    return ramp('steel', 4 + (edge(a, x, y) > 0) - (x > 17))


paint('door/airport', airport_dot)


def guard_dot(a, x, y, v):
    if x < 2 or x > 21 or y < 1:
        return ramp('steel', 1)
    if v == LIGHT:
        return ramp('gold', 5) if y < 14 else ramp('gold', 4)
    if v == DARK:
        if y > 20 and inside(a, x, y):
            return ramp('ink', 2)
        return ramp('ink', 1)
    if 3 <= y <= 10 and 6 <= x <= 17:
        return ramp('skin', 2 + (edge(a, x, y) > 0)) if y > 5 else ramp('blue', 3)
    return ramp('blue', 3 + (edge(a, x, y) > 0))


paint('door/guard_open', guard_dot)


# ----------------------------------------------------------- furniture -- #

def cabinet(front, side):
    """Drawers in the light, and a side in the shade."""
    def dot(a, x, y, v):
        if v == DARK:
            if inside(a, x, y):
                return ramp('wood', 1 + side(x, y))
            return ramp('wood', 0)
        return ramp('pine', 2 + front + edge(a, x, y))
    return dot


paint('thing/cabinet_l_open', cabinet(1, lambda x, y: (x > 6) + (x % 10 == 5)))
paint('thing/cabinet_r', cabinet(1, lambda x, y: (x < 17) + (x % 10 == 9)))


def shelf_dot(a, x, y, v):
    """Books on a shelf: each has its colour."""
    books = ('red', 'blue', 'green', 'gold', 'plum', 'teal', 'brick')
    if v == DARK and 2 <= y <= 11 and 5 < x < 34:
        n = x // 4
        top = y == 0 or at(a, x, y - 1) != DARK
        return ramp(books[(n * 3 + n // 3) % 7], 4 if top else 1 if x % 4 == 3 else 3 if y != 8 else 5)
    if v == DARK:
        return ramp('wood', 1)
    if v == LIGHT:
        return ramp('wood', 1)                  # the back of the shelf
    return ramp('wood', 4 + (edge(a, x, y) > 0))


paint('thing/shelf_open', shelf_dot)


def desk_dot(a, x, y, v):
    if v == DARK:
        if y < 3:
            return ramp('pine', 4 if y < 2 else 2)
        return ramp('wood', 0 if not inside(a, x, y) else 1)
    return ramp('pine', 2 + edge(a, x, y))


paint('thing/desk', desk_dot)


def locker(tone):
    def dot(a, x, y, v):
        if v == DARK:
            return ramp('teal', 1 if inside(a, x, y) else 0)
        return ramp('teal', tone + edge(a, x, y))
    return dot


paint('thing/locker_l_open', locker(4))
for n in ('thing/locker_r', 'thing/locker_r_open'):
    paint(n, locker(4))


def aid_dot(a, x, y, v):
    """The box on the wall has a red cross."""
    if v == LIGHT:
        return ramp('grey', 6)
    if v == MID:
        return ramp('red', 3) if 3 < x < 13 else ramp('grey', 4)
    return ramp('grey', 1)


for n in ('thing/drawer', 'thing/drawer_open'):
    paint(n, aid_dot)


def files_dot(a, x, y, v):
    if v == DARK:
        return ramp('steel', 0) if not inside(a, x, y) else ramp('steel', 1)
    return ramp('steel', 4 + edge(a, x, y) - (x > 15 and at(a, x + 4, y) in (OUT, DARK) and at(a, x - 3, y) == DARK))


for n in ('thing/files', 'thing/files_open'):
    paint(n, files_dot)


def radio_dot(a, x, y, v):
    """A television on the wall."""
    if v == DARK:
        if 3 < x < 17 and 2 < y < 10:
            if inside(a, x, y):
                return ramp('teal', 5 if x + y < 11 else 4 if x + y < 16 else 3)
            return ramp('teal', 1)
        return ramp('gold', 5) if x > 16 else ramp('wood', 0)
    return ramp('wood', 4 + edge(a, x, y))


paint('thing/radio', radio_dot)


def coats(shift):
    """A stand with two coats."""
    def dot(a, x, y, v):
        x -= shift
        if v == MID:
            return ramp('gold' if x > 7 else 'red', 3 + (edge(a, x + shift, y) > 0))
        if x < 5 and 8 < y < 24:
            return ramp('blue', 2 + (edge(a, x + shift, y) > 0) + (x == 2))
        return ramp('wood', 3 if edge(a, x + shift, y) > 0 else 1)
    return dot


paint('thing/coats', coats(0))
paint('thing/coats_open', coats(4))


def portrait_dot(a, x, y, v):
    """A portrait of the chief in a gold frame."""
    if v == DARK:
        if x < 2 or x > 27 or y < 1 or y > 12:
            return ramp('gold', 4 if x < 2 or y < 1 else 2)
        return ramp('plum', 1)
    return ramp('skin', 2 + (edge(a, x, y) > 0))


def portrait():
    a = fine(levels('thing/window'))
    rows = [[portrait_dot(a, x, y, v) if v else CLEAR for x, v in enumerate(row)] for y, row in enumerate(a)]
    for y in range(1, 13):
        for x in range(2, 28):
            if not a[y][x]:
                rows[y][x] = ramp('green', 1 + (x + y < 14) + (x > 22 and y > 8 and 0))
    picture('thing/window', rows)


portrait()


# ------------------------------------------------------------- effects -- #

def boom(name, heat):
    """Fire in the middle, smoke around it."""
    a = fine(levels(name))
    w, h = len(a[0]), len(a)
    rows = []
    for y, row in enumerate(a):
        line = []
        for x, v in enumerate(row):
            far = ((x - w / 2) / (w / 2)) ** 2 + ((y - h / 2) / (h / 2)) ** 2
            if not v:
                line.append(CLEAR)
            elif v == DARK:
                line.append(ramp('grey', 0) if far > heat else ramp('red', 1 + (far < heat / 2)))
            else:
                line.append(ramp('fire', 3 - int(3 * far / heat)) if far < heat else ramp('grey', 2 + (v == LIGHT)))
        rows.append(line)
    picture(name, rows)


boom('effect/boom1', 1.6)
boom('effect/boom2', 1.0)
boom('effect/boom3', .5)


def nothing(name):
    """The original has a pointer to a text of its authors here, and shows it as a puff of dots."""
    i = ITEMS[name]
    picture(name, [[CLEAR if (x * 7 + y * 5) % 11 or y > 6 else ramp('grey', 3) for x in range(8 * i['width_bytes'])] for y in range(i['height'])])


nothing('effect/boom4')


def water_dot(a, x, y, v):
    if y < 6 and inside(a, x, y):
        return ramp('steel', 3)
    if y < 4 and v == DARK:
        return ramp('steel', 2)
    return ramp('sky', 5 if v != DARK or (x + y) % 3 == 0 else 3)


for n in (1, 2, 3, 4, 5, 7, 8):
    paint(f'effect/water{n}', water_dot)
paint('effect/shot1', lambda a, x, y, v: ramp('fire', 3 if v != DARK else 1 + (x + y) % 2))


# ---------------------------------------------------- what a spy holds -- #

HELD = {'cutter': ('red', 'steel'), 'pliers': ('red', 'steel'), 'umbrella': ('plum', 'wood'), 'key': ('gold', 'gold'),
        'bomb': ('ink', 'fire'), 'spring': ('steel', 'steel'), 'bucket': ('blue', 'gold'), 'gun': ('steel', 'pine'), 'secret': ('red', 'red'),
        'case': ('wood', 'gold')}
for name, (body, other) in HELD.items():
    i = ITEMS['held/' + name]
    d = data_of('held/' + name)
    a = [[d[2 * y + x // 8] >> (7 - x % 8) & 1 for x in range(16)] for y in range(16)]
    rows = []
    for y in range(16):
        line = []
        for x in range(16):
            if not a[y][x]:
                line.append(CLEAR)
            else:
                near = sum(at(a, x + dx, y + dy) for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)))
                lit = not at(a, x - 1, y) or not at(a, x, y - 1)
                line.append(ramp(body if near > 2 else other, (4 if lit else 3) if near > 2 else 4))
        rows.append(line)
    # what is empty between lines of the thing is its light side
    for y in range(1, 15):
        solid = [x for x in range(16) if a[y][x]]
        for x in range(solid[0] + 1 if solid else 16, solid[-1] if solid else 0):
            up = any(a[k][x] for k in range(y))
            low = any(a[k][x] for k in range(y + 1, 16))
            if not a[y][x] and up and low and name in ('cutter', 'bucket', 'case', 'bomb'):
                rows[y][x] = ramp(other, 5)
    picture('held/' + name, rows)

# -------------------------------------------------- the plane, letters -- #


def plane():
    """A yellow biplane, twice: parked, and with the pilot."""
    for name in ('stands', 'flies1', 'flies2'):
        d, m = data_of('plane/' + name), data_of('plane/' + name + '_mask')
        rows = []
        for y in range(30):
            line = []
            for x in range(64):
                ink = d[8 * y + x // 8] >> (7 - x % 8) & 1
                clear = m[8 * y + x // 8] >> (7 - x % 8) & 1
                if clear and not ink:
                    line.append(CLEAR)
                elif ink:
                    line.append(ramp('ink', 1) if y > 2 else ramp('red', 1))
                else:
                    line.append(ramp('red', 4 if y % 6 < 3 else 3) if y < 14 and x < 24 else ramp('gold', 5 if y < 17 else 4) if y < 21 else ramp('red', 3))
            rows.append(line)
        picture('plane/' + name, rows)


plane()

d = data_of('text/font')
picture('text/font', [[ramp('grey', 6) if d[y] >> (7 - x) & 1 else CLEAR for x in range(8)] for y in range(240)])
