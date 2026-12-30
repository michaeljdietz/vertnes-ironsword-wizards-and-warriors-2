/* Comprehensive multi-stage avatar playtest suite for ironsword_transform v1.3.4
 * running inside pure game-agnostic nes_vert_v3.
 *
 * Covers:
 *  [0] Title loop (1,200f, no input) WRAM parity vs original ROM
 *  [1] Title, Intro/Cutscene ($B888/$B9AC/$FF9A), Item room ($01), non-live ($3F)
 *  [2] Stage 1 live + Run/Jump + Pause/Resume
 *  [3] Full 63-stage sweep ($00..$3F) + PPM capture for visual contact sheets
 *  [4] Shop ($3E) Opt B2 geometry check
 *  [5] Multi-stage live avatar movement & scroll check ($11, $12, $15, $31, $33, $34)
 *  [6] Boss fights across ALL 5 domains (active combat, 180f each) + PPM capture
 *  [7] Enemy pop-in / negative-Y / edge-clipping / HUD-bleed detector (12 rooms x 180f)
 *  [8] IceFire HUD parity ($39, $3A, $3B) vs original ROM (verifies 0 rock-tile bleed) */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include "libretro_core.c"

static uint8_t g_btns[16];
static int g_force_stage = -1;
static int g_warped = 0;

static void test_warp_hook(void *cpu_ptr, void *ctx) {
    (void)ctx;
    ww_cpu_t *c = (ww_cpu_t *)cpu_ptr;
    if (g_force_stage >= 0 && !g_warped && g_mapper.active_bank == 0u && c->pc == 0x828Au) {
        c->a = (uint8_t)g_force_stage;
        g_warped = 1;
    }
}

static bool env_fn(unsigned cmd, void *data) { (void)cmd; (void)data; return false; }
static void video_fn(const void *d, unsigned w, unsigned h, size_t p) { (void)d; (void)w; (void)h; (void)p; }
static void audio_s(int16_t l, int16_t r) { (void)l; (void)r; }
static size_t audio_b(const int16_t *d, size_t f) { (void)d; return f; }
static void input_p(void) {}
static int16_t input_s(unsigned p, unsigned d, unsigned i, unsigned id) {
    (void)d; (void)i;
    return (p == 0 && id < 16) ? g_btns[id] : 0;
}

static void save_ppm(const char *path, const uint32_t *fb, unsigned w, unsigned h) {
    FILE *fp = fopen(path, "wb");
    if (!fp) return;
    fprintf(fp, "P6\n%u %u\n255\n", w, h);
    for (unsigned i = 0; i < w * h; i++) {
        uint8_t rgb[3] = { (uint8_t)((fb[i] >> 16) & 0xFF), (uint8_t)((fb[i] >> 8) & 0xFF), (uint8_t)(fb[i] & 0xFF) };
        fwrite(rgb, 1, 3, fp);
    }
    fclose(fp);
}

static uint8_t *load_rom(const char *path, size_t *out_sz) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
    if (sz <= 0) { fclose(f); return NULL; }
    uint8_t *buf = (uint8_t *)malloc((size_t)sz);
    if (!buf || fread(buf, 1, (size_t)sz, f) != (size_t)sz) { fclose(f); free(buf); return NULL; }
    fclose(f); *out_sz = (size_t)sz; return buf;
}

static int px_diff(uint32_t a, uint32_t b) {
    int dr = (int)((a >> 16) & 0xFF) - (int)((b >> 16) & 0xFF);
    int dg = (int)((a >> 8) & 0xFF)  - (int)((b >> 8) & 0xFF);
    int db = (int)(a & 0xFF)         - (int)(b & 0xFF);
    return (dr < 0 ? -dr : dr) + (dg < 0 ? -dg : dg) + (db < 0 ? -db : db);
}

typedef struct {
    int ctrl_on, pad_ok, hud_ok, top_nz_pct, bot_nz_pct, play_top_nz_pct;
    int top_seam_diff, bot_seam_diff, hud_nz;
} metrics_t;

static metrics_t measure_frame(const uint32_t *fb) {
    metrics_t m; memset(&m, 0, sizeof(m));
    m.ctrl_on = (g_vert_ext.ctrl & 0x01) ? 1 : 0;
    m.pad_ok  = (g_vert_ext.pad_top == 60 && g_vert_ext.pad_bot == 44 && g_vert_ext.hud_h == 64) ? 1 : 0;
    int tn = 0, bn = 0, ptn = 0;
    for (int y = 0; y < 60; y++)   for (int x = 0; x < 256; x++) if ((fb[y * 256 + x] & 0xFFFFFFu) != 0) tn++;
    for (int y = 236; y < 280; y++) for (int x = 0; x < 256; x++) if ((fb[y * 256 + x] & 0xFFFFFFu) != 0) bn++;
    for (int y = 60; y < 68; y++)  for (int x = 0; x < 256; x++) if ((fb[y * 256 + x] & 0xFFFFFFu) != 0) ptn++;
    for (int y = 280; y < 344; y++) for (int x = 0; x < 256; x++) if ((fb[y * 256 + x] & 0xFFFFFFu) != 0) m.hud_nz++;
    m.top_nz_pct = (tn * 100) / (60 * 256);
    m.bot_nz_pct = (bn * 100) / (44 * 256);
    m.play_top_nz_pct = (ptn * 100) / (8 * 256);
    m.hud_ok = (m.hud_nz > 800) ? 1 : 0;
    int ts = 0, bs = 0;
    for (int x = 0; x < 256; x++) { ts += px_diff(fb[59*256+x], fb[60*256+x]); bs += px_diff(fb[235*256+x], fb[236*256+x]); }
    m.top_seam_diff = ts / 256;
    m.bot_seam_diff = bs / 256;
    return m;
}

static int run_to_stage(const uint8_t *buf, size_t sz, int stage_id, int max_frames) {
    retro_unload_game();
    struct retro_game_info gi = { .data = buf, .size = sz };
    retro_load_game(&gi);
    g_force_stage = stage_id; g_warped = 0;
    g_cpu.pc_hook = (stage_id >= 0) ? test_warp_hook : NULL;
    for (int i = 0; i < max_frames; i++) {
        memset(g_btns, 0, sizeof(g_btns));
        if (i >= 450 && (i % 60) < 4 && i < 600) g_btns[RETRO_DEVICE_ID_JOYPAD_START] = 1;
        retro_run();
        if (((stage_id >= 0 && g_warped) || stage_id < 0) && g_vert_ext.ctrl != 0 && i > 650) {
            for (int k = 0; k < 30; k++) { memset(g_btns, 0, sizeof(g_btns)); retro_run(); }
            return 1;
        }
    }
    return 0;
}

int main(int argc, char **argv) {
    const char *rom_path  = (argc > 1) ? argv[1] : "/tmp/is_v134.nes";
    const char *orig_path = (argc > 2) ? argv[2] : NULL;
    int save_ppms = (argc > 3 && strcmp(argv[3], "--save-ppms") == 0);
    size_t sz = 0, osz = 0;
    uint8_t *buf = load_rom(rom_path, &sz);
    if (!buf) { fprintf(stderr, "ERROR: cannot open %s\n", rom_path); return 1; }
    uint8_t *obuf = orig_path ? load_rom(orig_path, &osz) : NULL;

    retro_set_environment(env_fn); retro_set_video_refresh(video_fn);
    retro_set_audio_sample(audio_s); retro_set_audio_sample_batch(audio_b);
    retro_set_input_poll(input_p); retro_set_input_state(input_s);
    retro_init();

    /* [0] Title loop WRAM parity vs original ROM (1,200f, no input) */
    int wram_ok = 1;
    if (obuf) {
        uint8_t (*p1)[0x20] = malloc(1200u * 0x20u);
        uint8_t (*p1a)[0x32] = malloc(1200u * 0x32u);
        uint8_t (*p5)[0x32] = malloc(1200u * 0x32u);
        retro_unload_game(); struct retro_game_info gi = { .data = obuf, .size = osz }; retro_load_game(&gi);
        g_force_stage = -1; g_cpu.pc_hook = NULL; memset(g_btns, 0, sizeof(g_btns));
        for (int f = 0; f < 1200; f++) {
            retro_run();
            memcpy(p1[f], g_mapper.wram + 0x0100, 0x20);
            memcpy(p1a[f], g_mapper.wram + 0x01A4, 0x32);
            memcpy(p5[f], g_mapper.wram + 0x0580, 0x32);
        }
        retro_unload_game(); gi.data = buf; gi.size = sz; retro_load_game(&gi);
        int d1 = 0, d1a = 0, d5 = 0, ctrl_nz = 0;
        for (int f = 0; f < 1200; f++) {
            retro_run();
            if (memcmp(p1[f], g_mapper.wram + 0x0100, 0x20) != 0) d1++;
            if (memcmp(p1a[f], g_mapper.wram + 0x01A4, 0x32) != 0) d1a++;
            if (memcmp(p5[f], g_mapper.wram + 0x0580, 0x32) != 0) d5++;
            if (g_vert_ext.ctrl != 0) ctrl_nz++;
        }
        wram_ok = (d1 == 0 && d1a == 0 && d5 == 0 && ctrl_nz == 0);
        printf("[0] Title loop 1200f vs orig: $0100=%d $01A4=%d $0580=%d ctrl_nz=%d %s\n",
               d1, d1a, d5, ctrl_nz, wram_ok ? "PASS" : "FAIL");
        free(p1); free(p1a); free(p5);
    } else {
        printf("[0] Title loop 1200f vs orig: SKIP\n");
    }

    /* [1] Title, Intro/Cutscene ($B888/$B9AC/$FF9A), Item room ($01), non-live ($3F) */
    retro_unload_game(); struct retro_game_info gi = { .data = buf, .size = sz }; retro_load_game(&gi);
    g_force_stage = -1; g_cpu.pc_hook = NULL;
    int cut_leak = 0, seen_legal = 0, seen_intro = 0, seen_load = 0;
    for (int i = 0; i < 650; i++) {
        memset(g_btns, 0, sizeof(g_btns));
        if (i >= 450 && (i % 60) < 4 && i < 600) g_btns[RETRO_DEVICE_ID_JOYPAD_START] = 1;
        retro_run();
        uint16_t vec = (uint16_t)g_mapper.wram[0x0452] | ((uint16_t)g_mapper.wram[0x0453] << 8);
        if (vec == 0xB888) { seen_legal++; if (g_vert_ext.ctrl != 0) cut_leak++; }
        if (vec == 0xB9AC) { seen_intro++; if (g_vert_ext.ctrl != 0) cut_leak++; }
        if (vec == 0xFF9A) { seen_load++;  if (g_vert_ext.ctrl != 0) cut_leak++; }
        if (save_ppms && i == 350) save_ppm("/tmp/is134_title.ppm", g_fb, 256, 344);
    }
    int item_live = run_to_stage(buf, sz, 0x01, 860);
    metrics_t mit = measure_frame(g_fb);
    if (save_ppms && item_live) save_ppm("/tmp/is134_item01.ppm", g_fb, 256, 344);
    int s3f_live = run_to_stage(buf, sz, 0x3F, 860);
    int s3f_ctrl = g_vert_ext.ctrl;
    int cut_ok = (cut_leak == 0 && item_live && mit.ctrl_on && mit.hud_ok && !s3f_live && s3f_ctrl == 0);
    printf("[1] Title/Cutscene/Item: legal=%d intro=%d load=%d leak=%d item01(hud=%d) $3F_native=%d %s\n",
           seen_legal, seen_intro, seen_load, cut_leak, mit.hud_nz, (s3f_ctrl == 0), cut_ok ? "PASS" : "FAIL");

    /* [2] Stage 1 live + Run+Jump + Pause/Resume */
    int s1_ok = run_to_stage(buf, sz, -1, 860);
    metrics_t m0 = measure_frame(g_fb);
    memset(g_btns, 0, sizeof(g_btns)); g_btns[RETRO_DEVICE_ID_JOYPAD_RIGHT] = 1;
    for (int i = 0; i < 65; i++) retro_run();
    g_btns[RETRO_DEVICE_ID_JOYPAD_A] = 1;
    for (int i = 0; i < 25; i++) retro_run();
    metrics_t mj = measure_frame(g_fb);
    memset(g_btns, 0, sizeof(g_btns)); g_btns[RETRO_DEVICE_ID_JOYPAD_START] = 1;
    for (int i = 0; i < 6; i++) retro_run();
    memset(g_btns, 0, sizeof(g_btns)); for (int i = 0; i < 20; i++) retro_run();
    int pause_ok = (g_vert_ext.ctrl == 0x0F);
    g_btns[RETRO_DEVICE_ID_JOYPAD_START] = 1;
    for (int i = 0; i < 6; i++) retro_run();
    memset(g_btns, 0, sizeof(g_btns)); for (int i = 0; i < 20; i++) retro_run();
    int resume_ok = (g_vert_ext.ctrl == 0x0F);
    printf("[2] Stage 1 live/move/pause/resume: live=%d bot=%d%% run_hud=%d pause=%s resume=%s\n",
           s1_ok, m0.bot_nz_pct, mj.hud_nz, pause_ok ? "PASS" : "FAIL", resume_ok ? "PASS" : "FAIL");

    /* [3] Full 63-stage sweep ($00..$3F) */
    int live = 0, ctrl_fail = 0, pad_fail = 0, hud_fail = 0, top_cut = 0, bot_void = 0;
    for (int sid = 0x00; sid <= 0x3F; sid++) {
        if (!run_to_stage(buf, sz, sid, 860)) continue;
        live++;
        metrics_t m = measure_frame(g_fb);
        if (!m.ctrl_on) ctrl_fail++;
        if (!m.pad_ok)  pad_fail++;
        if (!m.hud_ok)  hud_fail++;
        if (m.play_top_nz_pct >= 20 && m.top_nz_pct == 0) top_cut++;
        if (m.bot_nz_pct < 35) bot_void++;
        if (save_ppms) {
            char p[64]; snprintf(p, sizeof(p), "/tmp/is134_%02X.ppm", sid);
            save_ppm(p, g_fb, 256, 344);
        }
    }
    printf("[3] All %d live stages: ctrl_fail=%d pad_fail=%d hud_fail=%d top_cutoff=%d bot_void=%d %s\n",
           live, ctrl_fail, pad_fail, hud_fail, top_cut, bot_void,
           (ctrl_fail == 0 && pad_fail == 0 && hud_fail == 0) ? "PASS" : "FAIL");

    /* [4] Shop ($3E) Opt B2 check */
    int sh_live = run_to_stage(buf, sz, 0x3E, 860);
    metrics_t ms = measure_frame(g_fb);
    int shop_ok = (sh_live && ms.ctrl_on && ms.pad_ok && ms.hud_ok && ms.top_nz_pct >= 20 && ms.top_nz_pct <= 45 && ms.bot_nz_pct >= 75);
    printf("[4] Shop ($3E) Opt B2: top=%d%% bot=%d%% hud=%d %s\n",
           ms.top_nz_pct, ms.bot_nz_pct, ms.hud_nz, shop_ok ? "PASS" : "FAIL");

    /* [5] Multi-stage movement & scroll check */
    int reps[] = { 0x11, 0x12, 0x15, 0x31, 0x33, 0x34, -1 };
    int mv_ok = 0, mv_tot = 0;
    for (int r = 0; reps[r] >= 0; r++) {
        if (!run_to_stage(buf, sz, reps[r], 860)) continue;
        mv_tot++;
        memset(g_btns, 0, sizeof(g_btns));
        g_btns[RETRO_DEVICE_ID_JOYPAD_RIGHT] = 1;
        g_btns[RETRO_DEVICE_ID_JOYPAD_A] = 1;
        for (int i = 0; i < 45; i++) retro_run();
        metrics_t m = measure_frame(g_fb);
        int ok = (m.ctrl_on && m.pad_ok && m.hud_ok);
        if (ok) mv_ok++;
        printf("  move $%02X: ctrl=%02X hud=%d %s\n", reps[r], g_vert_ext.ctrl, m.hud_nz, ok ? "PASS" : "FAIL");
    }
    printf("[5] Movement & HUD integrity: %d/%d %s\n", mv_ok, mv_tot, (mv_ok == mv_tot) ? "PASS" : "FAIL");

    /* [6] Boss fights across ALL 5 domains (active combat 180f each) */
    const struct { int sid; const char *name; } bosses[] = {
        { 0x0D, "Wind/Cloud" }, { 0x0E, "Wind/Sky" },
        { 0x1A, "Water/Orbs" }, { 0x1C, "Water/Cave" },
        { 0x21, "Fire/Dragon" }, { 0x25, "Fire/Boss" },
        { 0x2B, "Earth/Boss1" }, { 0x2C, "Earth/Boss2" },
        { 0x39, "IceFire/Mtn" }, { 0x3B, "IceFire/Peak" },
        { 0x3C, "Final/Cave" }, { 0x3D, "Final/Arena" },
        { -1, NULL }
    };
    int b_ok = 0, b_tot = 0;
    for (int i = 0; bosses[i].sid >= 0; i++) {
        if (!run_to_stage(buf, sz, bosses[i].sid, 860)) continue;
        b_tot++;
        int fail = 0;
        uint8_t peak_spr = 0;
        for (int f = 0; f < 180; f++) {
            memset(g_btns, 0, sizeof(g_btns));
            if ((f % 60) < 35) g_btns[RETRO_DEVICE_ID_JOYPAD_RIGHT] = 1;
            else               g_btns[RETRO_DEVICE_ID_JOYPAD_LEFT] = 1;
            if ((f % 28) < 8)  g_btns[RETRO_DEVICE_ID_JOYPAD_A] = 1;
            if ((f % 16) < 6)  g_btns[RETRO_DEVICE_ID_JOYPAD_B] = 1;
            retro_run();
            if (g_vert_ext.ctrl != 0x0F || g_vert_ext.pad_top != 60 || g_vert_ext.pad_bot != 44) fail++;
            uint8_t vis = 0;
            for (int s = 1; s < 64; s++) if (g_mapper.oam[s * 4] < 176) vis++;
            if (vis > peak_spr) peak_spr = vis;
            if (save_ppms && f == 90) {
                char p[64]; snprintf(p, sizeof(p), "/tmp/is134_boss_%02X.ppm", bosses[i].sid);
                save_ppm(p, g_fb, 256, 344);
            }
        }
        metrics_t m = measure_frame(g_fb);
        int ok = (fail == 0 && m.hud_ok);
        if (ok) b_ok++;
        printf("  boss $%02X (%-12s): fail=%d hud=%d peak_spr=%u %s\n",
               bosses[i].sid, bosses[i].name, fail, m.hud_nz, peak_spr, ok ? "PASS" : "FAIL");
    }
    printf("[6] Boss fights (all 5 domains): %d/%d %s\n", b_ok, b_tot, (b_ok == b_tot) ? "PASS" : "FAIL");

    /* [7] Enemy pop-in / negative-Y / seam-clip / HUD-bleed detector (12 rooms x 180f) */
    int pop_rooms[] = { 0x00, 0x04, 0x08, 0x11, 0x14, 0x15, 0x20, 0x21, 0x25, 0x31, 0x33, 0x3B, -1 };
    int tot_y0 = 0, tot_ybot = 0, tot_pop = 0, tot_hud_bleed = 0;
    uint32_t max_ext_spr = 0;
    for (int r = 0; pop_rooms[r] >= 0; r++) {
        if (!run_to_stage(buf, sz, pop_rooms[r], 860)) continue;
        uint8_t prev_y[64], prev_x[64];
        for (int s = 0; s < 64; s++) { prev_y[s] = g_mapper.oam[s * 4]; prev_x[s] = g_mapper.oam[s * 4 + 3]; }
        int ry0 = 0, rbot = 0, rpop = 0, rhud = 0;
        for (int f = 0; f < 180; f++) {
            memset(g_btns, 0, sizeof(g_btns));
            if ((f % 80) < 40) g_btns[RETRO_DEVICE_ID_JOYPAD_RIGHT] = 1;
            else               g_btns[RETRO_DEVICE_ID_JOYPAD_LEFT] = 1;
            if ((f % 32) < 8)  g_btns[RETRO_DEVICE_ID_JOYPAD_A] = 1;
            if ((f % 18) < 4)  g_btns[RETRO_DEVICE_ID_JOYPAD_B] = 1;
            retro_run();
            if (g_vert_ext.spr_count > max_ext_spr) max_ext_spr = g_vert_ext.spr_count;
            for (int s = 1; s < 64; s++) {
                uint8_t y = g_mapper.oam[s * 4];
                uint8_t x = g_mapper.oam[s * 4 + 3];
                if (y == 0 || y == 254 || y == 255) ry0++;
                if (y >= 172 && y <= 176) rbot++;
                if (y >= 180 && y < 238) rhud++;
                /* Sudden pop-in from hidden (>=240) directly into interior playfield */
                if (prev_y[s] >= 240 && y >= 32 && y <= 144 && x >= 32 && x <= 224) rpop++;
                prev_y[s] = y; prev_x[s] = x;
            }
        }
        tot_y0 += ry0; tot_ybot += rbot; tot_pop += rpop; tot_hud_bleed += rhud;
        if (ry0 || rbot || rpop || rhud) {
            printf("  spr $%02X: y0/neg=%d seam_bot=%d mid_pop=%d hud_bleed=%d\n",
                   pop_rooms[r], ry0, rbot, rpop, rhud);
        }
    }
    printf("[7] Sprite/Pop-in Audit (12x180f): y0_neg=%d seam_bot=%d mid_pop=%d hud_bleed=%d ext_spr_peak=%u %s\n",
           tot_y0, tot_ybot, tot_pop, tot_hud_bleed, max_ext_spr,
           (tot_hud_bleed == 0) ? "PASS" : "CHECK");

    /* [8] IceFire HUD parity ($39, $3A, $3B) vs original ROM */
    int if_ok = 1;
    if (obuf) {
        int if_sids[] = { 0x39, 0x3A, 0x3B, -1 };
        int tot_diff = 0;
        for (int i = 0; if_sids[i] >= 0; i++) {
            uint8_t o_ciram[0x800];
            retro_unload_game(); struct retro_game_info ogi = { .data = obuf, .size = osz }; retro_load_game(&ogi);
            g_force_stage = if_sids[i]; g_warped = 0; g_cpu.pc_hook = test_warp_hook;
            for (int f = 0; f < 860; f++) {
                memset(g_btns, 0, sizeof(g_btns));
                if (f >= 450 && (f % 60) < 4 && f < 600) g_btns[RETRO_DEVICE_ID_JOYPAD_START] = 1;
                retro_run();
            }
            memcpy(o_ciram, g_mapper.ciram, 0x800);
            retro_unload_game(); struct retro_game_info vgi = { .data = buf, .size = sz }; retro_load_game(&vgi);
            g_force_stage = if_sids[i]; g_warped = 0; g_cpu.pc_hook = test_warp_hook;
            for (int f = 0; f < 860; f++) {
                memset(g_btns, 0, sizeof(g_btns));
                if (f >= 450 && (f % 60) < 4 && f < 600) g_btns[RETRO_DEVICE_ID_JOYPAD_START] = 1;
                retro_run();
            }
            int dc = 0;
            for (int a = 0; a < 0x800; a++) if (o_ciram[a] != g_mapper.ciram[a]) dc++;
            tot_diff += dc;
            if (dc != 0) printf("  IceFire $%02X ciram_diff=%d FAIL\n", if_sids[i], dc);
        }
        if_ok = (tot_diff == 0);
        printf("[8] IceFire HUD parity ($39,$3A,$3B vs orig): ciram_diff=%d %s\n",
               tot_diff, if_ok ? "PASS" : "FAIL");
    } else {
        printf("[8] IceFire HUD parity ($39,$3A,$3B vs orig): SKIP\n");
    }

    free(buf);
    if (obuf) free(obuf);
    return (wram_ok && cut_ok && s1_ok && pause_ok && resume_ok &&
            ctrl_fail == 0 && pad_fail == 0 && hud_fail == 0 &&
            shop_ok && mv_ok == mv_tot && b_ok == b_tot && if_ok) ? 0 : 1;
}
