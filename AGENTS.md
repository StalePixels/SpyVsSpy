# SpyVsSpy

A NEX program for the ZX Spectrum Next, written in C for z88dk with zsdcc. It uses
the framework at `lib/gitinit2gameshit` (the `sp_` functions).

## Where to read

- The framework's `README.md`, then `docs/tools.md` and `docs/getting-started.md`.
- One doc per library folder in the framework's `docs/`. Read a folder's doc
  before you call its functions: it gives each function's arguments, the MMU
  slots and registers it changes, the library functions it calls, and where it
  may be linked.

## How this project is built

- `Makefile` is the hand-written build. It includes `banks.mk`.
- `banks.mk` belongs to `sp.py`. Do not edit it; run `sp.py` to change it.
- `src/main.lst` lists the files compiled into main memory. Each bank has
  `src/<bank>/<bank>.lst`. Paths in a `.lst` are relative to the `.lst`.
  A line `@path.lst` takes in another list; `sp.py lib add` writes one for a
  library function with a list of its own (the framework's docs/tools.md).
- `make` builds `build/debug/SpyVsSpy.nex`. `make release` builds `build/release/SpyVsSpy.nex`,
  with zsdcc's slower, deeper register allocator search. Each type builds only
  what changed in its own folder: change type without `make clean`.

## Use sp.py, not hand edits

`sp.py` is `lib/gitinit2gameshit/tools/sp.py`. Run it from this directory.

- `sp.py bank add NAME NUMBER` makes a 16K bank and adds it to `banks.mk`.
  `sp.py bank add NAME PAGE --page` makes an 8K page instead.
- `sp.py bank list` shows main memory and the banks, with their files.
- `sp.py lib add FUNCTION BANK` adds a library function, and every library
  function it calls, to a list. `BANK` is a bank name, a bank number, a page
  name, or `main`. Read its warnings: they quote the doc rules about where the
  function may be linked.
- `sp.py core set VERSION` states the core version the project requires, for
  example 3.03.03. A framework folder that needs a newer core stops the build.
- `sp.py check` compiles every framework file.
- `sp.py size` lists the bytes that each bank and page uses and has free, after
  a build. With a bank or page name, or `main`, it lists what is in it.
- `sp.py trk compile SONG.spm --out FILE` compiles a song for the music player,
  the framework's `tracker` folder (`docs/tracker.md`).

Your own `.c` files go in the `.lst` of the bank, or of main memory, where they
belong. Code in a bank runs at 0xC000; call it from main memory with `sp_far16`
or `sp_far16_ptr`. Code in a page runs at 0xC000 too; call it with `sp_far8` or
`sp_far8_ptr` (see the framework's `docs/mem.md`).

## The original game

The program reads its graphics and data from the original files on the SD card.

**Nothing of the original goes into git, the NEX or a release zip**: no code, no
data, no picture made from it. `.gitignore` covers the original files and the
finished PNGs. Masks and palettes are tracked.

- `game.cfg` has the original files, their size and CRC32, the server, the
  start-up screen's text and colours, and the place of the loading screen.
  `tools/config.py` checks it and writes `src/config.h`.
- A `.z80` file is unpacked to RAM at start-up, from its `page` in `game.cfg` on.
  A place in it is a place in the unpacked memory, in every table, tool and call.
  `tools/originals.py` gives the tools those bytes.
- `src/spooge.h` has the memory plan, the results and the start-up.
- `src/disk/disk.h` is the interface for the game: load a group of pictures and
  its data, load a palette, find a picture, read any bytes of an original file.
- `gfx/pictures.json` has the tables of the pictures and the data.
  `tools/pack.py` writes `src/disk/pics.h` and `src/disk/regions.h` from it.
  `gfx/README.md` describes the tables, the masks and `tools/masks.py`.
- `gfx/own/` has data of our own, for `own_load`. `make` writes the numbers of its files in
  `src/disk/own.h`.
- `spooge.py lib add` of SPO/OGE adds library functions: the original's memory, `own_load`,
  file calls without the ROM, the original's time, a menu before the game and a text reader. SPO/OGE's `docs/library.md` describes
  them, and the tools `dis.py`, `z80.h` and `leaks.py`.
- `spooge.mk` has the build rules for all of these. The `Makefile` includes it.

Do not edit `src/config.h`, `src/disk/pics.h`, `src/disk/regions.h` or `src/disk/own.h`:
`make` writes them. A change to the tables can change the numbers in them.

The pages `boot` (40) and `disk` (41) run at 0xC000. Main memory calls them with
`sp_far8` and `sp_far8_ptr`, and a request or a file name for them is in main
memory. The start-up runs with interrupts off. `src/boot/net.lst` has the
network functions, and `make` leaves it out when no file has an `nbn_path`.

RAM from page 48 up is the game's. `gfx/pictures.json` gives out the pages that
the original's data and pictures use, and `game.cfg` those of a `.z80`.
`src/spooge.h` has the ones below.

## How the game works

| Path | What it is | Where |
|---|---|---|
| `src/main.c` | start, time, keys, what the rules ask for | main memory |
| `src/sound.c` | the original's beeper on the DAC, and the copper's list | main memory |
| `src/rules/common.c`, `clock.c`, `state.c` | the state, the cells of a room, the score, the clocks | main memory |
| `src/rules/level.c`, `rules.c`, `airport.c` | a new level, the turn of a spy, the end of a game | bank 16 |
| `src/mind/mind.c` | the computer player | bank 17 |
| `src/view/view.c` | the spies, the effects and the plane as sprites | bank 19 |
| `src/view/room.c` | the two views on Layer 2, the string of the gun, the map | bank 19 |
| `src/view/state.c` | what the view keeps outside its bank | main memory |
| `src/view/panel.c`, `text.c`, `menu.c` | clocks, lamps and what a spy holds; letters; the menu | bank 19 |

`src/game.h` has the plan of the pages, and `src/rules/rules.h` the state. `docs/map.md` describes the original.

### Memory

During play, MMU2 and MMU3 hold 0x6000 to 0x9FFF of the original, so `O8(address)` reads its tables. An address outside that range gives wrong bytes: `main` copies the few tables from there. MMU0 and MMU1 are windows. No ROM is mapped and no file can be read. The interrupt puts MMU1 back.

The gap between the two blocks of the tape, 0x5C00 to 0x5DBF, has a piece in `gfx/pictures.json` only to fill it.

### Rules

- `src/rules/` and `src/mind/` change the state and never draw. What must be seen, they ask for with the functions at the end of `rules.h`. They have no hardware in them and compile for the computer too (`-DHOST`).
- `spy_t` and `room_t` have the bytes of the original in its order. `test/rules/host.c` has the places of `game_t`. Change them together.
- `WORKAROUND(z88dk ...)` marks code that has its shape because of a fault of the compiler. `array-same-index-one-read` shows when two arrays are read at the same index: compare the compiled rules with `test/next/turns.py` after a change.
- A comment with `Fault` marks a mistake of the original that is here on purpose.
- The order of the calls of `chance()` is part of the rules.
- `flips` is there only for one of these faults.
- After a change, run the scenarios of `test/rules/rules.py` that reach it.

### Time

A turn lasts as long as it did in the original. `src/main.c` adds up what the turn has drawn (`T_*`, `work`), and the game waits until the original would have had that much time: 69888 T-states in each fiftieth of a second, less its interrupt, less the time that its sounds take (`sound_lost`). At 60 Hz, one frame in six does not count.

`cycle` is the number of frames until the same spy has his next turn. `show_spy` gives each spy a way for that time, so he moves in each frame.

### Picture

A room is made on the canvas, in RAM: one of four rooms from `gfx/scene/scene.bin`, then the doors and the furniture. Then it goes to Layer 2. The string is on Layer 2 only, and the canvas has what was behind it. The room's colour in its record, which the original never shows, chooses the walls and one of the eight palettes in `src/view/theme.h`. The lower view has 16 palette entries of its own, so its rooms are in RAM a second time.

A spy is a picture of 32 x 32 dots in four sprites. `actor_make` puts it together from its parts when the picture changes, or when a door, the floor or the view cuts it at another place. `view_send` runs at the start of the vertical blank and sends all the sprites.

`tools/art/all.sh` paints everything and makes the masks. `tools/art/palette.py` has the colours. The rooms and the airport are drawn from nothing by `tools/art/scene.py`, so `gfx/scene/scene.bin` is in git.

### Sound

The interrupt decides what the original's speaker does in the next frame and makes a level for each video line. The copper writes one to the DAC on each line.

### Release

`make release` has a lower limit for the register search than the framework's default, because the banks take very long to compile with it.

The game needs 1 MB: it uses the pages up to 88.
