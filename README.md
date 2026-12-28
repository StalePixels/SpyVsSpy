# Spy vs Spy Enhancer

An enhancer for the ZX Spectrum Next of the Spectrum game Spy vs Spy, which was written under licence from First Star Software. It plays your own copy of the tape with 256-colour rooms, hardware sprites and movement on every frame. The rules, the computer player and the pace are those of the original. Its start-up is that of [SPO/OGE](https://github.com/StalePixels/SPOOGE).

<img src="docs/screenshots/airport.png" width="256" height="192" alt="The white spy walks to the plane"> <img src="docs/screenshots/fight.png" width="256" height="192" alt="Both spies fight in one room"> <img src="docs/screenshots/trap.png" width="256" height="192" alt="A bomb goes off in the room of the white spy">

Two spies search an embassy for the same secrets. Each has a view of his own, and a box of traps for the other.

## Get the game

The game is on SPUN, the Next's package manager: [Spy vs Spy Enhancer](https://spun.nextbestnetwork.com/catalogue/7m9gvy). On a Next with SPUN:

```
.spun get 7m9gvy
```

Or download the [zip](https://spun.nextbestnetwork.com/catalogue/7m9gvy/download) and copy its files to a folder on the SD card. The game's page is [www.stalepixels.com/dev/spooge/spy_vs_spy](https://www.stalepixels.com/dev/spooge/spy_vs_spy/).

## Start it

Open `SpyVsSpy.nex` in the NextZXOS Browser. The first run downloads the original tape through the Next's WiFi and saves it as `SPYVSPY1.TAP`, beside the NEX. Later runs need no network. You can also put the file there yourself. It must be 48950 bytes with CRC32 `352CE49D`. The program checks it at each start, and never writes over a file that is on the card.

## Play

In the menu, 6 and 7 go to another line, 5 and 8 change it, and Y starts. After half a minute, the computer plays by itself. "Redefine play options" gives you other keys.

| | White spy | Black spy |
|---|---|---|
| up, down | Q, S | O, K |
| left, right | X, C | N, M |
| fire | 1 | 0 |

T stops the game and starts it again, U switches the sound off and on, and R with T ends the game.

1. Find the briefcase, and then the passport, the money, the key and the plans. They are in the furniture. Fire opens a door, or searches what is in front of you. Without the briefcase you can carry only one thing.
2. Press fire twice with no direction for the trapulator. Choose with the directions, and press fire. A bomb or a spring goes in furniture, a bucket over a door. The gun goes to a door too, but tie its string to some furniture first. The clock is a bomb for the whole room, and the last picture is the map.
3. A trap does nothing to a spy who holds the cure for it. Some furniture has one.
4. In the same room you can fight. Hold fire, and move the club up, down, left and right.
5. When you have the briefcase and all four secrets, leave through the door with the plane on it before your time is up.

## Build

You need git, GNU make, Python 3.9 or later, and Docker with `z88dk/z88dk:latest`.

```
git submodule update --init
make            build/debug/SpyVsSpy.nex
make release    build/release/SpyVsSpy.nex
```

The build does not need the tape. The tools that make the pictures do, in `original/`, and they need Pillow.

`game.cfg` has the settings of the start-up. [docs/map.md](docs/map.md) describes the original, and [AGENTS.md](AGENTS.md) this program.

## Licence

The framework in the program, Git Init to Games Hit, is Copyright (c) 2026 Xalior/Stale Pixels, under the [MIT licence](https://github.com/StalePixels/gitinit2gameshit/blob/main/LICENSE).
