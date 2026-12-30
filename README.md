# ironsword_transform 2.0.0

Turns *Ironsword: Wizards & Warriors II (USA)* into a 256x344 upright game for the nes_vert v3 core.

    make
    ./ironsword_transform "Ironsword (U).nes" "Ironsword (Vert).nes"

Works on core 3.0.1. Core 3.0.2 also fixes the leftmost 1-8 pixels (see below).

## Why 1.x repeated ledges
1.x filled the extra 104 lines from video memory. That holds 240 lines and the tall view needs 280, so the top and bottom bands showed the same rows (37-40 of the 44 bottom lines) and unscrolled rooms showed one stretched row. No choice of rows can fix that. Do not go back to reading CIRAM.

## What 2.0 does
- **Real map rows.** Bank 8 is a copy of the map bank (5) plus a runtime that decodes page -> block -> tile for every added row. Format notes are at the top of the source.
- **The view stops at the map's edge.** The game picture normally sits 60 lines down. Near the top or bottom of a map, PAD_TOP ($4105) and PAD_BOT ($4106) change so that no line outside the map is needed. Their sum stays 103.
- **Map expansion.** One-page rooms are 256 lines high, 24 short. They get three more tile rows under the floor, from `ext_block()`.
- **Split at line 177, not 176.** 1.x leaked one picture line into the HUD.
- **No split marker.** The game's marker tile $B8 is no longer drawn; sprite 0 is moved out of sight. The core only tests sprite 0's line.
- **Enemies and items in the added area** go through the extended sprite queue, from the game's own layout tables (bank 9).
- Tiles are redrawn only when the view crosses an 8-pixel line: about 6,900 cycles per frame on average instead of 35,000.

RAM used: $0447-$044E, $0454-$0456, $068A-$0699. Zero page $05-$14 is borrowed and restored.

## Core 3.0.2 (small, backward compatible)
New surface 2 on $4110: one tile column for the left edge. The game's tile map is 32 columns wide, so while scrolling sideways the first partial column shows wrong tiles. A real console blanks those 8 pixels; this core shows them. Older cores ignore it, because the ROM writes surface 2 before surface 0.

## Test
`tests/map_exact_suite.c` redraws the whole tall view from the ROM's maps and compares every pixel, in all 63 rooms, plus every off-picture sprite part. It replaces is_avatar_suite.c, which assumed PAD_TOP = 60 and measured seams without ever failing on them.

## Not tested
A full playthrough, the Raspberry Pi and the CRT. A room's exit door that opens during a boss fight is drawn by the game in its own picture only.
