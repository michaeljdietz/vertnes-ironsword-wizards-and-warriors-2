/* Runs the game inside the test: the core's source is part of this file, so tests can see and
 * change everything. Include it once per program.
 *
 * The knight is moved by hand from place to place; everything else is the game's own doing. */
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "libretro_core.c"

enum { KNIGHT = 0, FIRST_EFFECT = 1, FIRST_ITEM = 3, FIRST_ENEMY = 11, OBJECTS = 19 };
enum { ROOMS = 0x3F, ROOM_DUMMIES = 0x10, ROOM_DRAGON = 0x21, ROOM_FINAL = 0x3B, ROOM_SHOP = 0x3E };
enum { FACE_RIGHT = RETRO_DEVICE_ID_JOYPAD_RIGHT, FACE_LEFT = RETRO_DEVICE_ID_JOYPAD_LEFT,
       UP = RETRO_DEVICE_ID_JOYPAD_UP, DOWN = RETRO_DEVICE_ID_JOYPAD_DOWN,
       CAST = RETRO_DEVICE_ID_JOYPAD_B, JUMP = RETRO_DEVICE_ID_JOYPAD_A, START = RETRO_DEVICE_ID_JOYPAD_START, NOTHING = -1 };

/* The game's memory; the same names as in runtime.s */
enum { PAGE_GRID = 0x31, PAGE_TABLE = 0x33, BLOCK_TABLE = 0x35, LAST_PAGE_X = 0x40, LAST_PAGE_Y = 0x41, ROOM = 0x42,
       CAM_X = 0x53, CAM_Y = 0x55, LIFE = 0x6A, MAGIC = 0x6B, KEYS = 0x6C, HITS = 0xC8, BOB = 0xCC, BLINK = 0xF5,
       X_LO = 0x213, X_HI = 0x226, Y_LO = 0x24C, Y_HI = 0x25F, SPEED_X = 0x272, SPEED_Y = 0x285, STATE = 0x2BE,
       MIRROR = 0x2D1, LOOK = 0x30A, HANDLER = 0x452, SPRITES = 0x700 };

static uint8_t *const ram = g_mapper.wram;

static struct { uint8_t data[600000]; size_t len; } g_game;
static uint8_t g_buttons[16];
static struct { bool wanted; int x, y; } g_move;    /* where to put the knight in the next frame */
static struct { bool wanted; int room; } g_warp;    /* start in this room */
static struct { bool valid; uint8_t ram[2048]; } g_drawn;   /* memory when our code last ran */
static bool g_free_time;                            /* added code takes no time at all */
static long g_spawns, g_spawns_in_view;

static unsigned word(const uint8_t *m, unsigned a) { return m[a] | (unsigned)m[a + 1] << 8; }
static int cam_x(void) { return (int)word(ram, CAM_X); }
static int cam_y(void) { return (int)word(ram, CAM_Y); }
static int object_x(const uint8_t *m, int i) { return (int16_t)(m[X_LO + i] | m[X_HI + i] << 8); }
static int object_y(const uint8_t *m, int i) { return (int16_t)(m[Y_LO + i] | m[Y_HI + i] << 8); }

/* A room is on screen and the knight can move */
static bool playing(void) { return word(ram, HANDLER) == 0xBA66 && ram[SPRITES] == 175; }

static void release_buttons(void) { memset(g_buttons, 0, sizeof g_buttons); }
static void press(int button) { if (button != NOTHING) g_buttons[button] = 1; }
static void put_knight(int x, int y) { g_move.wanted = true; g_move.x = x; g_move.y = y; }

/* ---- hooks into the running game ---------------------------------------------------------- */

/* At the end of a spawner X is the new enemy's number. It must be out of sight. */
static void check_spawn(const ww_cpu_t *c) {
    static const struct { int bank; uint16_t end; } SPAWNER[] = { { 0, 0xF42B }, { 0, 0xF46E }, { 4, 0xFA27 }, { 4, 0xFA6A }, { 0, 0xAA60 } };
    for (size_t i = 0; i < sizeof SPAWNER / sizeof *SPAWNER; i++) {
        if (c->pc != SPAWNER[i].end || g_mapper.active_bank != SPAWNER[i].bank) continue;
        int x = object_x(ram, c->x) - cam_x(), y = object_y(ram, c->x) - cam_y() + g_vert_ext.pad_top;
        g_spawns++;
        if (x > -16 && x < 256 && y > -16 && y < 280) g_spawns_in_view++;
    }
}

/* Gives back the time spent in added code, so both versions of the game see the same clock. */
static void refund_time(ww_cpu_t *c) {
    static uint64_t before; static bool was_ours;
    int bank = g_mapper.active_bank;
    bool ours = bank >= 8 || (bank == 0 && ((c->pc >= 0xFF54 && c->pc < 0xFF80) || c->pc == 0xFFE3));
    if (was_ours) c->cycles = before;
    before = c->cycles; was_ours = ours;
}

static void on_instruction(void *cpu, void *unused) {
    ww_cpu_t *c = cpu; (void)unused;
    int bank = g_mapper.active_bank;
    check_spawn(c);
    if (g_free_time) refund_time(c);
    if (g_warp.wanted && bank == 0 && c->pc == 0x828A) { c->a = (uint8_t)g_warp.room; g_warp.wanted = false; }
    if (g_move.wanted && bank == 0 && c->pc == 0xEEEF) {
        /* the game's camera step: it scrolls by how far the knight has moved in this frame */
        ram[X_LO] = (uint8_t)g_move.x; ram[X_HI] = (uint8_t)(g_move.x >> 8);
        ram[Y_LO] = (uint8_t)g_move.y; ram[Y_HI] = (uint8_t)(g_move.y >> 8);
        g_move.wanted = false;
    }
    if (c->pc == 0xFFDD) { memcpy(g_drawn.ram, ram, sizeof g_drawn.ram); g_drawn.valid = true; }
}

/* ---- starting ----------------------------------------------------------------------------- */

static bool no_environment(unsigned command, void *data) { (void)command; (void)data; return false; }
static void no_video(const void *data, unsigned w, unsigned h, size_t pitch) { (void)data; (void)w; (void)h; (void)pitch; }
static size_t no_audio(const int16_t *data, size_t frames) { (void)data; return frames; }
static void no_poll(void) { }
static int16_t button_state(unsigned port, unsigned device, unsigned index, unsigned id) {
    (void)device; (void)index;
    return port == 0 && id < 16 ? g_buttons[id] : 0;
}

static size_t read_rom(const char *path, uint8_t *data, size_t size) {
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); exit(2); }
    size_t len = fread(data, 1, size, f);
    fclose(f);
    return len;
}

static void open_core(const char *rom) {
    g_game.len = read_rom(rom, g_game.data, sizeof g_game.data);
    retro_set_environment(no_environment); retro_set_video_refresh(no_video); retro_set_audio_sample_batch(no_audio);
    retro_set_input_poll(no_poll); retro_set_input_state(button_state);
    retro_init();
}

static bool switch_on(void) {
    struct retro_game_info game = { .data = g_game.data, .size = g_game.len };
    if (!retro_load_game(&game)) return false;
    g_cpu.pc_hook = on_instruction;
    release_buttons();
    return true;
}

/* The title screen and story want Start at these frames after switching on. */
static void press_start_at_title(int frame) {
    release_buttons();
    if (frame >= 450 && frame < 600 && frame % 60 < 4) press(START);
}

/* Starts a new game right in this room. */
static bool start_in_room(int room) {
    if (!switch_on()) return false;
    g_warp.wanted = true; g_warp.room = room;
    for (int i = 0; i < 1500; i++) {
        press_start_at_title(i);
        retro_run();
        if (!g_warp.wanted && playing() && ram[ROOM] == room) { release_buttons(); return true; }
    }
    return false;
}
