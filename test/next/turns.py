#!/usr/bin/env python3
"""The rules as the Next runs them, beside the same rules on this computer, and the work for each picture.

usage: turns.py [NAME ...]

SPY_HARNESS is the folder of pinesy-harness, SPY_BUILD the build to test: release (the default) or debug.
"""
import os
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
OUT = os.path.join(ROOT, 'build', 'test')
BUILD = os.environ.get('SPY_BUILD', 'release')
TAPE = os.path.join(ROOT, 'original', 'SPYVSPY1.TAP')
# players, level, IQ, hide, seed, and what is put in the state
CASES = {'one': ('1 1 1 1 11', ''), 'two': ('2 2 1 0 12', ''), 'three': ('1 3 5 1 13', ''), 'four': ('2 4 1 0 14', ''),
         'six': ('1 6 3 0 16', ''), 'eight': ('1 8 5 1 18', '')}


def run(name):
    base = os.path.join(OUT, 'next-' + name)
    setup, pokes = CASES[name]
    with open(base + '.scn', 'w') as f:
        f.write(f'put {ROOT}/build/{BUILD}/SpyVsSpy.nex /spy/spy.nex\nput {TAPE} /spy/SPYVSPY1.TAP\nautostart .cd "/spy"\n'
                'autostart .nexload spy.nex\nno-network\nmame -nothrottle\nkey 14 y\nseconds 75\ntimeout 90\n')
    where = dict(l.split() for l in subprocess.run([os.path.join(OUT, 'replay')], capture_output=True, text=True).stdout.splitlines())
    env = dict(os.environ, PINESY_HARNESS_PROBE=os.environ.get('SPY_PROBE', os.path.join(HERE, 'turns.lua')), SPY_HERE=HERE, SPY_MAP=f'{ROOT}/build/{BUILD}/tmp/SpyVsSpy.map',
               SPY_OUT=base + '.log', SPY_SETUP=setup, SPY_POKES=pokes, SPY_G=where['size'], SPY_SEED_AT=where['seed'],
               SPY_OTHER_AT=where['other'])
    done = subprocess.run([sys.executable, os.path.join(os.environ['SPY_HARNESS'], 'run.py'), base + '.scn'], env=env, capture_output=True, text=True)
    r = subprocess.run([os.path.join(OUT, 'replay'), TAPE, base + '.log'], capture_output=True, text=True)
    t = sorted(float(l.split()[1]) for l in open(base + '.log.times'))
    return name, r.returncode == 0, r.stdout.strip() or done.stdout[-300:], t


def main():
    names = sys.argv[1:] or list(CASES)
    os.makedirs(OUT, exist_ok=True)
    src = [os.path.join(ROOT, 'src', p + '.c') for p in ('rules/state', 'rules/common', 'rules/level', 'rules/clock', 'rules/rules', 'rules/airport', 'mind/mind')]
    subprocess.run(['cc', '-O1', '-Wall', '-Wextra', '-DHOST', '-fpack-struct=1', '-I' + os.path.join(ROOT, 'src'), '-o', os.path.join(OUT, 'replay'),
                    os.path.join(HERE, 'replay.c')] + src, check=True)
    good = True
    with ThreadPoolExecutor(4) as pool:
        for name, ok, text, t in pool.map(run, names):
            print(f'{name}: {text}')
            if t:
                print(f'    {len(t)} pictures; work in ms: mean {sum(t) / len(t):.1f}, 99 % {t[int(.99 * len(t))]:.1f}, most {t[-1]:.1f}, over 20 ms: {sum(x > 20 for x in t)}')
            good &= ok
    sys.exit(not good)


if __name__ == '__main__':
    main()
