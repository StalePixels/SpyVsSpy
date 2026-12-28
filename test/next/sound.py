#!/usr/bin/env python3
"""Each sound of the program beside the original's: how long it is, and how often the speaker changes.

SPY_HARNESS is the folder of pinesy-harness, SPY_ROMS that of MAME's ROM sets, SPY_BUILD release (the default) or debug.
"""
import os
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
OUT = os.path.join(ROOT, 'build', 'test')
BUILD = os.environ.get('SPY_BUILD', 'release')
TAPE = os.path.join(ROOT, 'original', 'SPYVSPY1.TAP')
PINESY = os.environ.get('PINESY', '/Applications/Pinesy.app/Contents/MacOS/Pinesy')
LUA = os.path.join(HERE, 'sound.lua')


def original(path):
    with tempfile.TemporaryDirectory(dir=OUT) as w:
        subprocess.run(['timeout', '-k', '5', '60', PINESY, '--', 'spectrum', '-rompath', os.environ['SPY_ROMS'], '-video', 'none', '-sound', 'none',
                        '-nothrottle', '-skip_gameinfo', '-noplugins', '-autoboot_script', LUA, '-autoboot_delay', '0', '-cfg_directory', w,
                        '-nvram_directory', w, '-snapshot_directory', w],
                       env=dict(os.environ, SPY_OUT=path, SPY_TAP=TAPE, SDL_VIDEODRIVER='dummy'), capture_output=True)


def ours(path):
    scn = os.path.join(OUT, 'sound.scn')
    with open(scn, 'w') as f:
        f.write(f'put {ROOT}/build/{BUILD}/SpyVsSpy.nex /spy/spy.nex\nput {TAPE} /spy/SPYVSPY1.TAP\nautostart .cd "/spy"\n'
                'autostart .nexload spy.nex\nno-network\nmame -nothrottle\nseconds 40\ntimeout 60\n')
    subprocess.run([sys.executable, os.path.join(os.environ['SPY_HARNESS'], 'run.py'), scn], capture_output=True,
                   env=dict(os.environ, PINESY_HARNESS_PROBE=LUA, SPY_OUT=path, SPY_MAP=f'{ROOT}/build/{BUILD}/tmp/SpyVsSpy.map'))


def main():
    os.makedirs(OUT, exist_ok=True)
    a, b = os.path.join(OUT, 'sound-original.txt'), os.path.join(OUT, 'sound-ours.txt')
    original(a)
    ours(b)
    first = [[int(x) for x in l.split()[1:]] for l in open(a)]
    second = [bytes.fromhex(l.split()[1]) for l in open(b)]
    good = True
    for n in range(1, 10):
        f = [x for x in first[50 * n:50 * n + 45]]
        s = [x for x in second[50 * n:50 * n + 45]]
        used = [x for x in f if x]
        loud = [x for x in s if max(x) > 0x80]
        # the end of the last change in a frame, in lines, and the mean number of changes
        end = max((max(x) - min(x)) / 224 for x in used) if used else 0
        our_end = max(max(i for i, v in enumerate(x) if v > 0x80) - min(i for i, v in enumerate(x) if v > 0x80) for x in loud) if loud else 0
        changes = sum(map(len, used)) / max(1, len(used))
        ok = abs(len(used) - len(loud)) <= 1 and abs(end - our_end) < max(12, .15 * end)
        good &= ok
        print(f'{n}: original {len(used)} frames, {end:.0f} lines, {changes:.0f} changes; ours {len(loud)} frames, {our_end} lines{"" if ok else "  DIFFERENT"}')
    sys.exit(not good)


if __name__ == '__main__':
    main()
