# The original

`SPYVSPY1.TAP`, 48950 bytes, CRC32 352CE49D. `tools/map/map.json` has the place of every item, `tools/map/check.py` decodes them all into `build/map/items/`, and `tools/map/items.py` writes the table. This page says how the game works.

## The tape

| Offset | Length | What | In memory |
|---|---|---|---|
| 24 | 67 | the BASIC program, which calls the loader | |
| 116 | 80 | the loader | 0xB000, then the second part to 0x5CCB |
| 221 | 7168 | the loading screen, then the letters | 0x4000 to 0x5BFF |
| 7414 | 41535 | the game | 0x5DC0 to 0xFFFE |

Nothing is packed, moved or protected. The offset of an address is 7414 + address - 0x5DC0. The game starts at 0xA500.

These bytes are in no item, and no code uses them:

| Address | What |
|---|---|
| 0x6705, 87 bytes | a picture of the guard that is not shown |
| 0x675C to 0x6C59 | other memory of the authors |
| 0x70BA, 132 bytes | two pictures of the angel that are not shown |
| 0x7B22, 0x7D5C | walls of two more rooms, and pointers to them |
| 0x81F0, 0x8BCF, 0x8EFE, 0xDB5C | the ends of tables |
| 0x8764, 0x87EF, 0x892C | the authors' source text, where the variables are |
| 0x8A14, 0xD44E, 0xE101 to 0xE427, 0xF800 to 0xFB2B, 0xFDDC to 0xFFFE | zeros: variables and buffers |
| 0xE428 to 0xF7FF | the authors' assembler |

The tape has rubbish in the variables. The game sets each one before it reads it, with one exception: the records of the rooms are at 0xE200, and the place of furniture that a room does not have keeps what was there.

## Pictures

A picture has two bits for each pixel, and a pixel is two dots wide: 00 is clear, 01 light, 10 grey, 11 dark. Rows go from the top, with no gaps.

| Table | What |
|---|---|
| 0x7E5E | pointers to 52 pictures of rooms: doors 0 to 11, furniture, effects, and 48 to 51 the door of the airport and the guard |
| 0x7EC6, 0x7EFA | their widths in bytes, their heights less 1 |
| 0x7F2E, 0x7F62 | where they go: x in units of 2 dots, y |
| 0x84AA, 0x852E | the 66 parts of the spies: pointers; width (bits 2 to 7, less 1) and height less 1 |
| 0x8420 | the 69 pictures of a spy |
| 0x85B2 | which way each part looks: 1 right, 3 the front. The game turns a part over in its place when the spy looks to the left, 2 |

A door has the picture 2 * its number, + 1 when it is open. A shut thing and an open one can have the same bitmap. The pictures 27, 43 and 47 have a pointer to 0x88D0, where there is text and no picture: the original shows a few dots.

A picture of a spy has: its width in units of 2 dots, how many parts, a shift down, which way he looks, and then for each part its rows less 1 and its number. The parts are one under the other. His feet are at the point (x, y) of the room. The left edge is half the width to the left of it, and the top is 12 lines above it, plus the shift.

The walls (0x7B26, 8 rows of 25 columns) and the airport (0xD69C, 9 rows) are packed: each byte is itself, but a 0 begins a run of zeros. For the walls, its length is the second byte after the 0. For the airport it is the next one. The bytes of a column of 8 dots follow each other.

The plane has 8 x 30 bytes and then its mask, at 0xDB60 with an empty seat, and at 0xDD40 and 0xDF20 with the white and the black spy.

## The screen

The machine around the two views is the loading screen. The upper view has 200 x 72 dots at (8, 16), the lower at (8, 112). The clocks are in the first row of each half. After them come a green lamp, and four lamps for the secrets that the spy has had: one that he holds now blinks. The trapulator is at the right, with the thing that he holds under it. The last ten doors that he used are in the line under his view, the newest at the right. When he goes back through a door, the last mark goes away.

When both spies are in a room, the one who comes in is in the view of the other, and his own goes blank.

## A room

The floor has a place x from -25 to 25 and a depth y from 0 at the back wall to 24 at the front. Table 0x7864 has, for each distance from the middle, the column of the screen for each depth. The screen column is 53 plus or minus that, in units of 2 dots. The line is y + 44 in the upper view, and y + 140 in the lower view.

A record of 41 bytes is at 0xE200 + 41 * the room:

| Byte | |
|---|---|
| 0 to 23 | six doors of 4 bytes: left, right, back, front, ladder up, hole down |
| 24 | how many pieces of furniture |
| 25 to 39 | three pieces of furniture, 5 bytes each |
| 40 | a colour that nothing shows |

A door has the room behind it (+ 0x80 when it is open, 0xFF for no door), its place along the wall, the column where a spy goes out of sight, and its trap in the high half of the last byte: 6 the bucket, 8 the gun. The door on the other side has the same.

Furniture has its kind, x, y, what is in it, and its trap: 0x80 + 4 the bomb, + 5 the spring. In "what is in it", bit 7 says that it is open. When the low two bits are 2 it has a cure, and bits 2 and 3 are the number of the cure.

A view also has a table of 11 x 23 cells: 0 floor, 0xFF wall, 1 to 3 furniture, 0x80 + n a door. 0x86 is the edge of an open hole. The tables at 0x800F, 0x8028 and 0x803F turn a place into a cell.

## A level

There are eight. For each there is a plan of its rooms (0x8073: six doors for each room), four rooms where the airport can be (0x8198), the number of rooms (0x80A3), the time in minutes (0x8BAA), and the map (0x8083 to 0x80C3).

1. The airport is one of the four rooms, by chance. Its back door leads nowhere else.
2. Each door gets one of four places by chance, the same on both sides.
3. Furniture stands at the left wall, the right wall and the back wall, where the doors leave room for it. Lists at 0x8215 have the places, and the kind is by chance. A room without any empty furniture is made again.
4. Each of the five secrets goes into empty furniture, in five different rooms. A first round takes a piece when a random number from 0 to 31 is below the level's number at 0x80BB. The second round takes the first that it finds.
5. When the airport is hidden, its door is not there until all four secrets are in the briefcase.

The random numbers: the seed becomes 257 * seed + 41, and the result is its low byte, plus its high byte, plus the refresh register of the processor.

## A turn

The main loop gives a turn to one spy, then to the other. There is no fixed time for a turn: it lasts as long as the drawing takes. `src/main.c` has the times, as numbers that `test/rules/time.py` fits to the original. When the two are in one view, all of the drawing is in the turn of the spy at the back.

In a turn, a spy does the first of these that he has to do:

1. Nothing, when his game is over.
2. When he is dead, he counts 144 turns. Then he is in room 0, or in room 1 if the other is in room 0.
3. His time is up: he explodes. After that his game is over.
4. A time bomb counts down from 200. At 1 it kills everybody in its room.
5. He looks at the map. Fire ends that.
6. He uses the trapulator.
7. A trap has caught him.
8. He laughs, for 40 turns, when a trap has caught the other or he has beaten him.
9. He climbs a ladder.
10. He walks, uses something, or fights.

**Walking.** The tables at 0x8344 to 0x8418 have for each direction the steps in x, depth and height, and the pictures. A change to the opposite direction shows a picture between the two. A cell of a wall, a shut door or furniture stops him.

**Fire.** With fire down he uses the cell in front of him, or the one after it. When there is nothing he drops what he holds. A secret then goes into some furniture of the room, by chance. Fire twice with no direction opens the trapulator.

**Doors and furniture.** Fire opens and shuts them. Furniture with a secret gives it to him instead, and a second secret changes places with the first. The briefcase takes in every secret that lies with it. With a secret in his hands and no briefcase, a spy can carry only that one.

**Traps.** Four come from the trapulator: bomb and spring for furniture, bucket for a door, and the gun, with its string tied to furniture first, for a door. The time bomb stays in the room. A spy can set twice as many as the level has rooms, less 1. A trap works when somebody opens the thing, unless he holds the cure: 0 for the bomb, 1 for the spring, 2 for the bucket, 3 for the gun.

**The fight.** When both are in a room and a spy holds fire, he has a club. Left, right, up and down hold it in four ways, and a change between two that are opposite is a blow. It hits when the other is near enough (0x8322) and not in the pose of that same blow. Ten hits kill. One hit heals in 25 turns.

**The score** has two BCD bytes and a sign. Each deed gives or takes points (0x86CD, 0x86D4) and seconds of the clock (0x86DB). A death takes time.

**The airport.** A spy with the briefcase and all four secrets goes through its door. Anybody else is thrown back by the guard, who shuts it, and dies. At the end each second that is left gives 7 points, and the first digit of the score is the rank.

**The clock** and other counters run in the interrupt, 50 times a second. The time that a deed gives or takes comes in single seconds, one in 10 frames.

## The computer

It plays the black spy, and answers with keys as a player does. It has a list of aims, the last first. For the first aim it looks for the shortest way through the open and shut doors, room by room. Then it walks to each door or thing on the way, and uses it.

The IQ, 1 to 5, says how many rooms ahead it looks for traps, how often it does, and how it fights. When it sees a trap it can get the cure, take another way, or go through. On its way it sets traps by chance.

At the end of the list it makes a new one. By chance it looks at the map. If not, a sum of what each spy holds and of the secrets in the briefcase says what comes next (0x863D to 0x8648): the briefcase, another secret, the room of the other spy, or the airport.

## Faults

These are in the original, and here too:

- A spy who puts a secret into furniture with none can leave it in another piece. 0xB4B2 takes a register that has some other value.
- The computer reads the trap of the furniture before the one that it wants.
- When a secret is carried, the computer takes the place of it from bytes behind a table. Those are the bytes that say which way the parts of a spy look, so its aim depends on the last pictures.
- An explosion makes the view of the white spy flash, or not, whoever it is.
- A narrow part that looks to the left is one step to the left of its place, or three to the right.
- The table of heights has too many rows for the parts 11 and 63.

## Sound

The interrupt makes the sounds. When a spy asks for one (byte 66 of his record), the next interrupt takes the higher number of the two. The other one waits, and is lost if his byte changes. In each frame of a sound the interrupt switches the speaker some times and waits between, so the game stands still for that time.

A sound at 0xCAB2 has: 1 for noise or 0 for a tone, its frames less 1, changes in a frame, and the delay in two bytes.

| | When |
|---|---|
| 1 | a blow, a death |
| 2 | furniture opens or shuts |
| 3 | a door |
| 4 | each second of the last two minutes |
| 5 | he walks into something |
| 6 | he takes or sets something, a time bomb ticks |
| 7 | an explosion |
| 8 | the shot |
| 9 | the shock, no more traps |

The plane changes the speaker once in each frame. The menu has two clicks of its own (0xA10F, 0xA12E).
