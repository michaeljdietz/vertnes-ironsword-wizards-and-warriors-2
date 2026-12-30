/* Plays the upright game from the title screen to the credits and checks every picture.
 *
 *   ./playthrough "Ironsword (Vert).nes"
 *
 * The knight is moved from place to place, and life, magic and keys are filled up. Pickups,
 * doors, kings, guardians and level changes are the game's own. */
#include "harness.h"
#include "tall_view.h"

enum { STANDING = 1, JUMPING = 2, FALLING = 3, FLOATING = 7 };          /* the knight's STATE */
enum { HEAD_FIRST = 0x1A, HEAD_LAST = 0x1D, MALKIL = 0x70 };            /* STATE of enemies in the final room */
enum { CREDITS = 0xB9FB };                                              /* HANDLER */

static long g_frames;
static int g_failed;
static int g_x, g_y;                    /* where the knight is, or was put last */

static void expect(bool ok, const char *what) {
    if (ok) return;
    printf("FAILED: %s (room %02X, frame %ld)\n", what, ram[ROOM], g_frames);
    g_failed++;
}

/* ---- moving ------------------------------------------------------------------------------- */

static void step(void) {
    if (playing()) {
        ram[LIFE] = ram[MAGIC] = 0xFF; ram[KEYS] = 9;
        long wrong = check_frame();
        if (wrong) printf("frame %ld, room %02X: %ld wrong pixels\n", g_frames, ram[ROOM], wrong);
    } else retro_run();
    g_frames++;
}

static void wait_frames(int n, int button) {
    for (int i = 0; i < n; i++) { release_buttons(); press(button); step(); }
}

/* Waits for a story page or a room change to end; taps buttons if it takes long. */
static void wait_until_playing(int limit) {
    for (int i = 0; i < limit && !playing(); i++)
        wait_frames(1, i > 60 && i % 40 < 4 ? (i % 80 < 40 ? CAST : START) : NOTHING);
}

static void find_knight(void) {
    g_x = ram[X_LO] | ram[X_HI] << 8;
    g_y = ram[Y_LO] | ram[Y_HI] << 8;
}

static void toward(int x, int y) { g_x += (g_x < x) - (g_x > x); g_y += (g_y < y) - (g_y > y); }

/* Keeps him from falling out of our hands */
static void hold_up(void) {
    if (ram[STATE] == JUMPING || ram[STATE] == FALLING || ram[STATE] == FLOATING) ram[STATE] = STANDING;
}

/* In the final room the camera only goes up when he is close to the top */
static int top_distance(void) { return ram[ROOM] == ROOM_FINAL ? ram[0x4E] - 8 : 50; }

/* Moves to x,y as fast as the camera can follow, casting, and stays there for `hold` frames.
 * False if the room changed. */
static bool go(int x, int y, int hold) {
    int room = ram[ROOM];
    find_knight();
    for (int i = 0; i < 3000; i++) {
        if (ram[ROOM] != room) return false;
        if (!playing()) { wait_frames(1, NOTHING); continue; }
        int left = cam_x(), top = cam_y(), end_x = ram[LAST_PAGE_X] * 256, end_y = ram[LAST_PAGE_Y] * 256 + 64;
        for (int k = 0; k < 4; k++) {
            int was_x = g_x, was_y = g_y;
            toward(x, y);
            if ((g_x > was_x && g_x - left > 0xA8 && left < end_x) || (g_x < was_x && g_x - left < 0x58 && left > 0)) g_x = was_x;
            if ((g_y > was_y && g_y - top > 140 && top < end_y) || (g_y < was_y && g_y - top < top_distance() && top > 0)) g_y = was_y;
        }
        put_knight(g_x, g_y);
        release_buttons();
        if (i % 16 < 4) press(CAST);
        step();
        if (g_x == x && g_y == y) break;
    }
    for (int i = 0; i < hold; i++) {
        if (ram[ROOM] != room) return false;
        if (playing()) put_knight(x, y);
        wait_frames(1, NOTHING);
    }
    return true;
}

/* ---- things to do ------------------------------------------------------------------------- */

static void start_new_game(void) {
    if (!switch_on()) { fprintf(stderr, "the core does not take this file\n"); exit(2); }
    for (int i = 0; i < 1500 && !(playing() && i > 700); i++) { press_start_at_title(i); step(); }
}

/* Goes through the door at x,y, which must lead to `to`. */
static void door(int x, int y, int to) {
    int from = ram[ROOM];
    wait_until_playing(3000);
    go(x, y, 0);
    for (int i = 0; i < 400 && ram[ROOM] == from; i++) {
        if (playing()) put_knight(x, y);
        release_buttons();
        if (i > 100 && i % 40 < 10) press(i % 80 < 40 ? DOWN : UP);
        step();
    }
    printf("frame %6ld  door %02X -> %02X\n", g_frames, from, ram[ROOM]);
    expect(ram[ROOM] == to, "the door leads somewhere else, or nowhere");
    wait_until_playing(3000);
    wait_frames(40, NOTHING);
}

/* Picks up what is at x,y. */
static void take(int x, int y) {
    wait_until_playing(3000);
    go(x, y, 30);
    go(x, y - 8, 20);
    go(x, y + 8, 20);
    wait_until_playing(4000);
    wait_frames(30, NOTHING);
}

/* Meets a king, who talks for a while. */
static void meet_king(int x, int y, int hold, int after) {
    go(x, y, hold);
    wait_until_playing(4000);
    wait_frames(after, NOTHING);
}

static void now_elsewhere(int from, int after) {
    printf("frame %6ld  way out %02X -> %02X\n", g_frames, from, ram[ROOM]);
    expect(ram[ROOM] != from, "no way out here");
    wait_until_playing(3000);
    wait_frames(after, NOTHING);
}

/* Sinks from x,y, one pixel in so many frames, until the room below is there. */
static void leave_downward(int x, int y, int frames_per_pixel, int limit) {
    int room = ram[ROOM];
    for (int i = 0; i < limit && ram[ROOM] == room; i++) {
        if (playing()) put_knight(x, y + i / frames_per_pixel);
        wait_frames(1, NOTHING);
    }
    now_elsewhere(room, 60);
}

/* Jumps out of the top of the level at x. */
static void leave_upward(int x, int limit) {
    int room = ram[ROOM];
    for (int i = 0; i < limit && ram[ROOM] == room; i++) {
        if (playing()) { put_knight(x, 0x10000 - i % 30); ram[STATE] = JUMPING; }
        wait_frames(1, NOTHING);
    }
    now_elsewhere(room, 100);
}

/* ---- guardians: ram[HITS] counts down to 0 ------------------------------------------------ */

static void guardian_done(const char *name, long since) {
    printf("frame %6ld  %s: %d hits left after %ld frames\n", g_frames, name, ram[HITS], g_frames - since);
    expect(ram[HITS] == 0, name);
}

/* Changes sides every 240 frames. */
static void fight_from_two_sides(int left, int right, int y, int limit) {
    int room = ram[ROOM];
    long since = g_frames;
    for (int i = 0; i < limit && ram[ROOM] == room && ram[HITS]; i++) {
        bool on_right = i / 240 % 2;
        if (playing()) put_knight(on_right ? right : left, y);
        release_buttons();
        if (i % 24 == 20) press(on_right ? FACE_RIGHT : FACE_LEFT);
        if (i % 24 < 8) press(CAST);
        step();
    }
    guardian_done("air guardian", since);
    for (int i = 0; i < 1500 && ram[ROOM] == room; i++) wait_frames(1, NOTHING);
    wait_until_playing(3000);
    wait_frames(30, NOTHING);
}

/* Walks to x like a player, then jumps and casts. */
static void fight_on_foot(int x, int face, int limit) {
    int room = ram[ROOM];
    long since = g_frames;
    for (int i = 0; i < limit && ram[ROOM] == room && ram[HITS]; i++) {
        find_knight();
        release_buttons();
        if (g_x < x - 3) press(FACE_RIGHT);
        else if (g_x > x + 3) press(FACE_LEFT);
        else if (i % 40 < 2) press(face);
        if ((ram[STATE] == STANDING && i % 50 < 4) || (ram[STATE] == JUMPING && i % 50 < 22)) press(JUMP);
        if (i % 14 < 5) press(CAST);
        step();
    }
    guardian_done("water guardian", since);
}

/* Holds him at one spot after the other, as if he stood there, and casts. */
typedef struct { int x, y, face; } spot_t;
static void fight_from_spots(const char *name, const spot_t *spot, int spots, int frames_each) {
    int room = ram[ROOM];
    long since = g_frames;
    for (const spot_t *s = spot; s < spot + spots && ram[HITS] && ram[ROOM] == room; s++) {
        go(s->x, s->y, 0);
        for (int i = 0; i < frames_each && ram[HITS] && ram[ROOM] == room; i++) {
            release_buttons();
            if (playing()) { put_knight(s->x, s->y); hold_up(); ram[SPEED_X] = ram[SPEED_Y] = 0; }
            if (i % 40 >= 37) press(s->face);
            if (i % 40 < 30 && i % 14 < 5) press(CAST);
            step();
        }
    }
    guardian_done(name, since);
}

static int find_enemy(int first_state, int last_state) {
    for (int i = FIRST_ENEMY; i < OBJECTS; i++) if (ram[STATE + i] >= first_state && ram[STATE + i] <= last_state) return i;
    return NOTHING;
}

static void cast_in_bursts(int frame, int face) {
    release_buttons();
    if (frame % 30 >= 28) press(face);
    if (frame % 30 < 26 && frame % 13 < 5) press(CAST);
}

static int within(int v, int low, int high) { return v < low ? low : v > high ? high : v; }

static bool heads_left(void) { return ram[HITS] | ram[HITS + 1] | ram[HITS + 2] | ram[HITS + 3]; }

/* The four elemental heads: stays beside whichever is there. */
static void fight_heads(void) {
    long since = g_frames;
    for (int i = 0; i < 40000 && ram[ROOM] == ROOM_FINAL && heads_left(); i++) {
        int head = find_enemy(HEAD_FIRST, HEAD_LAST), x = 624, y = 740, side = i / 600 % 2 ? 28 : -28;
        if (head != NOTHING) { x = ram[X_LO + head] | ram[X_HI + head] << 8; y = ram[Y_LO + head] | ram[Y_HI + head] << 8; }
        x = within(x + side, 450, 840);
        y = within(y + (i / 300 % 3 - 1) * 10, 200, 755);
        find_knight();
        for (int k = 0; k < 4; k++) {
            int was = g_y;
            toward(x, y);
            if (g_y < was && g_y - cam_y() < top_distance()) g_y = was;
        }
        cast_in_bursts(i, side < 0 ? FACE_RIGHT : FACE_LEFT);
        if (playing()) { put_knight(g_x, g_y); hold_up(); }
        step();
    }
    printf("frame %6ld  the four heads: %s after %ld frames\n", g_frames, heads_left() ? "NOT beaten" : "beaten", g_frames - since);
    expect(!heads_left(), "the four heads");
}

/* Malkil, then the ending runs by itself. He leaves the level at times; the knight waits inside. */
static void fight_malkil(int limit) {
    for (int i = 0; i < limit && word(ram, HANDLER) != CREDITS; i++) {
        if (playing() && ram[ROOM] == ROOM_FINAL) {
            int malkil = NOTHING;
            for (int e = FIRST_ENEMY; e < OBJECTS; e++) if (ram[STATE + e] >= MALKIL) malkil = e;
            if (malkil != NOTHING) {
                int x = within(object_x(ram, malkil), 60, ram[LAST_PAGE_X] * 256 + 200);
                int y = within(object_y(ram, malkil), 40, ram[LAST_PAGE_Y] * 256 + 200);
                find_knight();
                for (int k = 0; k < 3; k++) toward(x - 26, y);
                put_knight(g_x, g_y);
                hold_up();
            }
        }
        cast_in_bursts(i, FACE_RIGHT);
        step();
    }
    expect(word(ram, HANDLER) == CREDITS, "the credits");
}

/* ---- the way through the game ------------------------------------------------------------- */

static void wind_domain(void) {
    take(362, 528); take(836, 368);
    door(976, 968, 0x01); take(40, 464);
    door(48, 40, 0x00);
    take(992, 752);                                     /* the king's golden item */
    go(416, 208, 60); wait_until_playing(3000);
    meet_king(472, 225, 300, 400);                      /* the Eagle king */
    door(992, 816, 0x0C); take(104, 368);
    door(728, 456, 0x02);
    door(65, 40, 0x05); take(48, 208);
    door(472, 200, 0x02);
    door(344, 72, 0x03); take(672, 528);
    door(289, 584, 0x02);
    door(919, 40, 0x04);
    fight_from_two_sides(340, 424, 200, 3000);
    take(160, 144);                                     /* a piece of the IronSword */
    door(223, 200, 0x0F);
}

static void water_domain(void) {
    take(992, 464); take(144, 1104); take(880, 1232);
    door(568, 1224, 0x11); take(176, 1744);
    meet_king(112, 968, 60, 120);                       /* the Frog king */
    door(120, 1992, 0x10);
    door(96, 168, 0x1A); take(96, 144);
    door(728, 208, 0x10);
    go(140, 180, 0); leave_downward(140, 180, 1, 300);
    take(384, 976); take(1296, 432);
    go(700, 8, 0); leave_upward(700, 200);
    go(1800, 206, 0); ram[STATE] = STANDING; wait_frames(30, NOTHING);
    fight_on_foot(1826, FACE_RIGHT, 15000);
    for (int i = 0; i < 2500 && ram[ROOM] == 0x10; i++) wait_frames(1, i > 400 ? FACE_RIGHT : NOTHING);
    if (ram[ROOM] == 0x10) door(2008, 40, 0x1B);
    take(160, 144);
    door(223, 200, 0x13);
}

static void fire_domain(void) {
    take(176, 240);
    door(64, 40, 0x1C); take(448, 1232); take(432, 912);
    door(560, 552, 0x1F); take(304, 712);
    door(288, 712, 0x1C);
    door(400, 488, 0x21);
    meet_king(110, 200, 60, 200);                       /* the Dragon king */
    door(33, 200, 0x1C);
    door(464, 256, 0x20); take(112, 592); take(384, 1232); take(432, 912);
    door(432, 456, 0x25); take(144, 176);
    door(472, 104, 0x20);
    door(800, 1000, 0x26); take(272, 80);
    door(472, 393, 0x20);
    go(830, 1360, 0);
    static const spot_t SPOTS[] = { { 830, 1440, FACE_RIGHT }, { 860, 1440, FACE_RIGHT }, { 830, 1440, FACE_RIGHT },
                                    { 840, 1440, FACE_RIGHT }, { 830, 1440, FACE_RIGHT }, { 940, 1440, FACE_LEFT } };
    fight_from_spots("fire guardian", SPOTS, 6, 1200);
    door(984, 1448, 0x27); take(160, 144);
    door(223, 200, 0x28);
}

static void earth_domain(void) {
    take(368, 576); take(1136, 112); take(1360, 1040);
    door(984, 904, 0x34); take(112, 48);
    door(32, 456, 0x28);
    door(288, 1192, 0x29);
    meet_king(100, 110, 60, 200);                       /* the Bear king */
    door(32, 104, 0x2A);
    take(112, 80); take(432, 80); take(688, 304); take(368, 400); take(560, 848);
    take(208, 944); take(400, 1136); take(400, 1232); take(176, 1392);
    door(216, 1480, 0x2B);
    go(375, 200, 60); wait_until_playing(3000); wait_frames(60, NOTHING);
    static const spot_t SPOTS[] = { { 360, 170, FACE_RIGHT }, { 360, 170, FACE_RIGHT }, { 360, 170, FACE_RIGHT } };
    fight_from_spots("earth guardian", SPOTS, 3, 1500);
    for (int i = 0; i < 1500 && ram[ROOM] == 0x2C; i++) wait_frames(1, NOTHING);
    wait_until_playing(3000); wait_frames(60, NOTHING);
    if (ram[ROOM] == 0x2C) { go(300, 200, 0); leave_downward(300, 200, 2, 200); }
    take(144, 144);
    door(223, 200, 0x2D);
}

static void icefire_mountain(void) {
    take(176, 1520);
    door(144, 40, 0x39); take(1288, 1232);
    door(1357, 40, 0x3A);
    door(105, 8, ROOM_FINAL);
    wait_frames(200, NOTHING);
    go(624, 740, 240);
    fight_heads();
    fight_malkil(20000);
}

int main(int argc, char **argv) {
    if (argc != 2) { fprintf(stderr, "usage: playthrough <upright.nes>\n"); return 2; }
    open_core(argv[1]);
    start_new_game();
    wind_domain();
    water_domain();
    fire_domain();
    earth_domain();
    icefire_mountain();

    printf("frames played: %ld\n", g_frames);
    bool ok = report_view() && !g_failed;
    printf("%s\n", ok ? "PASS" : "FAIL");
    return !ok;
}
