"""What the painters share: the original's pixels, ramps, shades and saving. Needs Pillow."""
import json
import os
import sys

sys.dont_write_bytecode = True
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'map'))
from orig import file  # noqa: E402
from PIL import Image  # noqa: E402

from palette import CLEAR, COLOURS, RAMPS  # noqa: E402

STEP = (0, 36, 73, 109, 146, 182, 219, 255)
ITEMS = {i['id']: i for i in json.load(open(os.path.join(ROOT, 'tools', 'map', 'map.json')))}
# the levels of the original's pixels, which are two dots wide
OUT, LIGHT, MID, DARK = 0, 1, 2, 3


def ramp(name, step):
    first, colours = RAMPS[name]
    return first + max(0, min(len(colours) - 1, int(step)))


def data_of(name):
    p = ITEMS[name]['pieces'][0]
    return file[p['offset']:p['offset'] + p['length']]


def levels(name):
    """The rows of a picture, one level for each pair of dots."""
    d, w = data_of(name), ITEMS[name]['width_bytes']
    return [[d[y * w + x // 4] >> (6 - 2 * (x % 4)) & 3 for x in range(4 * w)] for y in range(ITEMS[name]['height'])]


def at(a, x, y, outside=OUT):
    return a[y][x] if 0 <= y < len(a) and 0 <= x < len(a[0]) else outside


def fine(a):
    """One level for each dot. A slope between two opaque levels gets steps of one dot. The outline stays."""
    out = []
    for y, row in enumerate(a):
        line = []
        for x, v in enumerate(row):
            pair = [v, v]
            up, down, left, right = at(a, x, y - 1), at(a, x, y + 1), at(a, x - 1, y), at(a, x + 1, y)
            if v and up != down:
                if left and left != v and left in (up, down) and right != left:
                    pair[0] = left
                elif right and right != v and right in (up, down) and right != left:
                    pair[1] = right
            line += pair
        out.append(line)
    return out


def edge(a, x, y):
    """+1 where the light from the upper left falls on an edge of a flat area, -1 where the shade is."""
    v = a[y][x]
    lit = at(a, x - 1, y, v) != v or at(a, x, y - 1, v) != v
    dim = at(a, x + 1, y, v) != v or at(a, x, y + 1, v) != v
    return lit - dim


def inside(a, x, y):
    """A dot of the dark level that is no outline: all around it is dark."""
    return all(at(a, x + dx, y + dy, DARK) == DARK for dx, dy in ((-1, 0), (1, 0), (-2, 0), (2, 0), (0, 1), (0, -1)))


def save(path, rows):
    """An 8-bit palette PNG."""
    im = Image.new('P', (len(rows[0]), len(rows)))
    im.putpalette([STEP[COLOURS.get(i, 0) >> s & 7] for i in range(256) for s in (8, 4, 0)])
    im.putdata(bytes(v for row in rows for v in row))
    path = os.path.join(ROOT, path)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    im.save(path)


def picture(name, rows):
    save(f'art/{name}.png', rows)


def paint(name, dot):
    """dot(a, x, y, level) gives the index of each opaque dot of the picture."""
    a = fine(levels(name))
    picture(name, [[dot(a, x, y, v) if v else CLEAR for x, v in enumerate(row)] for y, row in enumerate(a)])
