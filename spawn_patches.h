/* Where the game creates enemies and items.
 *
 * It puts them just outside its own picture: 48 pixels above its top line or 208 below it.
 * In the tall view both places can be seen, so things popped into view. The view reaches at
 * most 96 pixels above that line and 279 below it, hence 144 above and 280 below.
 *
 * Shared by the transformer and the tests. The tests make the same changes to the original
 * game before they compare its memory with the upright one's. */
#ifndef SPAWN_PATCHES_H
#define SPAWN_PATCHES_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct { uint8_t bank; uint16_t addr; uint8_t op, from, to; } spawn_patch_t;

static const spawn_patch_t SPAWN_PATCHES[] = {
    /* enemies that come in from a random side; the routine exists in banks 0 and 4 */
    { 0, 0xF43D, 0xE9, 0x30, 0x90 },    /* above: camera Y - 48 -> - 144 */
    { 0, 0xF44F, 0x69, 0xD0, 0x18 },    /* below: camera Y + 208 -> + 280, low byte */
    { 0, 0xF456, 0x69, 0x00, 0x01 },    /*        high byte */
    { 4, 0xFA39, 0xE9, 0x30, 0x90 },
    { 4, 0xFA4B, 0x69, 0xD0, 0x18 },
    { 4, 0xFA52, 0x69, 0x00, 0x01 },
    /* enemies that only come from above */
    { 0, 0xAA2B, 0xE9, 0x30, 0x90 },
    /* items of the room: brought in from 48 -> 112 pixels above (below is 304 already) */
    { 0, 0xEB5B, 0xC0, 0xD0, 0x90 },
};

/* prg: the game's banks, 32 KB each. False if the code is not the expected one. */
static bool apply_spawn_patches(uint8_t *prg) {
    for (size_t i = 0; i < sizeof SPAWN_PATCHES / sizeof *SPAWN_PATCHES; i++) {
        const spawn_patch_t *p = &SPAWN_PATCHES[i];
        uint8_t *code = prg + p->bank * 0x8000u + (p->addr - 0x8000u);
        if (code[0] != p->op || code[1] != p->from) return false;
        code[1] = p->to;
    }
    return true;
}
#endif
