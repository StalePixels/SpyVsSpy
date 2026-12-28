#!/usr/bin/env python3
"""Fits the time of a turn to the logs that rules.py left: the numbers T_* of src/main.c. Needs numpy.

usage: time.py [NAME ...]
"""
import os
import sys
import warnings
import numpy as np

warnings.filterwarnings('ignore', category=RuntimeWarning)
HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, '..', '..', 'build', 'test')
tape = open(os.path.join(HERE, '..', '..', 'original', 'SPYVSPY1.TAP'), 'rb').read()


def at(a):
    return tape[a - 0x5DC0 + 7414]


def frame(n):
    p = at(0x8420 + 2 * n) | at(0x8421 + 2 * n) << 8
    return sum(at(p + 4 + 2 * i) + 1 for i in range(at(p + 1)))


rows, times = [], []
for name in sys.argv[1:] or [f[:-6] for f in os.listdir(OUT) if f.endswith('.times')]:
    for line in open(os.path.join(OUT, name + '.times')):
        t, wait, room, wipe, maps, effects, trails, shared, front, mine, his, robot, gone, menu, fate = map(int, line.split())
        if maps or t > 2000000:       # the airport
            continue
        drawn = not (gone or menu or (fate & 128 and fate & 7 != 1))
        me = drawn and not (shared and front)
        both = me and shared
        rows.append([1, wait, room // 10, room % 10, wipe, effects, robot, me, me and frame(mine), both, both and frame(his)])
        times.append(t)
A, b = np.array(rows, float), np.array(times, float)
x, *_ = np.linalg.lstsq(A, b, rcond=None)
for n, v in zip('turn wait room thing wipe effect robot me me_rows both his_rows'.split(), x):
    print(f'{n:9} {v:9.0f}')
e = np.abs(A @ x - b)
print(f'{len(b)} turns, mean {b.mean():.0f}, error: mean {e.mean():.0f}, half below {np.median(e):.0f}, 95 % below {np.percentile(e, 95):.0f}')
for q in np.argsort(-e)[:5]:
    print(rows[q], times[q])
