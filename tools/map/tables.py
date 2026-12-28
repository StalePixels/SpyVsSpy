#!/usr/bin/env python3
"""Writes gfx/pictures.json from map.json. It stops when the map and the region disagree."""
import json
import os

from orig import ROOT

PAGE = 48                   # src/view/pages.h has the plan of the pages
FIRST = 0x4000
# 0x5C00 to 0x5DBF is not on the tape: the second piece only fills these places
PIECES = [(221, 7168), (221, 448), (7414, 41535)]
items = json.load(open(os.path.join(ROOT, 'tools', 'map', 'map.json')))


def place(address):
    n = address - FIRST
    for offset, length in PIECES:
        if n < length:
            return offset + n
        n -= length


pictures, size = [], 0
for i in items:
    group = i['id'].split('/')[0]
    if i['kind'] != 'bitmap' or group not in ('door', 'thing', 'effect', 'spy', 'held', 'plane', 'text') or i['id'].endswith('_mask'):
        continue
    if place(int(i['address'], 16)) != i['pieces'][0]['offset']:
        raise SystemExit(i['id'] + ': the map and the region disagree')
    pictures.append({'id': i['id'], 'region': 'game', 'address': i['address'], 'kind': 'bitmap', 'width_bytes': i['width_bytes'],
                     'height': i['height'], 'sets': ['game']})
    size += 8 * i['width_bytes'] * i['height']
pages = size // 8192 + 2
out = {
    'regions': [{'name': 'game', 'page': PAGE, 'first': '0x4000', 'pieces': [{'file': 1, 'offset': o, 'length': n} for o, n in PIECES]}],
    'groups': [{'name': 'game', 'region': 'game', 'page': PAGE + 6, 'pages': pages, 'pictures': ['door', 'thing', 'effect', 'spy', 'held', 'plane', 'text']}],
    'sets': [{'name': 'game', 'first': 0, 'count': 256}],
    'pictures': pictures, 'data': []}
with open(os.path.join(ROOT, 'gfx', 'pictures.json'), 'w') as f:
    f.write('{\n' + ',\n'.join(f' "{k}": [\n' + ',\n'.join('  ' + json.dumps(e) for e in v) + '\n ]' for k, v in out.items()).replace('[\n\n ]', '[]') + '\n}\n')
print(f'{len(pictures)} pictures, {size} dots, pages {PAGE + 6} to {PAGE + 5 + pages}')
