/* Makes Ironsword: Wizards & Warriors II upright for the vertical NES core.
 *
 *   runtime.s   the code added to the game: what is drawn above and below its own picture
 *   spawns.s    where enemies and items appear
 *   screens.s   the spell screen's list
 *   this file   the program, and the extra floor for rooms shorter than the tall view
 *   kit/        what every game needs: assembler, file handling
 *
 * No part of the game is in here. docs/how-it-works.md explains the ideas. */
#include "kit/asm6502.h"
#include "kit/romtool.h"
#include "runtime_s.h"
#include "screens_s.h"
#include "spawns_s.h"

#include <stdio.h>
#include <string.h>

#define PRG_SIZE(banks) ((banks) * (size_t)ROM_BANK)

/* ---- Extra floor --------------------------------------------------------------------------
 * A room one page high has 256 lines, 24 fewer than the view. Its floor goes on below by one
 * more row of blocks (32 x 32 pixels), written to bank 8: a word per room, 0 for taller
 * rooms, then the blocks. runtime.s reads it as FLOOR_TABLE.
 *
 * Map format, bank 5, 6 bytes per room at $88AF:
 *   word  page grid    byte [page row * pages wide + page column] -> page
 *   word  page table   word [page]  -> 64 blocks, 8 x 8
 *   word  block table  word [block] -> 16 tiles, 4 x 4 */
enum {
    ROOMS = 0x3F, NO_FLOOR = -1,
    ROOM_RECORDS = 0x88AF,                      /* bank 5 */
    ROOM_SIZE_LO = 0x993B, ROOM_SIZE_HI = 0x997A,   /* bank 2: -> pages wide - 1, pages high - 1 */
    FLOOR_TABLE = 0x85D8, FLOOR_END = 0x88AF    /* bank 8, over a copy of unused game code */
};

/* The block that goes under `above`, as in taller rooms with the same floor.
 * Rooms 04, 10, 1B, 21 and 3E have no such example. */
static int floor_block(int room, uint8_t above) {
    switch (room) {
        case 0x04: return 0x15;
        case 0x05: case 0x06: case 0x07: case 0x0B: case 0x0D: case 0x0E: return 0x0F;
        case 0x09: case 0x23: case 0x2B: case 0x2C: case 0x30: case 0x31:
        case 0x32: case 0x33: case 0x36: case 0x38: case 0x3D: return 0x1C;
        case 0x10: return above == 0x3E ? 0x00 : 0x0F;      /* keep the pit open */
        case 0x15: case 0x16: return above == 0x19 ? 0x1B : above == 0x1D ? 0x1F : 0x0F;
        case 0x19: return 0x02;
        case 0x1A: return 0x37;
        case 0x1B: return 0x0F;
        case 0x21: return 0x1C;
        case 0x24: case 0x25: case 0x27: case 0x29: return 0x01;
        case 0x3E: return 0x00;                             /* its lowest tile row only */
        default:   return NO_FLOOR;
    }
}

static uint8_t *at(uint8_t *prg, unsigned bank, unsigned addr) { return prg + bank * ROM_BANK + (addr - 0x8000u); }
static unsigned word_at(uint8_t *prg, unsigned bank, unsigned addr) { return *at(prg, bank, addr) | *at(prg, bank, addr + 1) << 8; }

static bool add_floors(uint8_t *prg) {
    unsigned next = FLOOR_TABLE + ROOMS * 2;
    for (int room = 0; room < ROOMS; room++) {
        unsigned entry = FLOOR_TABLE + (unsigned)room * 2, start = 0;
        if (floor_block(room, 0) != NO_FLOOR) {
            unsigned record = ROOM_RECORDS + 6u * (unsigned)room;
            unsigned grid = word_at(prg, 5, record), pages = word_at(prg, 5, record + 2);
            unsigned size = *at(prg, 2, ROOM_SIZE_LO + (unsigned)room) | *at(prg, 2, ROOM_SIZE_HI + (unsigned)room) << 8;
            unsigned wide = *at(prg, 2, size) + 1u;
            start = next;
            if (next + wide * 8 > FLOOR_END) { fprintf(stderr, "INTERNAL: no space for the extra floors\n"); return false; }
            for (unsigned column = 0; column < wide; column++) {
                unsigned blocks = word_at(prg, 5, pages + 2u * *at(prg, 5, grid + column));
                for (unsigned i = 0; i < 8; i++)    /* the page's lowest row */
                    *at(prg, 8, next++) = (uint8_t)floor_block(room, *at(prg, 5, blocks + 56 + i));
            }
        }
        *at(prg, 8, entry) = (uint8_t)start;
        *at(prg, 8, entry + 1) = (uint8_t)(start >> 8);
    }
    return true;
}

/* ---- The game ----------------------------------------------------------------------------- */

enum { VECTORS = 0xFF80, VIEW_CODE = 0xFA00 };

/* A copy of a game bank, with the end of bank 0 that every bank needs */
static void copy_bank(uint8_t *prg, unsigned to, unsigned from) {
    memcpy(at(prg, to, 0x8000), at(prg, from, 0x8000), ROM_BANK);
    memcpy(at(prg, to, VECTORS), at(prg, 0, VECTORS), 0x10000 - VECTORS);
}

static bool convert(uint8_t *prg) {
    copy_bank(prg, 8, 5);
    copy_bank(prg, 9, 1);
    memset(at(prg, 8, VIEW_CODE), 0xFF, VECTORS - VIEW_CODE);
    return add_floors(prg)
        && asm6502(RUNTIME_SOURCE, prg, PRG_SIZE(16))
        && asm6502(SPAWNS_SOURCE, prg, PRG_SIZE(16))
        && asm6502(SCREENS_SOURCE, prg, PRG_SIZE(16));
}

int main(int argc, char **argv) {
    static const romtool_t IRONSWORD = {
        .program = "vertnes-ironsword", .version = "2.2.1",
        .title = "upright Ironsword: Wizards & Warriors II",
        .wanted = "Ironsword: Wizards & Warriors II, USA version, unmodified, .nes format",
        .sha1 = "03130f8464b3f4418427bf124eb15fbaeb86e09d", .id = "ironsword_usa",
        .banks = 8, .new_banks = 16, .lines_above = 60, .lines_below = 44,
        .convert = convert,
    };
    return romtool_main(&IRONSWORD, argc, argv);
}
