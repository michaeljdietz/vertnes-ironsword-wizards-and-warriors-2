#ifndef ROMTOOL_H
#define ROMTOOL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* The part of a "make this NES game upright" program that is the same for every game: finding
 * and checking the game file, writing the new one, and talking to the user. */

#define ROM_BANK 0x8000u        /* 32 KB */

typedef struct {
    const char *program, *version;
    const char *title;          /* for the first line: "upright Ironsword: ..." */
    const char *wanted;         /* which file is needed, for people */
    const char *sha1;           /* of the game without its 16-byte header */
    const char *id;             /* up to 32 letters, goes into the new file */
    unsigned    banks, new_banks;           /* 32 KB each, before and after */
    uint16_t    lines_above, lines_below;   /* added to the picture (normal position) */
    /* prg: new_banks banks, the first ones filled with the game, the rest with $FF */
    bool      (*convert)(uint8_t *prg);
} romtool_t;

/* Reads a whole file; free() the result. NULL if that fails or the file is empty. */
uint8_t *romtool_read(const char *path, size_t *len);

/* Is this the unmodified game, header included? sha1_hex (41 bytes) gets what was found. */
bool romtool_is_game(const romtool_t *t, const uint8_t *file, size_t len, char *sha1_hex);

/* The whole program. Without a file name it looks for the game next to itself. */
int romtool_main(const romtool_t *t, int argc, char **argv);

#endif
