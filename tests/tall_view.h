/* What the tall view has to look like, worked out from the maps and tables in the ROM, and
 * check_frame(), which compares it with what the core shows. */

enum { TALL_H = 280, GAME_H = 177, BLANK = -1 };

static struct {
    long frames, blank;             /* checked; screen off while a room loads */
    long added_pixels, game_pixels; /* wrong in the added part; changed by the game in its own part */
    long layout, status;            /* frames with a wrong position; with a broken status bar */
    long parts, part_frames;        /* sprite parts outside the game's picture; frames with wrong ones */
    long in_room[ROOMS + 1];
    bool top[ROOMS + 1], bottom[ROOMS + 1];     /* has the end of the map been on screen? */
} g_result;

static uint8_t  rom(unsigned bank, unsigned a) { return g_mapper.prg_rom[bank * 0x8000u + (a & 0x7FFFu)]; }
static unsigned rom_word(unsigned bank, unsigned a) { return rom(bank, a) | (unsigned)rom(bank, a + 1) << 8; }

/* The level's tile at pixel x,y. Below a one-page room comes the extra floor from bank 8. */
static int level_tile(int x, int y) {
    int pages_x = ram[LAST_PAGE_X] + 1, pages_y = ram[LAST_PAGE_Y] + 1, room = ram[ROOM], row = (y >> 3) & 3;
    unsigned block;
    if (x < 0 || x >= pages_x * 256 || y < 0) return BLANK;
    if (y < pages_y * 256) {
        unsigned page = rom(5, word(ram, PAGE_GRID) + (unsigned)((y >> 8) * pages_x + (x >> 8)));
        block = rom(5, rom_word(5, word(ram, PAGE_TABLE) + page * 2) + (unsigned)(((y >> 5) & 7) * 8 + ((x >> 5) & 7)));
    } else {
        unsigned floor = rom_word(8, 0x85D8u + (unsigned)room * 2);
        if (pages_y > 1 || y >= TALL_H || !floor) return BLANK;
        block = rom(8, floor + (unsigned)(x >> 5));
        if (room == ROOM_SHOP) row = 3;
    }
    return rom(5, rom_word(5, word(ram, BLOCK_TABLE) + block * 2) + (unsigned)(row * 4 + ((x >> 3) & 3)));
}

/* Color set: always 0, but for two rooms that keep theirs in the tile map's attributes. */
static int level_colors(int x, int y) {
    int room = ram[ROOM], row = (y - 64) >> 3;
    if (room != ROOM_DRAGON && room != ROOM_SHOP) return 0;
    if (row < 0) return room == ROOM_SHOP ? 2 : 1;
    if (row >= 24) return 1;
    int shift = (row & 2 ? 4 : 0) + ((x >> 3) & 2 ? 2 : 0);
    return g_mapper.ciram[0x3C0 + (row >> 2) * 8 + ((x >> 5) & 7)] >> shift & 3;
}

static uint32_t level_pixel(int x, int y) {
    int tile = level_tile(x, y);
    if (tile == BLANK) return 0xFFFFFFFFu;
    int a = 0x1000 + tile * 16 + (y & 7), bit = 7 - (x & 7);
    int v = (g_mapper.chr_ram[a] >> bit & 1) | (g_mapper.chr_ram[a + 8] >> bit & 1) << 1;
    return ww_ppu_nes_color(g_ppu.palette[v ? level_colors(x, y) * 4 + v : 0]);
}

/* Which of the game's tables (low, high address bytes) holds an object's looks */
static unsigned layout_of(const uint8_t *m, int object) {
    unsigned set = rom(1, 0x8A8Cu + m[ROOM]), lo, hi;
    if (object == KNIGHT || (object >= FIRST_ENEMY && set == 0)) { lo = 0xA93D; hi = 0xAA3C; }
    else if (object < FIRST_ITEM)  { lo = 0xB113; hi = 0xB142; }
    else if (object < FIRST_ENEMY) { lo = 0xAEED; hi = 0xAFBF; }
    else if (set & 0x80)           { lo = 0xACF3; hi = 0xADF0; }
    else                           { lo = 0xAB3B; hi = 0xAC17; }
    return rom(1, lo + m[LOOK + object]) | (unsigned)rom(1, hi + m[LOOK + object]) << 8;
}

/* The sprite parts the game leaves out because they are above or below its own picture */
static int parts_left_out(const uint8_t *m, nv_ext_spr_t *out) {
    int n = 0;
    for (int i = OBJECTS - 1; i >= 0; i--) {
        int x = (int16_t)(object_x(m, i) - (int)word(m, CAM_X)), y = (int16_t)(object_y(m, i) - (int)word(m, CAM_Y));
        bool game_draws = y >= -64 && y < 256;
        if (!m[STATE + i] || m[LOOK + i] == 0xFF || x < -64 || x >= 320 || y < -160 || y >= 352) continue;
        if (i == KNIGHT) y += (int8_t)m[BOB];
        int extra = i == KNIGHT ? m[BLINK] : 0, mirror = m[MIRROR + i] & 1 ? 0x40 : 0;
        unsigned layout = layout_of(m, i);
        for (unsigned count = rom(1, layout), p = layout + 1; count--; p += 4) {
            int dx = (int8_t)rom(1, p), dy = (int8_t)rom(1, p + 1);
            int px = x + (mirror ? (int8_t)-dx : dx), py = y + dy;
            if (px < 0 || px > 255 || (game_draws && py >= 0 && py < 247)) continue;
            if (n == (int)NV_EXT_SPR_MAX) return n;
            out[n].x = px; out[n].y = py + 1;       /* the console shows sprites a line lower */
            out[n].tile = rom(1, p + 2);
            out[n++].attr = (uint8_t)((rom(1, p + 3) ^ mirror) | extra);
        }
    }
    return n;
}

static void check_parts(void) {
    static nv_ext_spr_t want[NV_EXT_SPR_MAX];
    if (!g_drawn.valid) return;
    int n = parts_left_out(g_drawn.ram, want);
    bool same = (unsigned)n == g_vert_ext.spr_count;
    for (int i = 0; same && i < n; i++) {
        const nv_ext_spr_t *is = &g_vert_ext.spr_queue[i];
        same = is->x == want[i].x && is->y == want[i].y && is->tile == want[i].tile && is->attr == want[i].attr;
    }
    g_result.parts += n;
    g_result.part_frames += !same;
}

/* A split at the wrong line loses the status bar's letters. */
static bool status_bar_ok(void) {
    int lit = 0;
    for (int y = 184; y < 240; y++) for (int x = 0; x < 40; x++) lit += (g_native_fb[y * 256 + x] & 0xFFFFFFu) != 0;
    return lit >= 250 && lit <= 1400;
}

static bool screen_is_off(void) {
    for (int i = 1; i < 256 * 200; i++) if (g_native_fb[i] != g_native_fb[0]) return false;
    return true;
}

/* Checks the next frame's picture while running it. Returns the wrong pixels in the added part. */
static long check_frame(void) {
    if (!playing() || !(g_vert_ext.ctrl & 1u)) { retro_run(); return 0; }

    /* the core now holds everything the next frame will be drawn with */
    int room = ram[ROOM] & 0x3F, left = cam_x(), pages = ram[LAST_PAGE_Y] + 1;
    int lowest = pages == 1 ? 0 : pages * 256 - TALL_H, top = cam_y() - 60;
    if (top > lowest) top = lowest;
    if (top < 0) top = 0;
    int above = g_vert_ext.pad_top;
    if (above != cam_y() - top || above + g_vert_ext.pad_bot + GAME_H != TALL_H) g_result.layout++;
    check_parts();

    static uint32_t want[TALL_H * 256], is[NV_MAX_W * NV_MAX_H];
    for (int y = 0; y < TALL_H; y++) for (int x = 0; x < 256; x++) want[y * 256 + x] = level_pixel(left + x, top + y);

    /* the same frame without any sprites, to compare backgrounds */
    static nv_ext_state_t ext; static ww_axrom_t mapper; ww_ppu_t ppu = g_ppu;
    ext = g_vert_ext; ext.spr_count = 0;
    mapper = g_mapper; for (int i = 0; i < 64; i++) mapper.oam[i * 4] = 0xFF;

    retro_run();
    g_result.frames++; g_result.in_room[room]++;
    if (top == 0) g_result.top[room] = true;
    if (top == lowest) g_result.bottom[room] = true;
    if (!playing()) return 0;                       /* the room ended in this frame */
    if (screen_is_off()) { g_result.blank++; return 0; }
    if (!status_bar_ok()) g_result.status++;

    nes_vert_ext_compose(&ext, &ppu, &mapper, g_native_fb, is);
    long wrong = 0;
    for (int y = 0; y < TALL_H; y++) for (int x = 0; x < 256; x++) {
        if (!((is[y * 256 + x] ^ want[y * 256 + x]) & 0xFFFFFFu)) continue;
        if (y >= above && y < above + GAME_H) g_result.game_pixels++;   /* it may: it opens a passage, or is behind with its scrolling */
        else wrong++;
    }
    g_result.added_pixels += wrong;
    return wrong;
}

/* Prints the totals. True if nothing was wrong. */
static bool report_view(void) {
    printf("frames checked: %ld\n", g_result.frames);
    printf("added part: %ld wrong pixels, %ld frames at a wrong position\n", g_result.added_pixels, g_result.layout);
    printf("game's own part: %ld pixels changed by the game\n", g_result.game_pixels);
    printf("sprites outside the game's own part: %ld parts, %ld frames wrong\n", g_result.parts, g_result.part_frames);
    printf("enemies created in view: %ld of %ld\n", g_spawns_in_view, g_spawns);
    printf("status bar broken: %ld frames\n", g_result.status);
    return !g_result.added_pixels && !g_result.layout && !g_result.part_frames && !g_result.status && !g_spawns_in_view && g_spawns;
}
