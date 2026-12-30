# How it works

## Why 1.x repeated ledges
1.x filled the extra 104 lines from video memory. That holds 240 lines and the tall view needs 280, so the top and bottom bands showed the same rows, and rooms that don't scroll showed one stretched row. No choice of rows can fix that. Don't go back to reading video memory (CIRAM).

![1.4 above, 2.0 below](images/before-after.png)

## What 2.x does
- **Real map rows.** Bank 8 is a copy of the map bank (5) plus a runtime that decodes page -> block -> tile for every added row.
- **The view stops at the map's edge.** The game picture normally sits 60 lines down. Near the top or bottom of a map, PAD_TOP ($4105) and PAD_BOT ($4106) change so that no line outside the map is needed. Their sum stays 103.
- **Map expansion.** One-page rooms are 256 lines high, 24 short. They get three more tile rows under the floor, from `floor_block()`.
- **Split at line 177**, not 176. 1.x leaked one picture line into the score display.
- **No split marker.** The game's marker tile $B8 is no longer drawn and sprite 0 is moved out of sight. The core only tests sprite 0's line.
- **Enemies and items in the added area** go through the core's extended sprite queue, from the game's own layout tables (bank 9).
- Tiles are redrawn only when the view crosses an 8-pixel line: about 6,900 cycles per frame on average instead of 35,000.
- **Left edge.** Surface 2 on $4110 is one tile column for the first partial column while scrolling sideways. Needs core 3.0.2; older cores ignore it.

- **Enemies and items start outside the tall view.** The game's spawners use 48 pixels above and 208 below the camera; `spawns.s` changes that to 144 and 280, and the window that brings in a room's items from 48 to 112 above.

- **Screens that are not a level.** Those with a status bar keep it where it is in play. When the spell screen opens, `draw_screen` moves its tiles once: the banner to the band above, the secret code to the band below, the swords inward. The spells and the frame around the choice follow the game's own table of places, which `screens.s` changes. Messages get their first line three rows higher and the others 25 lines lower; the picture stays. Pause and GAME OVER leave the last picture as it is.

## Memory
RAM used: $0447-$044E only. Zero page $05-$17 is scratch during live play. **Never use other RAM:** $068A-$0699 is sound data, $0454-$045D the inventory.

## The game's data
Map, bank 5, 6 bytes per room at $88AF + room*6:

| Offset | Table | Entry |
|---|---|---|
| +0 | page grid | byte [pageY * pagesWide + pageX] -> page |
| +2 | page table | word [page] -> 64 blocks (8 x 8 of 32 x 32 pixels) |
| +4 | block table | word [block] -> 16 tiles (4 x 4) |

- Live copies: tables $31-$36, camera X $53/54, Y $55/56, last page column and row $40/$41, room $42. Collision is separate data in bank 2.
- Handler vector $0452/$0453: $BA66 live play, $B4E8 and $B4DE spell screen (without and with spells), $B543 pause.
- Key places for steering the test: kings in rooms 00 (472,225), 11 (112,968), 21 (110,200), 29 (100,110); spell chests 05 (48,208), 12, 25 (144,176), 2A; guardians 04, 10 (stand at 1826, jump and cast), 20 (830,1440), 2C (360,170); volcano entrance 1C (464,256) needs Down; final room 3B above line 768, x 384-895.
- Move the knight only at the camera step (PC $EEEF, bank 0), at most 4 pixels per frame.

## Tests
`make test` (`tests/rooms.c`) works out the tall view from the ROM's maps and compares every pixel of the added part, in every room: with random play, and along the top and bottom edge of the level. It walks no faster than the game's camera can follow, and if a door ends a room early, it comes back and approaches the missing edge somewhere else. It also checks

- the sprites outside the game's own picture, against the game's tables,
- the status bar,
- that spawners put enemies out of sight,
- that the game's memory stays the same as the original's, given the same buttons, the same spawn changes and no time charged for the added code.

Result: **PASS**. 63 of 63 rooms, 57,767 frames, 0 wrong pixels, memory the same in 18,900 of 18,900 frames.

`tests/screens.c`, also part of `make test`, compares every piece of the spell screen with the original's dot by dot, for 0 to 6 spells, and checks that the status bar never moves while pausing, dying and choosing.

`make playthrough` (`tests/playthrough.c`) plays from the title screen through all four domains and IceFire Mountain to the credits. Life, magic and keys are filled up and the knight is moved from place to place; pickups, doors, kings, guardians and level changes are the game's own. Every door has to lead to the right room and every guardian has to be beaten.

Result: **PASS**. 62,718 frames, 46,406 of them live play and checked, 0 wrong pixels.
