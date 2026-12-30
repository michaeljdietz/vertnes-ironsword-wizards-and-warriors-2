/* Checks every room of the upright game.
 *
 *   ./rooms "Ironsword (Vert).nes" "Ironsword (U).nes" [frames per room]
 *
 * 1. With the same buttons and no time charged for the added code, the game's memory stays
 *    the same as the original's. This catches overwritten data.
 * 2. In every room, with random play and along the top and bottom edge of the level, the
 *    added part of the picture is what the level's map says, pixel by pixel. */
#include "harness.h"
#include "tall_view.h"
#include "../kit/asm6502.h"
#include "spawns_s.h"

/* ---- both parts ------------------------------------------------------------------------- */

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

/* Buttons a player might press: runs, jumps, casts, sometimes looks up or pauses. */
typedef struct { int hold, direction; } random_player_t;
static void press_like_a_player(random_player_t *p, int frame) {
    release_buttons();
    if (p->hold-- <= 0) { p->hold = 30 + rand() % 150; p->direction = rand() % 2 ? FACE_RIGHT : FACE_LEFT; }
    press(p->direction);
    if (frame % 50 < 25) press(JUMP);
    if (frame % 70 < 5) press(CAST);
    if (rand() % 250 < 6) press(UP);
    if (rand() % 700 == 0) press(START);
}

/* ---- 1. memory ---------------------------------------------------------------------------- */

enum { RAM_SIZE = 2048, MAX_FRAMES = 4000 };

/* Places where the two versions may differ */
static bool may_differ(int room, int a) {
    return (a >= 0x05 && a <= 0x17)             /* scratch */
        || (a >= 0x100 && a < 0x200)            /* stack */
        || (a >= 0x447 && a <= 0x44E)           /* our own */
        || a == SPRITES + 2 || a == SPRITES + 3 /* the hidden split marker */
        || (room == ROOM_DUMMIES && a >= SPRITES + 4 && a < SPRITES + 0x24);
}

static int first_difference(int room, const uint8_t *a, const uint8_t *b) {
    for (int i = 0; i < RAM_SIZE; i++) if (a[i] != b[i] && !may_differ(room, i)) return i;
    return -1;
}

/* Returns the frames that differ. */
static long compare_memory(const char *original, int frames, long *compared) {
    static uint8_t rom[sizeof g_game.data], upright[sizeof g_game.data], log[MAX_FRAMES][RAM_SIZE];
    size_t len = read_rom(original, rom, sizeof rom), upright_len = g_game.len;
    memcpy(upright, g_game.data, upright_len);
    /* the one wanted difference: enemies and items start farther away */
    if (!asm6502(SPAWNS_SOURCE, rom + 16, len - 16)) exit(2);
    if (frames > MAX_FRAMES) frames = MAX_FRAMES;

    long different = 0;
    g_free_time = true;
    for (int room = 0; room < ROOMS; room++) for (int version = 0; version < 2; version++) {
        g_game.len = version ? upright_len : len;
        memcpy(g_game.data, version ? upright : rom, g_game.len);
        if (!start_in_room(room)) continue;
        srand((unsigned)room + 3);
        random_player_t player = { 0 };
        bool reported = false;
        for (int i = 0; i < frames; i++) {
            press_like_a_player(&player, i);
            retro_run();
            if (version == 0) { memcpy(log[i], ram, RAM_SIZE); continue; }
            int at = first_difference(room, log[i], ram);
            ++*compared;
            if (at < 0) continue;
            different++;
            if (!reported) printf("room %02X: memory differs from the original in frame %d, $%04X\n", room, i, at);
            reported = true;
        }
    }
    g_free_time = false;
    g_spawns = g_spawns_in_view = 0;        /* counted in the original, too */
    return different;
}

/* ---- 2. picture --------------------------------------------------------------------------- */

static int g_at[2];                         /* where the walk has put the knight: x, y */
static void find_knight(void) { g_at[0] = object_x(ram, KNIGHT); g_at[1] = object_y(ram, KNIGHT); }

/* Walks to x,y, 4 pixels per frame at most, and no farther from the middle of the picture
 * than it takes to make the camera follow. That distance differs, so it grows while nothing
 * moves. False if the room was left on the way. */
static bool walk_to(int room, int x, int y, long *wrong) {
    static const int NEAR_EDGE[2] = { 0x58, 50 }, FAR_EDGE[2] = { 0xA8, 140 };
    const int to[2] = { x, y };
    int still = 0, reach = 0, before[4] = { -1, -1, -1, -1 };
    release_buttons();
    for (int i = 0; i < 9000 && still < 60; i++) {
        if (ram[ROOM] != room) return false;
        int cam[2] = { cam_x(), cam_y() }, end[2] = { ram[LAST_PAGE_X] * 256, ram[LAST_PAGE_Y] * 256 + 72 };
        for (int step = 0; step < 4; step++) for (int a = 0; a < 2; a++) {
            int next = g_at[a] + (g_at[a] < to[a]) - (g_at[a] > to[a]);
            bool outruns = next > g_at[a] ? next - cam[a] > FAR_EDGE[a] + reach && cam[a] < end[a]
                         : next < g_at[a] ? next - cam[a] < NEAR_EDGE[a] - reach && cam[a] > 0 : false;
            if (!outruns) g_at[a] = next;
        }
        bool there = g_at[0] == x && g_at[1] == y;
        int now[4] = { g_at[0], g_at[1], cam[0], cam[1] };
        if (now[2] != before[2] || now[3] != before[3]) reach = 0;
        else if (!there && still > 2 && reach < 40) reach++;
        still = memcmp(now, before, sizeof now) ? 0 : still + 1;
        memcpy(before, now, sizeof now);
        if (there && still >= 20) break;
        put_knight(g_at[0], g_at[1]);
        *wrong += check_frame();
    }
    return ram[ROOM] == room;
}

static void play_randomly(int room, int frames, long *wrong) {
    random_player_t player = { 0 };
    srand((unsigned)room + 100);
    for (int i = 0; i < frames; i++) { press_like_a_player(&player, i); *wrong += check_frame(); }
}

/* Along the top edge of the level, then back along the bottom edge. */
static bool walk_the_edges(int room, long *wrong) {
    enum { MARGIN = 24, TRIES = 9 };
    if (!start_in_room(room)) return false;
    find_knight();
    int wide = (ram[LAST_PAGE_X] + 1) * 256, high = (ram[LAST_PAGE_Y] + 1) * 256;
    /* these two mix color sets that only fit the view from the floor */
    bool stay = room == ROOM_DRAGON || room == ROOM_SHOP;
    int top = stay ? g_at[1] : MARGIN, bottom = stay ? g_at[1] : high - MARGIN;
    const int way[4][2] = { { MARGIN, top }, { wide - MARGIN, top }, { wide - MARGIN, bottom }, { MARGIN, bottom } };
    for (int i = 0; i < 4 && walk_to(room, way[i][0], way[i][1], wrong); i++) { }

    /* A door on the way ends that early. Come back and go straight up or down elsewhere. */
    for (int i = 0; i < 2 * TRIES; i++) {
        bool down = i & 1;
        int x = MARGIN + (wide - 2 * MARGIN) * (i / 2) / (TRIES - 1);
        if (down ? g_result.bottom[room] : g_result.top[room]) continue;
        if (!start_in_room(room)) return false;
        find_knight();
        if (walk_to(room, x, g_at[1], wrong)) walk_to(room, x, down ? bottom : top, wrong);
    }
    return true;
}

static bool check_room(int room, int frames) {
    long wrong = 0;
    if (!start_in_room(room)) { printf("room %02X did not start\n", room); return false; }
    play_randomly(room, frames, &wrong);
    if (!walk_the_edges(room, &wrong)) return false;
    if (wrong) printf("room %02X: %ld wrong pixels in the added part\n", room, wrong);
    bool all = g_result.in_room[room] && g_result.top[room] && g_result.bottom[room];
    if (!all) printf("room %02X: top %s, bottom %s\n", room, g_result.top[room] ? "seen" : "NOT SEEN", g_result.bottom[room] ? "seen" : "NOT SEEN");
    return all;
}

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: rooms <upright.nes> <original.nes> [frames per room]\n"); return 2; }
    int frames = argc > 3 ? atoi(argv[3]) : 300, covered = 0;
    long compared = 0;
    open_core(argv[1]);
    long different = compare_memory(argv[2], frames, &compared);
    for (int room = 0; room < ROOMS; room++) covered += check_room(room, frames);

    printf("rooms fully covered: %d of %d\n", covered, ROOMS);
    bool view_ok = report_view();
    printf("memory same as the original: %ld of %ld frames\n", compared - different, compared);
    bool ok = view_ok && covered == ROOMS && compared && !different;
    printf("%s\n", ok ? "PASS" : "FAIL");
    return !ok;
}
