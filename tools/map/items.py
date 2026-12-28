#!/usr/bin/env python3
"""Writes map.json: every item on the tape, from the tables of the original."""
import json
import os

from orig import mem, word, offset_of

HERE = os.path.dirname(os.path.abspath(__file__))
items = []


def add(name, kind, address, length, used_by='', **more):
    items.append(dict({'id': name, 'kind': kind, 'pieces': [{'file': 1, 'offset': offset_of(address), 'length': length}],
                       'address': '0x%04X' % address}, **more, **({'used_by': used_by} if used_by else {})))


def raw(name, kind, offset, length, note):
    items.append({'id': name, 'kind': kind, 'pieces': [{'file': 1, 'offset': offset, 'length': length}], 'used_by': note})


for name, at, n in (('basic', 0, 67), ('loader', 92, 80), ('screen', 197, 7168), ('game', 7390, 41535)):
    raw(f'tape/{name}_header', 'header', at, 21, 'the ROM')
    raw(f'tape/{name}_start', 'block', at + 21, 3, 'length and flag')
    raw(f'tape/{name}_end', 'block', at + 24 + n, 1, 'checksum')
raw('code/basic', 'code', 24, 67, 'loads the loader, and calls it')
raw('code/loader', 'code', 116, 80, 'loads the rest, and jumps to 0xA500')
add('loading/screen', 'screen', 0x4000, 6912, 'the loader. The panel stays during play')
add('text/font', 'bitmap', 0x5B00, 240, 'glyph, 0x9C02', width_bytes=1, height=240)
add('data/settings', 'data', 0x5BF0, 16, 'zeros: the computer player marks its aims here')

PICTURES = '''door/left door/left_open door/right door/right_open door/back door/back_open door/front door/front_open
door/up door/up_open door/down door/down_open thing/cabinet_l thing/cabinet_l_open thing/cabinet_r thing/cabinet_r_open
thing/shelf thing/shelf_open thing/locker_l thing/locker_l_open thing/desk thing/desk_open thing/drawer thing/drawer_open
effect/boom1 effect/boom2 effect/boom3 effect/boom4 thing/locker_r thing/locker_r_open thing/files thing/files_open
thing/radio thing/radio_open thing/coats thing/coats_open thing/window thing/window_open effect/water1 effect/water2
effect/water3 effect/water4 effect/water5 effect/water6 effect/water7 effect/water8 effect/shot1 effect/shot2
door/airport door/airport_open door/guard door/guard_open'''.split()
seen = {}
# A shut thing and an open one can share a bitmap, and a short one can be the start of a tall one.
sizes = [(word(0x7E5E + 2 * n), mem[0x7EC6 + n], mem[0x7EFA + n] + 1) for n in range(52)]
starts = sorted({a for a, _, _ in sizes})
for n, (at, w, h) in enumerate(sizes):
    if at in seen or any(a == at and w2 * h2 > w * h for a, w2, h2 in sizes):
        continue
    seen[at] = PICTURES[n]
    # The original draws three rows too many of effect/boom1: they are the top of boom2, and empty.
    end = min([a for a in starts if a > at] + [at + w * h])
    h = min(h, (end - at) // w)
    add(PICTURES[n], 'bitmap', at, w * h, 'picture, 0x94E0', width_bytes=w, height=h, number=n)
# The frames say how many rows of a part they show. The table of sizes says more for parts 11 and 63.
rows = [0] * 66
for n in range(69):
    p = word(0x8420 + 2 * n)
    for i in range(mem[p + 1]):
        rows[mem[p + 5 + 2 * i]] = max(rows[mem[p + 5 + 2 * i]], mem[p + 4 + 2 * i] + 1)
for n in range(66):
    at = word(0x84AA + 2 * n)
    if at in seen:
        continue
    w, h = (mem[0x852E + 2 * n] >> 2) + 1, rows[n] if n in (11, 63) else mem[0x852F + 2 * n] + 1
    seen[at] = 'spy/part%02d' % n
    add('spy/part%02d' % n, 'bitmap', at, w * h, 'the frames at 0x8420', width_bytes=w, height=h, number=n)
for n in range(69):
    at = word(0x8420 + 2 * n)
    add('frames/f%02d' % n, 'frame', at, 4 + 2 * mem[at + 1], 'the pointers at 0x8420', number=n)
HELD = 'cutter pliers umbrella key bomb spring bucket gun string secret case money passport plans'.split()
for n in range(11):
    at = word(0xA4C2 + 2 * n)
    if at not in seen:
        seen[at] = 1
        add('held/' + HELD[n], 'bitmap', at, 32, 'held_show, 0xA488', width_bytes=2, height=16, number=n)
for n in range(6):
    p = 0xC9CD + 6 * n
    add('panel/icon%d' % (n + 1), 'bitmap', word(p + 4), mem[p] * mem[p + 1], 'icon_show, 0xC971', width_bytes=mem[p], height=mem[p + 1], number=n)
for name, at in (('stands', 0xDB60), ('flies1', 0xDD40), ('flies2', 0xDF20)):
    add('plane/' + name, 'bitmap', at, 240, 'the airport, 0xD32B', width_bytes=8, height=30)
    add('plane/' + name + '_mask', 'bitmap', at + 240, 240, 'the airport, 0xD32B', width_bytes=8, height=30)

add('packed/walls', 'zeros3', 0x7B26, 0x7D54 - 0x7B26, 'room_draw, 0x9322', rows=8)
add('packed/airport', 'zeros2', 0xD69C, 0xDB5C - 0xD69C, '0xD3D6', rows=9)

# tables: address, length, name, use
TABLES = [
    (0x7864, 52, 'slant_pointers', 'by the distance from the middle: a table of columns by the row'), (0x7898, 26 * 25, 'slants', ''),
    (0x7D54, 8, 'wall_side', '0x9349'),
    (0x7DE6, 48, 'room_offsets', 'the bytes of a door in a room record'), (0x7E16, 72, 'room_pointers', 'made at the start of a game'),
    (0x7E5E, 104, 'picture_pointers', ''), (0x7EC6, 52, 'picture_widths', ''), (0x7EFA, 52, 'picture_heights', 'less 1'),
    (0x7F2E, 52, 'picture_x', 'in units of 2 pixels'), (0x7F62, 52, 'picture_y', ''), (0x7F96, 34, 'thing_pointers', ''),
    (0x7FB8, 55, 'things', 'column or row, width, height, picture shut, picture open'),
    (0x7FEF, 6, 'door_place', 'the fixed coordinate of a door'), (0x7FF5, 18, 'door_front', 'where the computer stands for a door'),
    (0x8007, 8, 'door_free', 'the places that a door can have'), (0x800F, 25, 'cell_rows', ''), (0x8028, 23, 'cell_columns', ''),
    (0x803F, 51, 'cell_x', 'column of a cell by x + 25'), (0x8072, 1, 'plan_step', ''), (0x8073, 16, 'plan_pointers', 'by the level'),
    (0x8083, 16, 'map_pointers', ''), (0x8093, 16, 'map_places', 'line and column of the map'), (0x80A3, 8, 'level_rooms', ''),
    (0x80AB, 8, 'map_columns', ''), (0x80B3, 8, 'map_lines', ''), (0x80BB, 8, 'level_rarity', ''), (0x80C3, 0x8198 - 0x80C3, 'maps', 'the place of each room on the map'),
    (0x8198, 48, 'airports', 'four rooms for each level'), (0x81C8, 4, 'map_glyphs', ''), (0x81CC, 32, 'map_bitmaps', 'a room, and a room with a secret'),
    (0x81EC, 4, 'door_row', 'where he comes in'), (0x81F2, 32, 'colours', ''), (0x8212, 3, 'thing_masks', ''), (0x8215, 6, 'thing_lists', ''),
    (0x821B, 0x826B - 0x821B, 'thing_places', ''), (0x826B, 3, 'thing_first', ''), (0x826E, 17, 'thing_has', ''),
    (0x827F, 16, 'directions', 'by the keys'), (0x828F, 16, 'turns', ''), (0x829F, 8, 'looks', ''), (0x82A7, 12, 'spring_frames', ''),
    (0x82B3, 17, 'shock_flashes', ''), (0x82C4, 18, 'shock_frames', ''), (0x82D6, 16, 'club_keys', ''), (0x82E6, 20, 'club_frames', ''),
    (0x82FA, 20, 'hit_frames', ''), (0x830E, 20, 'hit_reach', ''), (0x8322, 14, 'reach', ''), (0x8330, 10, 'feel_x', ''), (0x833A, 10, 'feel_y', ''),
    (0x8344, 20, 'walk_pointers', ''), (0x8358, 50, 'walks', 'steps, gait, tables of x, height and y'), (0x838A, 86, 'walk_steps', ''),
    (0x83E0, 64, 'gaits', 'frames'), (0x8420, 138, 'frame_pointers', ''), (0x84AA, 132, 'part_pointers', ''), (0x852E, 132, 'part_sizes', ''),
    (0x85B2, 66, 'part_faces', 'which way a part looks'), (0x85F4, 239, 'small', 'the computer player, the score, the trail'),
    (0x86E3, 11, 'white', 'constants of the white spy'), (0x86EE, 118, 'white_state', 'his record'), (0x876E, 11, 'black', ''), (0x8779, 118, 'black_state', ''),
    (0x8B8F, 64, 'menu', 'keys, minutes, targets of the trapulator'), (0x8BE2, 135, 'text_pointers', 'address and length'), (0x8C69, 0x8EFE - 0x8C69, 'texts', ''),
    (0x8A0E, 6, 'tempo', 'of a fight, by the IQ'), (0xA4C2, 22, 'held_pointers', ''), (0xABE5, 48, 'effects', ''), (0xC9CD, 36, 'icons', ''),
    (0xCAB2, 45, 'sounds', 'noise or tone, frames, cycles, delay'), (0xD179, 54, 'shifts', 'code that shifts a sprite'),
]
for at, n, name, use in TABLES:
    add('table/' + name, 'data', at, n, use)

CODE = [
    (0x8F2F, 'where_buffer'), (0x8F5D, 'where_screen'), (0x8F81, 'game_start'), (0x9036, 'room_of_spy'), (0x9056, 'room_draw'), (0x92DD, 'cells_clear'),
    (0x93B1, 'mind_reset'), (0x93F6, 'buffers'), (0x948E, 'trail_clear'), (0x94E0, 'picture'), (0x95CD, 'random'), (0x960C, 'level_make'),
    (0x9971, 'slant'), (0x99B7, 'map_show'), (0x9B0C, 'score'), (0x9B89, 'time_bonus'), (0x9C02, 'glyph'), (0x9C20, 'trail'), (0x9CC4, 'wait'),
    (0x9CE5, 'menu'), (0x9FAE, 'wipe'), (0xA02D, 'text'), (0xA10F, 'click'), (0xA15B, 'string'), (0xA287, 'turn_part'), (0xA315, 'briefcase'),
    (0xA36A, 'pick_spy'), (0xA39B, 'drop'), (0xA3FE, 'guard'), (0xA463, 'close_things'), (0xA488, 'held_show'), (0xA500, 'start'), (0xA624, 'turn'), (0xAC15, 'panel_clear'),
    (0xACA1, 'walk'), (0xB122, 'feel'), (0xB43F, 'take'), (0xB4FA, 'in_way'), (0xB563, 'enter'), (0xB626, 'part'), (0xB662, 'trapulator'),
    (0xB721, 'beside'), (0xB78E, 'tie'), (0xB812, 'mind'), (0xBD54, 'mind_way'), (0xBF10, 'mind_plan'), (0xC209, 'mind_fight'), (0xC399, 'mind_walk'),
    (0xC6BB, 'interrupt'), (0xC7BF, 'keys'), (0xC83B, 'clocks'), (0xC971, 'icon_show'), (0xC9F1, 'secrets_blink'), (0xCA10, 'sound'), (0xCADF, 'sprite_place'),
    (0xCB7F, 'sprite_draw'), (0xCE74, 'sprite_show'), (0xCFDA, 'sprite_save'), (0xD05B, 'spies_draw'), (0xD1AF, 'where_left'), (0xD1C4, 'airport'), (0xD44E, None)]
data = sorted((int(i['address'], 16), i['pieces'][0]['length']) for i in items if 'address' in i)
for (at, name), (end, _) in zip(CODE, CODE[1:]):
    # a routine can have data inside: it is in pieces
    pieces, a = [], at
    for d, n in data + [(end, 0)]:
        if d + n <= a:
            continue
        if d >= end:
            d = end
        if d > a:
            pieces.append({'file': 1, 'offset': offset_of(a), 'length': d - a})
        a = d + n
        if a >= end:
            break
    items.append({'id': 'code/' + name, 'kind': 'code', 'pieces': pieces, 'address': '0x%04X' % at})

with open(os.path.join(HERE, 'map.json'), 'w') as f:
    f.write('[\n' + ',\n'.join(' ' + json.dumps(i) for i in items) + '\n]\n')
