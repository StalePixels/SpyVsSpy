#!/usr/bin/env python3
"""Decodes every item of map.json into build/map/items/, and lists the bytes of the tape that no item has.

It stops when an item is outside the file, when two items overlap, when a pointer leads to
something that is no item, or when a packed picture does not end where the map says.
Needs Pillow.
"""
import json
import os
import sys

from PIL import Image

from orig import ROOT, file, mem, word

OUT = os.path.join(ROOT, 'build', 'map', 'items')
items = json.load(open(os.path.join(ROOT, 'tools', 'map', 'map.json')))
owner = [None] * len(file)
at = {}
# places where the original uses the same bytes for two things
SHARED = {('table/door_free', 'table/door_front')}


def stop(text):
    sys.exit('check.py: ' + text)


def data_of(item):
    return b''.join(file[p['offset']:p['offset'] + p['length']] for p in item['pieces'])


def save(name, width, height, get):
    path = os.path.join(OUT, name + '.png')
    os.makedirs(os.path.dirname(path), exist_ok=True)
    im = Image.new('L', (width, height))
    im.putdata([0 if get(x, y) else 255 for y in range(height) for x in range(width)])
    im.save(path)


def unpack(data, kind, rows):
    """Bytes as they are. A 0 begins a run of zeros: its length is the byte at 1 or 2 from it."""
    out, i = [], 0
    step = {'zeros2': 1, 'zeros3': 2}[kind]
    while len(out) < rows * 200:
        if data[i]:
            out.append(data[i])
            i += 1
        else:
            out += [0] * data[i + step]
            i += step + 1
    if i != len(data) or not 0 <= len(out) - rows * 200 < 8:    # the last run can be a little too long
        stop(f'a packed picture ends at {i} of {len(data)}, with {len(out)} bytes')
    return out[:rows * 200]


for item in items:
    for p in item['pieces']:
        if p['offset'] + p['length'] > len(file):
            stop(item['id'] + ' is outside the file')
        for i in range(p['offset'], p['offset'] + p['length']):
            if owner[i] and (item['id'], owner[i]) not in SHARED and (owner[i], item['id']) not in SHARED:
                stop(f'{item["id"]} and {owner[i]} have the same byte, {i}')
            owner[i] = item['id']
    if 'address' in item:
        at[int(item['address'], 16)] = item
    d = data_of(item)
    if item['kind'] == 'bitmap':
        w = item['width_bytes']
        if w * item['height'] != len(d):
            stop(item['id'] + ' has another size than its bytes')
        save(item['id'], 8 * w, item['height'], lambda x, y: d[y * w + x // 8] >> (7 - x % 8) & 1)
    elif item['kind'] == 'screen':
        save(item['id'], 256, 192, lambda x, y: d[(y & 0xC0) << 5 | (y & 7) << 8 | (y & 0x38) << 2 | x // 8] >> (7 - x % 8) & 1)
    elif item['kind'] in ('zeros2', 'zeros3'):
        b = unpack(d, item['kind'], item['rows'])
        save(item['id'], 200, 8 * item['rows'], lambda x, y: b[y // 8 * 200 + x // 8 * 8 + y % 8] >> (7 - x % 8) & 1)
    elif item['kind'] == 'frame':
        for n in d[5::2]:
            if n >= 66:
                stop(item['id'] + ' has a part that is not there')

for name, first, count, kind in (('pictures', 0x7E5E, 52, 'bitmap'), ('parts', 0x84AA, 66, 'bitmap'), ('frames', 0x8420, 69, 'frame'), ('held', 0xA4C2, 11, 'bitmap')):
    for n in range(count):
        a = word(first + 2 * n)
        if at.get(a, {}).get('kind') != kind and not (name == 'parts' and n == 0):
            stop(f'pointer {n} of the {name} leads to 0x{a:04X}, which is no {kind}')

lines = []
for n in range(45):
    a, length = word(0x8BE2 + 3 * n), mem[0x8BE4 + 3 * n]
    lines.append(f'{n}: ' + ''.join(chr(c) for c in mem[a:a + length]))
os.makedirs(os.path.join(OUT, 'text'), exist_ok=True)
open(os.path.join(OUT, 'text', 'texts.txt'), 'w').write('\n'.join(lines) + '\n')
sounds = []
for n in range(1, 10):
    kind, frames, cycles, low, high = mem[0xCAAD + 5 * n:0xCAB2 + 5 * n]
    sounds.append(f'{n}: {"noise" if kind else "tone"}, {frames + 1} frames, {cycles} cycles of {low} + {high} * 256')
open(os.path.join(OUT, 'text', 'sounds.txt'), 'w').write('\n'.join(sounds) + '\n')

print(f'{len(items)} items')
i = 0
while i < len(file):
    j = i
    while j < len(file) and owner[j] == owner[i]:
        j += 1
    if owner[i] is None:
        a = i - 7414 + 0x5DC0 if i >= 7414 else i - 221 + 0x4000
        part = file[i:j]
        print(f'no item: {i}:{j - i} at 0x{a:04X}' + (', zeros' if not any(part) else ''))
    i = j
