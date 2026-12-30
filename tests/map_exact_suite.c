/* map_exact_suite - checks the tall picture of a transformed Ironsword against
 * the room maps in the ROM itself, instead of measuring brightness.
 *
 * For every live frame it redraws the whole 256x280 view from the maps and
 * compares it with the core's output, pixel by pixel. A repeated ledge, a
 * smear, a seam or a row that is one frame late all show up as wrong pixels.
 * It also checks that every sprite part the game cannot show in its own
 * picture, and only those, are in the extended sprite queue.
 *
 * Build (CORE = nes_vert_v3 source folder, 3.0.2 or newer):
 *   cc -O2 -I$CORE/include -I$CORE/src -o map_exact_suite tests/map_exact_suite.c \
 *      $CORE/src/{axrom,nes_ppu,nes_cpu,nes_apu,nes_vert_ext,sha1}.c
 * Run: ./map_exact_suite "Ironsword (Vert).nes" [frames per room, default 300]
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "libretro_core.c"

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

static void hook(void *cpu, void *ctx) {
    ww_cpu_t *c = cpu; (void)ctx;
    if (!g_warped && g_mapper.active_bank == 0 && c->pc == 0x828A) { c->a = (uint8_t)g_room; g_warped = 1; }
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
        if (g_warped && live() && i > 650) { memset(g_btn, 0, sizeof g_btn); for (int k = 0; k < 30; k++) retro_run(); return live(); }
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

int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "usage: map_exact_suite <transformed.nes> [frames per room]\n"); return 2; }
    FILE *f = fopen(argv[1], "rb"); if (!f) { perror(argv[1]); return 2; }
    g_rom_len = fread(g_rom, 1, sizeof g_rom, f); fclose(f);
    int frames = argc > 2 ? atoi(argv[2]) : 300;
    retro_set_environment(env_cb); retro_set_video_refresh(vid_cb); retro_set_audio_sample_batch(aud_cb);
    retro_set_input_poll(poll_cb); retro_set_input_state(in_cb); retro_init();

    long tf = 0, ext_bad = 0, own_bad = 0, setup_bad = 0, spr_bad = 0, spr_n = 0, blank = 0; int rooms = 0;
    for (int r = 0; r < 0x3F; r++) {
        if (!start_room(r)) { printf("room %02X did not start\n", r); continue; }
        rooms++; srand((unsigned)r + 100u); int hold = 0, dir = 7; long rb = 0;
        for (int i = 0; i < frames; i++) {
            memset(g_btn, 0, sizeof g_btn);
            if (hold-- <= 0) { hold = 30 + rand() % 150; dir = (rand() % 2) ? 7 : 6; }
            g_btn[dir] = 1; if (i % 50 < 25) g_btn[8] = 1; if (i % 70 < 5) g_btn[0] = 1;
            if (rand() % 250 < 6) g_btn[4] = 1; if (rand() % 700 == 0) g_btn[3] = 1;
            const uint8_t *w = g_mapper.wram;
            if (!live() || !(g_vert_ext.ctrl & 1u)) { retro_run(); continue; }
            /* the core now holds everything the next frame will be drawn with */
            int cx = (int)rd16(w, 0x53), cy = (int)rd16(w, 0x55), ph = w[0x41] + 1;
            int max = ph == 1 ? 0 : ph * 256 - 280, top = cy - 60;
            if (top > max) top = max; if (top < 0) top = 0;
            if (g_vert_ext.pad_top != cy - top || g_vert_ext.pad_top + g_vert_ext.pad_bot + PF != 280) setup_bad++;
            if (g_have_nmi) {
                static part_t o[600]; int n = off_parts(g_nmi_ram, o); unsigned q = g_vert_ext.spr_count;
                spr_n += n; if ((unsigned)n != q) spr_bad++;
                else for (int k = 0; k < n; k++) { const nv_ext_spr_t *e = &g_vert_ext.spr_queue[k];
                    if (e->x != o[k].x || e->y != o[k].y || e->tile != o[k].t || e->attr != o[k].a) { spr_bad++; break; } }
            }
            for (int y = 0; y < 280; y++) for (int x = 0; x < 256; x++) {
                int X = cx + x, Y = top + y, t = map_tile(w, X, Y); uint32_t c = 0xFFFFFFFFu;
                if (t >= 0) { int a = 0x1000 + t * 16 + (Y & 7), s = 7 - (X & 7);
                    int v = (g_mapper.chr_ram[a] >> s & 1) | (g_mapper.chr_ram[a + 8] >> s & 1) << 1;
                    c = ww_ppu_nes_color(g_ppu.palette[v ? map_pal(w, X, Y) * 4 + v : 0]); }
                g_want[y * 256 + x] = c;
            }
            int own0 = g_vert_ext.pad_top;
            for (int s = 1; s < 64; s++) g_mapper.oam[s * 4] = 0xFF;   /* compare backgrounds only; the game rewrites these */
            g_vert_ext.spr_count = 0;
            retro_run(); tf++;
            int uni = 1; for (int q = 1; q < 256 * 276 && uni; q++) uni = g_fb[q] == g_fb[0];
            if (uni) { blank++; continue; }                            /* screen switched off while a room loads */
            for (int y = 0; y < 280; y++) for (int x = 0; x < 256; x++)
                if ((g_fb[y * 256 + x] ^ g_want[y * 256 + x]) & 0xFFFFFFu) {
                    if (y >= own0 && y < own0 + PF) own_bad++;         /* the game may change its own picture (boss exit doors) */
                    else { ext_bad++; rb++; }
                }
        }
        if (rb) printf("room %02X: %ld wrong pixels in the added area\n", r, rb);
    }
    int ok = rooms == 0x3F && !ext_bad && !setup_bad && !spr_bad;
    printf("rooms %d/63, frames %ld (%ld blank while loading)\n", rooms, tf, blank);
    printf("added area: %ld wrong pixels; layout errors: %ld; game's own picture: %ld pixels changed by the game\n", ext_bad, setup_bad, own_bad);
    printf("sprites outside the game's picture: %ld parts, %ld frames wrong\n", spr_n, spr_bad);
    printf("%s\n", ok ? "PASS" : "FAIL");
    return ok ? 0 : 1;
}
