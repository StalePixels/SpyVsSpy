#!/usr/bin/env python3
"""The rules of src/rules beside the original: every byte of the state, after every turn.

usage: rules.py [-k] [-c] [NAME ...]

SPY_ROMS is the folder of MAME's ROM sets, with `spectrum`. -k uses the logs that are there.
-c says which lines of the rules no scenario reaches.
"""
import os
import random
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
OUT = os.path.join(ROOT, 'build', 'test')
TAPE = os.path.join(ROOT, 'original', 'SPYVSPY1.TAP')
# the player's keys: up, down, left, right, fire, as row and bit
KEYS = [{'u': (0xFB, 1), 'd': (0xFD, 2), 'l': (0xFE, 4), 'r': (0xFE, 8), 'f': (0xF7, 1)},
        {'u': (0xDF, 2), 'd': (0xBF, 2), 'l': (0x7F, 8), 'r': (0x7F, 4), 'f': (0xEF, 1)}]


def play(seed, turns, players, fire):
    """Keys that somebody could press: walks of some length, with fire now and then."""
    r = random.Random(seed)
    lines = []
    for n in range(players):
        t, down = 1, set()
        while t < turns:
            new = set(r.choice(['u', 'd', 'l', 'r', 'l', 'r', 'ul', 'ur', 'dl', 'dr', '']))
            if r.random() < fire:
                new.add('f')
            rows = {}
            for k in 'udlrf':
                row, bit = KEYS[n][k]
                rows[row] = rows.get(row, 0xFF) & (~bit if k in new else 0xFF)
            for row, mask in rows.items():
                lines.append((t, f'key {t} {row} {mask}'))
            down = new
            t += r.choice([2, 4, 6, 10, 16, 30, 50])
    return [x for _, x in sorted(lines, key=lambda x: x[0])]


def deal(seed, turns, *what):
    """Puts something in the state now and then: `what` has (address, values)."""
    r = random.Random(seed)
    return [f'poke {t} {a} {r.choice(v)}' for t in range(40, turns, 90) for a, v in [r.choice(what)]]


W, B = 0x86EE, 0x8779       # the records of the white and the black spy
HELD = [0, 1, 2, 3, 4, 5, 6, 7, 10, 0xFF]
IN_CASE = [f'poke 2 {a} 1' for a in range(0x87FE, 0x8802)]


def doors(turns):
    """All doors open, again and again."""
    return [f'open {t}' for t in range(3, turns, 200)]


def hurt(turns):
    """The black spy has had many blows, and flees."""
    return [f'poke {t} {B + 26} 6' for t in range(70, turns, 60)]


def often(turns, step, *what):
    """The same bytes, again and again."""
    return [f'poke {t} {a} {v}' for t in range(50, turns, step) for a, v in what]


def at_doors(seed, turns):
    """The spies stand below the doors of the back wall and the ladders, or above a hole."""
    r = random.Random(seed)
    lines = []
    for t in range(50, turns, 30):
        for s in (W, B):
            lines += [f'poke {t} {s + 28} {r.choice([0xF6, 2, 8])}', f'poke {t} {s + 29} {r.choice([2, 4, 16, 20])}',
                      f'key {t + 1} {0xFB if s == W else 0xDF} {r.choice([0xFD, 0xFF])}']
    return lines


def climbs(turns):
    """One spy is below an open hole and the other above it, at the same place: they get in each other's way."""
    lines = []
    for t in range(50, turns, 40):
        lines += [f'poke {t} {s + a} {v}' for s, up in ((W, 1), (B, 0)) for a, v in ((28, 2), (29, 4 if up else 16), (10, 0), (19, 0))]
        lines += [f'key {t + 1} 251 253', f'key {t + 1} 223 253', f'key {t + 1} 253 255', f'key {t + 1} 191 255', f'key {t + 1} 247 255', f'key {t + 1} 239 255']
    return lines


def guarded(level, turns):
    """The white spy goes to the door of the airport without what he needs."""
    airport, rooms = level
    x = rooms[41 * airport + 9]
    return [f'poke {t} {a} {v}' for t in range(50, turns, 150) for a, v in ((W + 41, airport), (B + 41, (airport + 1) % 6), (0x8804, 0xFF), (0x8805, 0xFF), (W + 12, 0),
            (B + 12, 1), (W + 39, 0x2C), (B + 39, 0x8C), (0xE200 + 41 * airport + 8, airport | 128), (W + 28, x), (W + 29, 6), (W + 13, 0), (W + 21, 0), (W + 67, 0x80),
            (W + 9, 1))] + [f'key {t + 3} 247 254\nkey {t + 5} 247 255\nkey {t + 7} 251 253' for t in range(50, turns, 150)]


def one_ladder(level, turns):
    """The white spy goes up a ladder, and the black one down the same."""
    _, rooms = level
    low = next(r for r in range(36) if rooms[41 * r + 16] != 255 and rooms[41 * r + 17] and rooms[41 * r + 16] & 127 < 36)
    high, x = rooms[41 * low + 16] & 127, rooms[41 * low + 17]
    lines = []
    for n, t in enumerate(range(50, turns, 150)):
        lines += [f'poke {t} {a} {v}' for a, v in ((W + 41, low), (B + 41, high), (0x8804, 0xFF), (0x8805, 0xFF), (W + 12, 0), (B + 12, 1), (W + 39, 0x2C), (B + 39, 0x8C),
                  (0xE200 + 41 * low + 16, high | 128), (0xE200 + 41 * high + 20, low | 128), (W + 28, x), (B + 28, x), (W + 29, 4), (B + 29, 4), (W + 10, 0), (B + 10, 0),
                  (W + 19, 0), (B + 19, 0), (W + 9, 1), (B + 9, 1), (W + 13, 0), (B + 13, 0))]
        lines += [f'key {t + 3} 247 254\nkey {t + 3} 239 254\nkey {t + 5} 247 255\nkey {t + 5} 239 255', f'key {t + 7 + n % 5 * 6} 251 253', f'key {t + 7} 223 253']
    return lines


# name: players, level, IQ, hide, seed, turns, fire, other lines
CASES = {
    'one': (1, 1, 1, 1, 0xABCD, 6000, .3, []),
    'two': (2, 1, 1, 1, 0x1234, 6000, .4, []),
    'idle': (1, 2, 5, 1, 0x5555, 8000, 0, []),
    'level3': (1, 3, 3, 0, 0x7777, 8000, .3, []),
    'level4': (2, 4, 1, 0, 0x4242, 8000, .5, []),
    'level5': (1, 5, 5, 1, 0x9876, 8000, .3, []),
    'level6': (1, 6, 2, 1, 0x2468, 8000, .35, []),
    'level7': (1, 7, 4, 0, 0x1357, 8000, .4, []),
    'level8': (1, 8, 5, 1, 0xBEEF, 9000, .3, []),
    'smart': (1, 1, 5, 1, 0x0F0F, 9000, .5, []),
    'late': (1, 1, 5, 1, 0x3141, 5000, .3, [f'poke 300 {0x8726} 0', f'poke 900 {0x87B1} 0']),
    'hands1': (2, 1, 1, 0, 0x1111, 5000, .5, deal(1, 5000, (W + 61, HELD), (B + 61, HELD))),
    'hands4': (2, 4, 1, 0, 0x2222, 5000, .5, deal(2, 5000, (W + 61, HELD), (B + 61, HELD))),
    'robot4': (1, 4, 3, 0, 0x3333, 5000, .4, deal(3, 5000, (W + 61, HELD), (B + 61, HELD)) + doors(5000)),
    'robot6': (1, 6, 1, 0, 0x4444, 5000, .4, deal(4, 5000, (W + 61, HELD), (B + 61, HELD), (B + 26, [5, 6, 7])) + doors(5000)),
    'flee1': (1, 1, 1, 0, 0x5151, 4000, .6, doors(4000) + hurt(4000)),
    'flee2': (1, 1, 2, 0, 0x5252, 4000, .6, doors(4000) + hurt(4000)),
    'flee4': (1, 1, 4, 0, 0x5353, 4000, .6, doors(4000) + hurt(4000)),
    'bomb': (2, 1, 1, 0, 0x6161, 4000, .3, deal(6, 4000, (W + 6, [5, 40]), (B + 6, [5, 40]), (W + 65, [0, 1, 2]), (B + 65, [0, 1, 2]))),
    'credit': (2, 5, 1, 0, 0x7171, 3000, .2, deal(7, 3000, (W + 57, [20, 60, 0x94]), (B + 57, [90, 0x85]), (W + 56, [0x01, 0x59, 0x09]))),
    'poor': (2, 1, 1, 0, 0x7272, 4000, .6, deal(8, 4000, (W + 2, [0x99, 0]), (B + 2, [0x99, 0]), (W + 0, [0, 0x80]), (B + 0, [0, 0x80]), (W + 1, [0x90, 5]))),
    'spent': (2, 1, 1, 0, 0x7373, 3000, .6, [f'poke {t} {a} 40' for t in (5, 1500) for a in (W + 22, B + 22)]),
    'ladder5': (2, 5, 1, 0, 0x8181, 5000, .3, doors(5000)),
    'ladder8': (2, 8, 1, 0, 0x8282, 5000, .3, doors(5000)),
    'guard': (2, 1, 1, 0, 0x9191, 5000, .4, doors(5000)),
    'found': (1, 3, 5, 1, 0xA1A1, 5000, .4, IN_CASE + deal(9, 5000, (W + 61, [10, 0xFF]), (B + 61, [0xFF]))),
    'found2': (1, 2, 4, 1, 0xA2A2, 5000, .4, deal(10, 5000, (W + 61, [10, 11, 12, 0xFF]), (B + 61, [10, 11, 12, 0xFF]), (0x87FE, [1, 0xFF]), (0x8800, [1]))),
    'win': (2, 1, 1, 0, 0xC0DE, 4000, .1, IN_CASE + doors(4000) + [f'poke {t} {W + 61} 10' for t in range(3, 4000, 20)]),
    'menu': (2, 1, 1, 0, 0xB1B1, 3000, .3, often(3000, 60, (W + 67, 0x80), (B + 67, 0x80))),
    'menu2': (2, 6, 1, 0, 0xB2B2, 3000, .5, often(3000, 40, (W + 67, 0x80), (B + 67, 0x80))),
    'full': (2, 1, 1, 0, 0xB3B3, 2000, .4, often(2000, 60, (W + 67, 0x80), (B + 67, 0x80), (W + 22, 40), (B + 22, 40))),
    'doors1': (2, 1, 1, 0, 0xB4B4, 3000, .2, at_doors(1, 3000) + doors(3000)),
    'doors5': (2, 5, 1, 0, 0xB5B5, 3000, .2, at_doors(2, 3000) + doors(3000)),
    'doors8': (2, 8, 1, 0, 0xB6B6, 3000, .2, at_doors(3, 3000) + doors(3000)),
    'robot8': (1, 8, 2, 0, 0xB7B7, 3000, .4, at_doors(4, 3000) + doors(3000)),
    'climb5': (2, 5, 1, 0, 0xB8B8, 3000, .1, climbs(3000) + doors(3000)),
    'climb7': (2, 7, 1, 0, 0xB9B9, 3000, .1, climbs(3000) + doors(3000)),
    'guard1': (2, 1, 1, 0, 0xBABA, 3000, .1, climbs(3000) + doors(3000)),
    'guard2': (2, 1, 1, 0, 0xBCBC, 3000, .1, at_doors(7, 3000) + [f'open {t}' for t in range(3, 3000, 12)]),
    'airport': (2, 1, 1, 0, 0xC1C1, 1500, 0, guarded),
    'ladder': (2, 5, 1, 0, 0xC2C2, 3000, 0, one_ladder),
    'ladder7': (2, 7, 1, 0, 0xC3C3, 3000, 0, one_ladder),
    'fight': (2, 1, 1, 1, 0x2718, 6000, .7, [f'poke {t} {a} 1' for t in range(200, 6000, 400) for a in (0x8717, 0x87A2)]),
}


def run(name, keep):
    players, level, iq, hide, seed, turns, fire, more = CASES[name]
    base = os.path.join(OUT, name)
    env = dict(os.environ, SPY_PLAYERS=str(players), SPY_LEVEL=str(level), SPY_IQ=str(iq), SPY_HIDE=str(hide), SPY_SEED=str(seed), SPY_FRAMES='3')
    if callable(more):                  # it needs the level that the original makes: from a log of one turn
        open(base + '.lst', 'w').close()
        subprocess.run([os.path.join(HERE, 'original.sh'), base + '.lst', base + '.log', '1'], env=env, capture_output=True)
        log = open(base + '.log', 'rb').read()
        more = more((log[4 + 0x87FA - 0x86E3], log[4 + 0x1200:]), turns)
        keep = False
    with open(base + '.lst', 'w') as f:
        f.write('\n'.join((play(seed, turns, players, fire) if fire or players == 1 else []) + more) + '\n')
    if not (keep and os.path.exists(base + '.log')):
        done = subprocess.run([os.path.join(HERE, 'original.sh'), base + '.lst', base + '.log', str(turns)], env=env, capture_output=True, text=True)
        if done.stdout.strip() or done.returncode > 1:
            return name, False, 'the original: ' + done.stdout + done.stderr
    r = subprocess.run([os.path.join(OUT, 'host'), TAPE, base + '.log', base + '.lst', str(players), str(level), str(iq), str(hide), str(seed), '3'],
                       env=dict(os.environ, LLVM_PROFILE_FILE=base + '.profraw', SPY_TIMES=base + '.times'), capture_output=True, text=True)
    return name, r.returncode == 0, r.stdout.strip() or f'exit {r.returncode}'


def main():
    keep, cover = '-k' in sys.argv, '-c' in sys.argv
    names = [a for a in sys.argv[1:] if a[0] != '-'] or list(CASES)
    os.makedirs(OUT, exist_ok=True)
    src = [os.path.join(ROOT, 'src', 'rules', f + '.c') for f in ('state', 'common', 'level', 'clock', 'rules', 'airport')] + [os.path.join(ROOT, 'src', 'mind', 'mind.c')]
    subprocess.run([os.environ.get('CC', 'cc'), '-O1', '-g', '-Wall', '-Wextra', '-DHOST'] + (['-fprofile-instr-generate', '-fcoverage-mapping'] if cover else []) + ['-I' + os.path.join(ROOT, 'src'), '-o', os.path.join(OUT, 'host'),
                    os.path.join(HERE, 'host.c')] + src, check=True)
    good = True
    with ThreadPoolExecutor(6) as pool:
        for name, ok, text in pool.map(lambda n: run(n, keep), names):
            print(f'{name}: {text}')
            good &= ok
    if cover:
        raw = [os.path.join(OUT, n + '.profraw') for n in names]
        data = os.path.join(OUT, 'rules.profdata')
        subprocess.run(['xcrun', 'llvm-profdata', 'merge', '-o', data] + raw, check=True)
        text = subprocess.run(['xcrun', 'llvm-cov', 'show', os.path.join(OUT, 'host'), '-instr-profile=' + data] + src, capture_output=True, text=True).stdout
        for line in text.splitlines():
            part = line.split('|')
            if len(part) > 2 and part[1].strip() == '0' and part[2].strip() not in ('}', '{', ''):
                print(line)
            elif line.endswith('.c:'):
                print(line)
    sys.exit(not good)


if __name__ == '__main__':
    main()
