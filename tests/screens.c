/* Checks the screens that are not a level.
 *
 *   ./screens "Ironsword (Vert).nes" "Ironsword (U).nes"
 *
 * 1. The spell screen, with every number of spells: each piece of the original screen is at its
 *    new place, dot by dot; the frame reaches every choice; play goes on afterwards.
 * 2. While pausing, dying and reading messages the status bar never leaves its place. */
#include "harness.h"
#include "tall_view.h"

enum { SELECT = RETRO_DEVICE_ID_JOYPAD_SELECT, MOST_SPELLS = 6, SPELLS_HELD = 0x454 };
enum { SPELL_SCREEN = 0xB4DE, NO_SPELLS_SCREEN = 0xB4E8, PAUSED = 0xB543, GAME_OVER = 0xB4F2, CONTINUE = 0xB564 };
enum { BAR_FROM = 190, BAR_TO = 232, BAR_MOVED = 103 };     /* the game's own lines; lower in the tall view */

static int g_failed;
static void expect(bool ok, const char *what, int n) {
    if (!ok) { printf("FAILED: %s (%d)\n", what, n); g_failed++; }
}

/* ---- the status bar ----------------------------------------------------------------------- */

static long g_bar_frames, g_bar_moved;

/* Runs frames with a button held. The game's status bar must be shown at its place in play. */
static void run(int frames, int button) {
    for (int i = 0; i < frames; i++) {
        release_buttons(); press(button); retro_run();
        int lit = 0, wrong = 0;
        for (int y = BAR_FROM; y < BAR_TO; y++) for (int x = 0; x < 256; x++) {
            uint32_t game = g_native_fb[y * 256 + x] & 0xFFFFFFu;
            if (x < 96) lit += game != 0;
            wrong += game != (g_fb[(y + BAR_MOVED) * 256 + x] & 0xFFFFFFu);
        }
        if (lit < 200) continue;            /* the screen is off */
        g_bar_frames++;
        g_bar_moved += wrong != 0;
    }
}
static void tap(int button, int then_wait) { run(4, button); run(then_wait, NOTHING); }

/* ---- the spell screen --------------------------------------------------------------------- */

typedef struct { int x, y, w, h, to_x, to_y; } piece_t;     /* on the original screen; in the tall view */
static uint32_t g_original[NV_MAX_W * NV_MAX_H];

static bool piece_is_there(const piece_t *p) {
    enum { SMALL_VIEW = 52 };                               /* where the core shows the original's line 0 */
    for (int y = 0; y < p->h; y++) for (int x = 0; x < p->w; x++) {
        uint32_t was = g_original[(SMALL_VIEW + p->y + y) * 256 + p->x + x];
        if ((was ^ g_fb[(p->to_y + y) * 256 + p->to_x + x]) & 0xFFFFFFu) return false;
    }
    return true;
}

static void open_spells(int spells) {
    if (!start_in_room(0x00)) exit(2);
    for (int i = 0; i < 10; i++) ram[SPELLS_HELD + i] = i < spells ? 3 : 0;
    release_buttons();
    for (int i = 0; i < 60; i++) retro_run();
}

static void check_pieces(int spells) {
    static const piece_t ALWAYS[] = {
        { 32, 8, 192, 32, 32, 24 },                                     /* banner */
        { 16, 16, 16, 160, 48, 64 }, { 224, 16, 16, 160, 192, 64 },     /* swords */
        { 0, 48, 48, 8, 32, 96 }, { 208, 48, 48, 8, 176, 96 },          /* their hand guards */
        { 40, 144, 96, 24, 80, 240 },                                   /* secret code */
    };
    static const piece_t QUIT = { 56, 80, 32, 8, 112, 208 }, NO_SPELLS = { 72, 80, 104, 32, 72, 136 };
    for (size_t i = 0; i < sizeof ALWAYS / sizeof *ALWAYS; i++) expect(piece_is_there(&ALWAYS[i]), "a part of the spell screen", spells);
    expect(piece_is_there(spells ? &QUIT : &NO_SPELLS), "the text on the spell screen", spells);
}

static void check_spells(const uint8_t *upright, size_t upright_len, const uint8_t *original, size_t original_len, int spells) {
    memcpy(g_game.data, original, g_game.len = original_len);
    open_spells(spells);
    for (int i = 0; i < 100; i++) { release_buttons(); if (i < 4) press(SELECT); retro_run(); }
    memcpy(g_original, g_fb, sizeof g_original);

    memcpy(g_game.data, upright, g_game.len = upright_len);
    open_spells(spells);
    tap(SELECT, 96);
    expect(word(ram, HANDLER) == (spells ? SPELL_SCREEN : NO_SPELLS_SCREEN), "the spell screen opens", spells);
    check_pieces(spells);

    /* object 1 is the white frame, 2 and up are the spells; after them comes QUIT */
    for (int i = 0; spells && i <= spells + 1; i++) {
        int x = ram[X_LO + 1], y = ram[Y_LO + 1], choice = i % (spells + 1);
        if (choice < spells) expect(x == ram[X_LO + 2 + choice] && y == ram[Y_LO + 2 + choice], "the frame is around spell", choice);
        else expect(x == 0x7B && y == 0x98, "the frame is around QUIT", spells);
        tap(DOWN, 26);
    }
    check_pieces(spells);
    tap(spells ? JUMP : NOTHING, spells ? 60 : 500);
    expect(playing(), "play goes on", spells);
    release_buttons();
    for (int i = 0; i < 60; i++) check_frame();
}

/* ---- pause and death ---------------------------------------------------------------------- */

static void check_pause(void) {
    open_spells(0);
    tap(START, 60);
    expect(word(ram, HANDLER) == PAUSED, "pause", 0);
    tap(START, 60);
    expect(playing(), "play goes on after a pause", 0);
}

static void check_death(void) {
    static uint32_t level[TALL_H * 256];
    bool over = false, asked = false;
    open_spells(0);
    for (int i = 0; i < 900 && !asked; i++) {
        if (playing()) { ram[LIFE] = 0; memcpy(level, g_fb, sizeof level); }
        run(1, NOTHING);
        asked = word(ram, HANDLER) == CONTINUE;
        if (word(ram, HANDLER) != GAME_OVER || over || screen_is_off()) continue;
        over = true;
        long changed = 0;                   /* the top lines only the tall view has */
        for (int p = 0; p < 40 * 256; p++) changed += ((level[p] ^ g_fb[p]) & 0xFFFFFFu) != 0;
        expect(changed < 600, "the level stays behind GAME OVER", (int)changed);
    }
    run(100, NOTHING);
    expect(over && asked, "game over and the question to continue", 0);
}

int main(int argc, char **argv) {
    static uint8_t upright[sizeof g_game.data], original[sizeof g_game.data];
    if (argc != 3) { fprintf(stderr, "usage: screens <upright.nes> <original.nes>\n"); return 2; }
    open_core(argv[1]);
    size_t upright_len = g_game.len, original_len = read_rom(argv[2], original, sizeof original);
    memcpy(upright, g_game.data, upright_len);

    for (int spells = 0; spells <= MOST_SPELLS; spells++) check_spells(upright, upright_len, original, original_len, spells);
    check_pause();
    check_death();

    printf("status bar: %ld frames, %ld at another place\n", g_bar_frames, g_bar_moved);
    bool ok = !g_failed && g_bar_frames && !g_bar_moved && !g_result.added_pixels;
    printf("%s\n", ok ? "PASS" : "FAIL");
    return !ok;
}
