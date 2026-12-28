# Tests

The original runs in MAME's 48K Spectrum, and this game in its Next. The tape must be in `original/`.

| Variable | |
|---|---|
| `SPY_ROMS` | the folder of MAME's ROM sets, with `spectrum` |
| `SPY_HARNESS` | the folder of pinesy-harness |
| `SPY_BUILD` | `release` or `debug`: the NEX to test. `release` is the default |
| `PINESY` | the emulator |

`PINESY_HARNESS_IMAGES` and `PINESY_HARNESS_RUNS` say where the harness puts its card images and its results.

- `rules/rules.py [-k] [-c] [NAME ...]` compares `src/rules` and `src/mind`, compiled for this computer, with the original. After each turn, every byte of the state must be the same. A scenario has a level, keys by chance, and changes of memory. `-k` uses the logs that are there. `-c` lists the lines that no scenario reached. Name only the scenarios that you need: each takes some seconds, and a log has 40 MB.
- `rules/time.py [NAME ...]` fits the time of a turn to these logs: the numbers `T_*` in `src/main.c`. It needs numpy.
- `next/turns.py [NAME ...]` plays the NEX with keys by chance, does each turn again on this computer, and compares the two. It also shows how long the program works for a picture. A frame at 50 Hz is 20 ms.
  `SPY_PROBE` with the full path of `next/profile.lua` also writes where the time goes in slow pictures, to `build/test/next-NAME.log.prof`.
- `next/sound.py` compares the length of each sound with the original's.
- `next/stage.sh NAME "STEPS" SECONDS TIME ...` sets up a scene and saves pictures of it. `next/stage.lua` lists the steps. This one shows a spy who leaves by plane:

  ```
  test/next/stage.sh plane "13.5 poke setup 0 2;14 down y;14.2 up y;16 airport 0;16 lay 0;16.1 down 1;16.4 up 1;16.5 airport 0;16.5 down q;18 up q" 34 17 21 25 29
  ```
