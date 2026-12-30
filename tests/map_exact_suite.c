/* map_exact_suite - checks the tall picture of a transformed Ironsword against
 * the room maps in the ROM itself, instead of measuring brightness.
 *
 * For every live frame it redraws the whole 256x280 view from the maps and
 * compares it with the core's output, pixel by pixel. A repeated ledge, a
 * smear, a seam or a row that is one frame late all show up as wrong pixels.
 * It also checks that every sprite part the game cannot show in its own
 * picture, and only those, are in the extended sprite queue; that the score
 * display is intact in every frame; and, if the original ROM is given, that the
 * game's memory stays identical to the original's while the added code is
 * charged no time (this is what catches overwritten sound or inventory data).
 *
 * Build (CORE = nes_vert_v3 source folder, 3.0.2 or newer):
 *   cc -O2 -I$CORE/include -I$CORE/src -o map_exact_suite tests/map_exact_suite.c \
 *      $CORE/src/{axrom,nes_ppu,nes_cpu,nes_apu,nes_vert_ext,sha1}.c
 * Run: ./map_exact_suite "Ironsword (Vert).nes" ["Ironsword (U).nes"] [frames per room, default 300]
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "libretro_core.c"
#include "../spawn_patches.h"

#define PF 177                         /* lines of the game's own picture */
static uint8_t  g_btn[16], g_rom[600000], g_nmi_ram[2048];
static size_t   g_rom_len;
static int      g_room, g_warped, g_have_nmi;
static uint32_t g_want[256 * 280];

static bool env_cb(unsigned c, void *d) { (void)c; (void)d; return false; }
static void vid_cb(const void *d, unsigned w, unsigned h, size_t p) { (void)d; (void)w; (void)h; (void)p; }
static size_t aud_cb(const int16_t *d, size_t f) { (void)d; return f; }
static void poll_cb(void) { }
static int16_t in_cb(unsigned p, unsigned d, unsigned i, unsigned id) { (void)d; (void)i; return (p == 0 && id < 16) ? g_btn[id] : 0; }

static int g_put, g_putx, g_puty;       /* player position to apply at the game's camera step */
static int g_refund, g_was_in; static uint64_t g_last;
static long g_spawns, g_spawns_seen;    /* enemies made by the spawners; inside the tall view */

/* At the end of a spawner X is the new enemy's slot. It must be out of sight. */
static void check_spawn(const ww_cpu_t *c) {
    static const struct { int bank; uint16_t rts; } END[] = { { 0, 0xF42B }, { 0, 0xF46E }, { 4, 0xFA27 }, { 4, 0xFA6A }, { 0, 0xAA60 } };
    for (size_t i = 0; i < sizeof END / sizeof *END; i++) {
        if (c->pc != END[i].rts || g_mapper.active_bank != END[i].bank) continue;
        const uint8_t *w = g_mapper.wram;
        int x = (int16_t)(w[0x213 + c->x] | w[0x226 + c->x] << 8) - (w[0x53] | w[0x54] << 8);
        int y = (int16_t)(w[0x24C + c->x] | w[0x25F + c->x] << 8) - (w[0x55] | w[0x56] << 8) + g_vert_ext.pad_top;
        g_spawns++;
        if (x > -16 && x < 256 && y > -16 && y < 280) g_spawns_seen++;
    }
}

static void hook(void *cpu, void *ctx) {
    ww_cpu_t *c = cpu; (void)ctx;
    check_spawn(c);
    if (g_refund) {                      /* give back the time spent in the added code */
        int in = g_mapper.active_bank >= 8 || (g_mapper.active_bank == 0 && ((c->pc >= 0xFF54 && c->pc < 0xFF80) || c->pc == 0xFFE3));
        if (g_was_in) c->cycles = g_last;
        g_last = c->cycles; g_was_in = in;
    }
    if (!g_warped && g_mapper.active_bank == 0 && c->pc == 0x828A) { c->a = (uint8_t)g_room; g_warped = 1; }
    if (g_put && c->pc == 0xEEEF && g_mapper.active_bank == 0) {
        /* start of the game's camera routine: it scrolls by how far the player moved this frame */
        uint8_t *w = g_mapper.wram; g_put = 0;
        w[0x213] = (uint8_t)g_putx; w[0x226] = (uint8_t)(g_putx >> 8); w[0x24C] = (uint8_t)g_puty; w[0x25F] = (uint8_t)(g_puty >> 8);
    }
    if (c->pc == 0xFFDD) { memcpy(g_nmi_ram, g_mapper.wram, 2048); g_have_nmi = 1; } /* what the runtime sees */
}
static int live(void) { const uint8_t *w = g_mapper.wram; return w[0x452] == 0x66 && w[0x453] == 0xBA && w[0x700] == 175; }

static int start_room(int r) {
    struct retro_game_info g; memset(&g, 0, sizeof g); g.data = g_rom; g.size = g_rom_len;
    if (!retro_load_game(&g)) return 0;
    g_cpu.pc_hook = hook; g_room = r; g_warped = 0;
    for (int i = 0; i < 1500; i++) {
        memset(g_btn, 0, sizeof g_btn);
        if (i >= 450 && i < 600 && i % 60 < 4) g_btn[RETRO_DEVICE_ID_JOYPAD_START] = 1;
        retro_run();
        if (g_warped && live() && g_mapper.wram[0x42] == r) { memset(g_btn, 0, sizeof g_btn); return 1; }
    }
    return 0;
}

static unsigned rd16(const uint8_t *w, unsigned z) { return w[z] | (unsigned)w[z + 1] << 8; }
static uint8_t  b5(unsigned a) { return g_mapper.prg_rom[5u * 32768u + (a & 0x7FFFu)]; }
static unsigned b5w(unsigned a) { return b5(a) | (unsigned)b5(a + 1u) << 8; }

/* Tile of the map at pixel X,Y; -1 outside. Rows below a one-page room are read
 * from the expansion table the transformer put into bank 8. */
static int map_tile(const uint8_t *w, int X, int Y) {
    int pw = w[0x40] + 1, ph = w[0x41] + 1, ext = 0, trow = (Y >> 3) & 3; unsigned id;
    if (X < 0 || X >= pw * 256 || Y < 0) return -1;
    if (Y >= ph * 256) { if (ph > 1 || Y >= 280) return -1; ext = 1; }
    if (ext) {
        const uint8_t *b8 = g_mapper.prg_rom + 8u * 32768u;
        unsigned t = b8[0x05D8 + w[0x42] * 2] | (unsigned)b8[0x05D9 + w[0x42] * 2] << 8;
        if (t == 0) return -1;
        id = b8[(t & 0x7FFFu) + (unsigned)(X >> 5)];
        if (w[0x42] == 0x3E) trow = 3;
    } else {
        unsigned pg = b5(rd16(w, 0x31) + (unsigned)((Y >> 8) * pw + (X >> 8)));
        id = b5(b5w(rd16(w, 0x33) + pg * 2u) + (unsigned)(((Y >> 5) & 7) * 8 + ((X >> 5) & 7)));
    }
    return b5(b5w(rd16(w, 0x35) + id * 2u) + (unsigned)(trow * 4 + ((X >> 3) & 3)));
}
static int map_pal(const uint8_t *w, int X, int Y) {
    int nr = (Y - 64) >> 3;                                    /* row in the tile map of a one-page room */
    if (w[0x42] != 0x21 && w[0x42] != 0x3E) return 0;
    if (nr < 0)   return w[0x42] == 0x3E ? 2 : 1;
    if (nr >= 24) return 1;
    return g_mapper.ciram[0x3C0 + (nr >> 2) * 8 + ((X >> 5) & 7)] >> (((nr & 2) ? 4 : 0) + (((X >> 3) & 2) ? 2 : 0)) & 3;
}

static uint8_t b1(unsigned a) { return g_mapper.prg_rom[32768u + (a & 0x7FFFu)]; }
typedef struct { int x, y; uint8_t t, a; } part_t;
/* sprite parts outside the game's own picture, from the game's layout tables */
static int off_parts(const uint8_t *w, part_t *o) {
    int n = 0, cx = (int)rd16(w, 0x53), cy = (int)rd16(w, 0x55);
    for (int s = 18; s >= 0; s--) {
        int dx = (int16_t)((w[0x213 + s] | w[0x226 + s] << 8) - cx), dy = (int16_t)((w[0x24C + s] | w[0x25F + s] << 8) - cy);
        int f = w[0x30A + s], own = dy >= -64 && dy < 256, lo, hi, or_ = 0;
        if (!w[0x2BE + s] || f == 0xFF || dx < -64 || dx >= 320 || dy < -160 || dy >= 352) continue;
        if (s == 0) { dy += (int8_t)w[0xCC]; or_ = w[0xF5]; }
        int cls = b1(0x8A8Cu + w[0x42]);
        if (s == 0 || (s >= 11 && cls == 0)) { lo = 0xA93D; hi = 0xAA3C; }
        else if (s < 3)  { lo = 0xB113; hi = 0xB142; }
        else if (s < 11) { lo = 0xAEED; hi = 0xAFBF; }
        else if (cls & 0x80) { lo = 0xACF3; hi = 0xADF0; } else { lo = 0xAB3B; hi = 0xAC17; }
        unsigned p = b1((unsigned)(lo + f)) | (unsigned)b1((unsigned)(hi + f)) << 8;
        int flip = (w[0x2D1 + s] & 1) ? 0x40 : 0;
        for (int j = 0, c = b1(p); j < c; j++) {
            int px = (int8_t)b1(p + 1u + (unsigned)j * 4u), py = (int8_t)b1(p + 2u + (unsigned)j * 4u);
            if (flip) px = (int8_t)-px;
            px += dx; py += dy;
            if (px < 0 || px > 255 || (own && py >= 0 && py < 247)) continue;
            o[n].x = px; o[n].y = py + 1; o[n].t = b1(p + 3u + (unsigned)j * 4u);
            o[n++].a = (uint8_t)((b1(p + 4u + (unsigned)j * 4u) ^ flip) | or_);
        }
    }
    return n;
}


static long hud_bad, tf, ext_bad, own_bad, setup_bad, spr_bad, spr_n, blank;
static long seen[0x40];                /* checked frames per room */
static int  seen_top[0x40], seen_bot[0x40];

/* Checks the picture of the next frame, then runs it. Returns wrong pixels in the added area. */
static long check_frame(void) {
    const uint8_t *w = g_mapper.wram; long bad = 0;
    if (!live() || !(g_vert_ext.ctrl & 1u)) { retro_run(); return 0; }
    /* the core now holds everything the next frame will be drawn with */
    int room = w[0x42] & 0x3F, cx = (int)rd16(w, 0x53), cy = (int)rd16(w, 0x55), ph = w[0x41] + 1;
    int max = ph == 1 ? 0 : ph * 256 - 280, top = cy - 60;
    if (top > max) top = max;
    if (top < 0) top = 0;
    if (g_vert_ext.pad_top != cy - top || g_vert_ext.pad_top + g_vert_ext.pad_bot + PF != 280) setup_bad++;
    if (g_have_nmi) {
        static part_t o[600]; int n = off_parts(g_nmi_ram, o); unsigned q = g_vert_ext.spr_count;
        if (n > (int)NV_EXT_SPR_MAX) n = (int)NV_EXT_SPR_MAX;
        spr_n += n;
        if ((unsigned)n != q) spr_bad++;
        else for (int k = 0; k < n; k++) {
            const nv_ext_spr_t *e = &g_vert_ext.spr_queue[k];
            if (e->x != o[k].x || e->y != o[k].y || e->tile != o[k].t || e->attr != o[k].a) { spr_bad++; break; }
        }
    }
    for (int y = 0; y < 280; y++) for (int x = 0; x < 256; x++) {
        int X = cx + x, Y = top + y, t = map_tile(w, X, Y); uint32_t c = 0xFFFFFFFFu;
        if (t >= 0) {
            int a = 0x1000 + t * 16 + (Y & 7), sh = 7 - (X & 7);
            int v = (g_mapper.chr_ram[a] >> sh & 1) | (g_mapper.chr_ram[a + 8] >> sh & 1) << 1;
            c = ww_ppu_nes_color(g_ppu.palette[v ? map_pal(w, X, Y) * 4 + v : 0]);
        }
        g_want[y * 256 + x] = c;
    }
    /* compare backgrounds only: draw the frame's tall picture again without sprites */
    int own0 = g_vert_ext.pad_top; static uint32_t plain[NV_MAX_W * NV_MAX_H];
    static nv_ext_state_t v; static ww_axrom_t m; v = g_vert_ext; m = g_mapper; v.spr_count = 0;
    for (int s = 0; s < 64; s++) m.oam[s * 4] = 0xFF;
    ww_ppu_t p = g_ppu;
    retro_run(); tf++; seen[room]++;
    if (top == 0) seen_top[room] = 1;
    if (top == max) seen_bot[room] = 1;
    if (!live()) return 0;             /* the room ended during this frame */
    /* the score display's lettering: a scrambled split loses it */
    int hud = 0;
    for (int y = 184; y < 240; y++) for (int x = 0; x < 40; x++) hud += (g_native_fb[y * 256 + x] & 0xFFFFFFu) != 0;
    int uni = 1; for (int q = 1; q < 256 * 200 && uni; q++) uni = g_native_fb[q] == g_native_fb[0];
    if (uni) { blank++; return 0; }    /* screen switched off while a room loads */
    if (hud < 250 || hud > 1400) hud_bad++;
    nes_vert_ext_compose(&v, &p, &m, g_native_fb, plain);
    for (int y = 0; y < 280; y++) for (int x = 0; x < 256; x++)
        if ((plain[y * 256 + x] ^ g_want[y * 256 + x]) & 0xFFFFFFu) {
            if (y >= own0 && y < own0 + PF) own_bad++;   /* the game may change its own picture (boss exit doors) */
            else { ext_bad++; bad++; }
        }
    return bad;
}

static void setup(const char *rom) {
    FILE *f = fopen(rom, "rb"); if (!f) { perror(rom); exit(2); }
    g_rom_len = fread(g_rom, 1, sizeof g_rom, f); fclose(f);
    retro_set_environment(env_cb); retro_set_video_refresh(vid_cb); retro_set_audio_sample_batch(aud_cb);
    retro_set_input_poll(poll_cb); retro_set_input_state(in_cb); retro_init();
}

/* Moves the player to a map position during the next frame; the game's own camera follows. */
static void put_player(int x, int y) { g_putx = x; g_puty = y; g_put = 1; }

#ifndef SUITE_NO_MAIN
#define EDGE_TRIES 9
static int g_px[2];                    /* where the walk has put the player */
static void player_pos(void) {
    const uint8_t *w = g_mapper.wram;
    g_px[0] = w[0x213] | w[0x226] << 8; g_px[1] = w[0x24C] | w[0x25F] << 8;
}

/* Walks the player to x,y and checks every frame. At most 4 pixels per frame, and no
 * further from the middle of the picture than needed to make the camera follow, so the
 * game's own scrolling keeps up. That distance differs, so it grows while nothing moves.
 * Returns 0 if the room was left on the way. */
static int walk_to(int room, int x, int y, long *wrong) {
    const uint8_t *w = g_mapper.wram;
    int to[2] = { x, y }, still = 0, slack = 0, old[4] = { -1, -1, -1, -1 };
    memset(g_btn, 0, sizeof g_btn);
    for (int i = 0; i < 9000 && still < 60; i++) {
        if (w[0x42] != room) return 0;
        int cam[2] = { (int)rd16(w, 0x53), (int)rd16(w, 0x55) }, end[2] = { w[0x40] * 256, w[0x41] * 256 + 72 };
        static const int lo[2] = { 0x58, 50 }, hi[2] = { 0xA8, 140 };
        for (int k = 0; k < 4; k++) for (int a = 0; a < 2; a++) {
            int n = g_px[a] + (g_px[a] < to[a]) - (g_px[a] > to[a]);
            if (n > g_px[a] && n - cam[a] > hi[a] + slack && cam[a] < end[a]) continue;
            if (n < g_px[a] && n - cam[a] < lo[a] - slack && cam[a] > 0) continue;
            g_px[a] = n;
        }
        int now[4] = { g_px[0], g_px[1], cam[0], cam[1] };
        int there = g_px[0] == x && g_px[1] == y;
        if (now[2] != old[2] || now[3] != old[3]) slack = 0;     /* the camera follows again */
        else if (!there && still > 2 && slack < 40) slack++;
        still = memcmp(now, old, sizeof now) ? 0 : still + 1; memcpy(old, now, sizeof now);
        if (there && still >= 20) break;
        put_player(g_px[0], g_px[1]); *wrong += check_frame();
    }
    return w[0x42] == room;
}

/* Random play on both ROMs, comparing the 2KB of work RAM after every frame. */
static long compare_memory(const char *orig, const char *vert, int frames, long *total) {
    static uint8_t rom[2][600000], log_[4000][2048]; size_t len[2]; const char *path[2] = { orig, vert }; long diff = 0;
    for (int k = 0; k < 2; k++) { FILE *f = fopen(path[k], "rb"); if (!f) { perror(path[k]); exit(2); } len[k] = fread(rom[k], 1, sizeof rom[k], f); fclose(f); }
    /* the one wanted difference: enemies and items start farther away */
    if (!apply_spawn_patches(rom[0] + 16)) { fprintf(stderr, "%s: not the original game\n", orig); exit(2); }
    if (frames > 4000) frames = 4000;
    for (int r = 0; r < 0x3F; r++) {
        long first = -1, addr = 0;
        for (int k = 0; k < 2; k++) {
            memcpy(g_rom, rom[k], len[k]); g_rom_len = len[k]; g_refund = 1; g_was_in = 0;
            if (!start_room(r)) continue;
            srand((unsigned)r + 3u); int hold = 0, dir = 7;
            for (int i = 0; i < frames; i++) {
                memset(g_btn, 0, sizeof g_btn);
                if (hold-- <= 0) { hold = 30 + rand() % 150; dir = (rand() % 2) ? 7 : 6; }
                g_btn[dir] = 1;
                if (i % 50 < 25) g_btn[8] = 1;
                if (i % 70 < 5) g_btn[0] = 1;
                if (rand() % 250 < 6) g_btn[4] = 1;
                if (rand() % 700 == 0) g_btn[3] = 1;
                retro_run();
                if (k == 0) { memcpy(log_[i], g_mapper.wram, 2048); continue; }
                (*total)++; int d = 0;
                for (int a = 0; a < 2048; a++) {
                    if (log_[i][a] == g_mapper.wram[a]) continue;
                    if ((a >= 0x05 && a <= 0x17) || (a >= 0x100 && a < 0x200) || (a >= 0x447 && a <= 0x44E)) continue; /* scratch, stack, redraw key */
                    if (a == 0x702 || a == 0x703 || (r == 0x10 && a >= 0x704 && a <= 0x723)) continue;                /* hidden sprites */
                    if (first < 0) { first = i; addr = a; }
                    d = 1;
                }
                diff += d;
            }
        }
        if (first >= 0) printf("room %02X: memory differs from the original at frame %ld, $%03lX\n", r, first, addr);
    }
    g_refund = 0; memcpy(g_rom, rom[1], len[1]); g_rom_len = len[1];
    return diff;
}

int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "usage: map_exact_suite <transformed.nes> [original.nes] [frames per room]\n"); return 2; }
    const char *orig = argc > 2 && atoi(argv[2]) == 0 ? argv[2] : NULL;
    int frames = argc > (orig ? 3 : 2) ? atoi(argv[orig ? 3 : 2]) : 300, missing = 0;
    long mem_n = 0, mem_bad = 0;
    setup(argv[1]);
    if (orig) mem_bad = compare_memory(orig, argv[1], frames, &mem_n);
    for (int r = 0; r < 0x3F; r++) {
        long rb = 0;
        /* 1. random play */
        if (!start_room(r)) { printf("room %02X did not start\n", r); missing++; continue; }
        srand((unsigned)r + 100u); int hold = 0, dir = 7;
        for (int i = 0; i < frames; i++) {
            memset(g_btn, 0, sizeof g_btn);
            if (hold-- <= 0) { hold = 30 + rand() % 150; dir = (rand() % 2) ? 7 : 6; }
            g_btn[dir] = 1;
            if (i % 50 < 25) g_btn[8] = 1;
            if (i % 70 < 5) g_btn[0] = 1;
            if (rand() % 250 < 6) g_btn[4] = 1;
            if (rand() % 700 == 0) g_btn[3] = 1;
            rb += check_frame();
        }
        /* 2. along the top edge and the bottom edge of the whole map */
        if (!start_room(r)) { missing++; continue; }
        int pw = (g_mapper.wram[0x40] + 1) * 256, ph = (g_mapper.wram[0x41] + 1) * 256;
        player_pos();
        /* The shop and the dragon room mix colour sets that only fit the floor view the player can reach. */
        int flat = r == 0x21 || r == 0x3E, yt = flat ? g_px[1] : 24, yb = flat ? g_px[1] : ph - 24;
        int leg[4][2] = { { 24, yt }, { pw - 24, yt }, { pw - 24, yb }, { 24, yb } };
        for (int l = 0; l < 4 && walk_to(r, leg[l][0], leg[l][1], &rb); l++) { }
        /* 3. a door on the way ends the room early: come back and go straight up or down at
         *    other places until both edges have been seen */
        for (int t = 0; t < 2 * EDGE_TRIES; t++) {
            int bottom = t & 1, x = 24 + (pw - 48) * (t / 2) / (EDGE_TRIES - 1);
            if (bottom ? seen_bot[r] : seen_top[r]) continue;
            if (!start_room(r)) break;
            player_pos();
            if (walk_to(r, x, g_px[1], &rb)) walk_to(r, x, bottom ? yb : yt, &rb);
        }
        if (rb) printf("room %02X: %ld wrong pixels in the added area\n", r, rb);
        if (!seen[r] || !seen_top[r] || !seen_bot[r]) { printf("room %02X: frames %ld, top %s, bottom %s\n", r, seen[r], seen_top[r] ? "seen" : "NOT SEEN", seen_bot[r] ? "seen" : "NOT SEEN"); missing++; }
    }
    int ok = !missing && !g_spawns_seen && g_spawns && !ext_bad && !setup_bad && !spr_bad && !hud_bad && !mem_bad;
    printf("rooms fully covered %d/63, frames %ld (%ld blank while loading)\n", 63 - missing, tf, blank);
    printf("added area: %ld wrong pixels; layout errors: %ld; game's own picture: %ld pixels changed by the game\n", ext_bad, setup_bad, own_bad);
    printf("sprites outside the game's picture: %ld parts, %ld frames wrong\n", spr_n, spr_bad);
    printf("enemies created in view: %ld of %ld\n", g_spawns_seen, g_spawns);
    printf("score display broken: %ld frames\n", hud_bad);
    if (orig) printf("memory identical to the original: %ld of %ld frames\n", mem_n - mem_bad, mem_n);
    printf("%s\n", ok ? "PASS" : "FAIL");
    return ok ? 0 : 1;
}
#endif
