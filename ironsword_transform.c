/* ironsword_transform - Standalone ROM transformer for
 * Ironsword: Wizards & Warriors II (USA) -> nes_vert v3.
 * Zero copyrighted ROM bytes are embedded in this source file.
 * Validates Mapper 7 / 256KB PRG / CHR-RAM / SHA-1, expands PRG to 512KB
 * (16x32KB AxROM), injects real 6502 vertical-mode code targeting $4100-$4126
 * and $410E into Bank 8 + Bank 0 NMI trampoline ($FFE3 -> $FF54), and appends
 * a 64-byte NESV v3 trailer. */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <stdbool.h>
#include "sha1.h"

#define IS_SRC_PRG_SIZE   (256u * 1024u)
#define IS_DST_PRG_SIZE   (512u * 1024u)
#define IS_SRC_SHA1       "03130f8464b3f4418427bf124eb15fbaeb86e09d"
#define NESV3_FOOTER_SIZE 64u

typedef struct {
    uint8_t *buf;
    size_t   pos;
    size_t   base_addr;
} asm_t;

static inline uint16_t a_pc(const asm_t *a) { return (uint16_t)(a->base_addr + a->pos); }
static inline void a_b(asm_t *a, uint8_t b) { a->buf[a->pos++] = b; }
static inline void a_w(asm_t *a, uint16_t w) { a_b(a, (uint8_t)(w & 0xFFu)); a_b(a, (uint8_t)(w >> 8)); }
static inline void a_lda_i(asm_t *a, uint8_t v)  { a_b(a, 0xA9); a_b(a, v); }
static inline void a_lda_z(asm_t *a, uint8_t z)  { a_b(a, 0xA5); a_b(a, z); }
static inline void a_lda_a(asm_t *a, uint16_t w) { a_b(a, 0xAD); a_w(a, w); }
static inline void a_sta_a(asm_t *a, uint16_t w) { a_b(a, 0x8D); a_w(a, w); }
static inline void a_ldx_i(asm_t *a, uint8_t v)  { a_b(a, 0xA2); a_b(a, v); }
static inline void a_ldx_a(asm_t *a, uint16_t w) { a_b(a, 0xAE); a_w(a, w); }
static inline void a_stx_a(asm_t *a, uint16_t w) { a_b(a, 0x8E); a_w(a, w); }
static inline void a_ldy_i(asm_t *a, uint8_t v)  { a_b(a, 0xA0); a_b(a, v); }
static inline void a_sty_a(asm_t *a, uint16_t w) { a_b(a, 0x8C); a_w(a, w); }
static inline void a_ldy_a(asm_t *a, uint16_t w) { a_b(a, 0xAC); a_w(a, w); }
static inline void a_and_i(asm_t *a, uint8_t v)  { a_b(a, 0x29); a_b(a, v); }
static inline void a_cmp_i(asm_t *a, uint8_t v)  { a_b(a, 0xC9); a_b(a, v); }
static inline void a_cpx_i(asm_t *a, uint8_t v)  { a_b(a, 0xE0); a_b(a, v); }
static inline void a_adc_i(asm_t *a, uint8_t v)  { a_b(a, 0x69); a_b(a, v); }
static inline void a_sbc_i(asm_t *a, uint8_t v)  { a_b(a, 0xE9); a_b(a, v); }
static inline void a_jmp(asm_t *a, uint16_t w)   { a_b(a, 0x4C); a_w(a, w); }
static inline void a_jsr(asm_t *a, uint16_t w)   { a_b(a, 0x20); a_w(a, w); }
static inline size_t a_br(asm_t *a, uint8_t op)  { a_b(a, op); size_t p = a->pos; a_b(a, 0); return p; }
static inline void a_patch_br(asm_t *a, size_t p, uint16_t target) {
    int diff = (int)target - (int)(a->base_addr + p + 1u);
    if (diff < -128 || diff > 127) {
        fprintf(stderr, "INTERNAL: branch out of range (%d)\n", diff);
        exit(2);
    }
    a->buf[p] = (uint8_t)(int8_t)diff;
}

static uint8_t *read_file(const char *path, size_t *out_len) {
    FILE *fp = fopen(path, "rb");
    if (!fp) return NULL;
    fseek(fp, 0, SEEK_END);
    long sz = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    if (sz <= 0) { fclose(fp); return NULL; }
    uint8_t *buf = (uint8_t *)malloc((size_t)sz);
    if (!buf) { fclose(fp); return NULL; }
    size_t got = fread(buf, 1, (size_t)sz, fp);
    fclose(fp);
    if (got != (size_t)sz) { free(buf); return NULL; }
    *out_len = (size_t)sz;
    return buf;
}

static void write_le16(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
}

/* Relocated after full 63-stage + 1200f title RAM safety trace + Bank 0 $C968 HUD audit:
 *  - Avoids $0100-$011F (title), $01A4-$01D5 (IceFire HUD read at B0:$C968),
 *    $0438/$048D-$049E/$04D4-$04F3 ($02/$1C), and $0580-$05B1 ($39).
 *  - Uses ONLY the 3 verified-zero non-stack runs:
 *      $0447-$0450 (10B), $0454-$045D (10B), $068A-$0699 (16B)
 *    with an 8-byte chunked row streamer (4x8 cols = 32 cols) so zero 32B buffer is needed. */
#define RAM_EXIT_TRAMP 0x0447u /*  8 bytes in $0447-$0450 */
#define RAM_NT_ROW     0x044Fu /*  1 byte:  CIRAM row index (0..29) */
#define RAM_BAND_Y     0x0450u /*  1 byte:  EXT_BG destination row */
#define RAM_ROW_BUF    0x0454u /*  8 bytes chunk buffer in $0454-$045D */
#define RAM_CHUNK_COL  0x045Cu /*  1 byte:  chunk start col (0, 8, 16, 24) */
#define RAM_ROW_NZ     0x045Du /*  1 byte:  non-zero tile count across full 32-col row */
#define RAM_ATTR_BUF   0x068Au /*  8 bytes in $068A-$0699 */
#define RAM_TOP_BASE   0x0692u /*  1 byte:  (sy>>3) % 30 */
#define RAM_ATTR_SHIFT 0x0693u /*  1 byte:  temp */
#define RAM_LOOP_Y     0x0694u /*  1 byte:  temp loop counter */
#define RAM_NT_HI      0x0695u /*  1 byte:  $20 or $24 (active nametable high byte) */
#define RAM_COL_SAVE   0x0696u /*  1 byte:  temp column index */
#define RAM_ADDR_HI    0x0697u /*  1 byte:  temp PPU address high */
#define RAM_ADDR_LO    0x0698u /*  1 byte:  temp PPU address low */
#define RAM_ATTR_VAL   0x0699u /*  1 byte:  temp attr byte */

/* Build Bank 8 vertical-mode runtime ($8000+).
 * - Gameplay ($0452/$0453 == $BA66 && $0700 == 175):
 *     Enables 256x344 (pad 60/44, hud 1/176/64).
 *     Reads REAL live CIRAM rows + exact 2-bit attribute quadrant packing:
 *       * Band 0 (top, 8 rows = 64px >= 60px):
 *           - if scroll_y ($03) == 0: repeat row 0 upward (seamless sky/tree/shop ceiling)
 *           - if scroll_y ($03) >  0: real ceiling rows (top_row + 22 .. top_row + 29) mod 30
 *       * Band 1 (bottom, 6 rows = 48px >= 44px):
 *           - real rows (top_row + 22 .. top_row + 27) mod 30 with fine_y = scroll_y & 7
 *             and masking out Sprite 0 anchor tile ($B8) at col 1 of row 22.
 * - Pause ($0452/$0453 == $B543):
 *     Preserves current vertical state WITHOUT touching $2000/$2002/$2006/$2007!
 * - All other NMIs (Title, Intro, Loading $FF9A, Item screens $B4E8):
 *     Disables vertical mode ($4100 = 0, centered native 256x240). */
static void build_bank8_code(uint8_t *b8, const uint8_t *b0_stub) {
    memset(b8, 0xFF, 0x8000u);
    memcpy(b8 + 0x7F80u, b0_stub, 0x80u);

    asm_t a = { .buf = b8, .pos = 0, .base_addr = 0x8000u };

    static const uint8_t exit_code[] = {
        0xA9, 0x00,       /* LDA #$00 (Bank 0) */
        0x8D, 0x00, 0x80, /* STA $8000 */
        0x4C, 0x70, 0xFF  /* JMP $FF70 (restore Y/X/A/P + JMP ($0452)) */
    };

    /* Copy exit_code to RAM_EXIT_TRAMP ($0447) */
    a_ldx_i(&a, (uint8_t)(sizeof(exit_code) - 1u));
    uint16_t cp1 = a_pc(&a);
    a_b(&a, 0xBD); size_t tbl1_ref = a.pos; a_w(&a, 0);
    a_b(&a, 0x9D); a_w(&a, RAM_EXIT_TRAMP);
    a_b(&a, 0xCA);
    size_t br_cp1 = a_br(&a, 0x10); a_patch_br(&a, br_cp1, cp1);

    /* Pause guard: $0452/$0453 == $B543 -> preserve vertical mode untouched! */
    a_lda_a(&a, 0x0452u); a_cmp_i(&a, 0x43u);
    size_t br_not_p1 = a_br(&a, 0xD0);
    a_lda_a(&a, 0x0453u); a_cmp_i(&a, 0xB5u);
    size_t br_not_p2 = a_br(&a, 0xD0);
    a_jmp(&a, RAM_EXIT_TRAMP);
    a_patch_br(&a, br_not_p1, a_pc(&a));
    a_patch_br(&a, br_not_p2, a_pc(&a));

    /* Live gameplay guard: $0452/$0453 == $BA66 AND $0700 == 175 */
    a_lda_a(&a, 0x0452u); a_cmp_i(&a, 0x66u);
    size_t br_off1 = a_br(&a, 0xD0);
    a_lda_a(&a, 0x0453u); a_cmp_i(&a, 0xBAu);
    size_t br_off2 = a_br(&a, 0xD0);
    a_lda_a(&a, 0x0700u); a_cmp_i(&a, 175u);
    size_t br_on = a_br(&a, 0xF0);
    a_patch_br(&a, br_off1, a_pc(&a));
    a_patch_br(&a, br_off2, a_pc(&a));
    a_lda_i(&a, 0x00); a_sta_a(&a, 0x4100u);
    a_jmp(&a, RAM_EXIT_TRAMP);
    a_patch_br(&a, br_on, a_pc(&a));

    /* Enter virtual coprocessor turbo window */
    a_lda_i(&a, 1); a_sta_a(&a, 0x410Eu);

    /* Configure nes_vert v3 registers (60 + 176 + 44 + 64 = 344) */
    a_lda_i(&a, 60);   a_sta_a(&a, 0x4105u); /* VERT_PAD_TOP */
    a_lda_i(&a, 44);   a_sta_a(&a, 0x4106u); /* VERT_PAD_BOT */
    a_lda_i(&a, 1);    a_sta_a(&a, 0x4107u); /* VERT_HUD_MODE = bottom fixed */
    a_lda_i(&a, 176);  a_sta_a(&a, 0x4108u); /* VERT_HUD_SPLIT */
    a_lda_i(&a, 64);   a_sta_a(&a, 0x4109u); /* VERT_HUD_H */
    a_lda_z(&a, 0xDE); a_sta_a(&a, 0x410Au); /* VERT_BG_COLOR from WRAM backdrop shadow */
    a_lda_i(&a, 0x0F); a_sta_a(&a, 0x4100u); /* ENABLE | EXT_SPR | NO_FLICKER | EXT_BG */
    a_lda_i(&a, 0x00); a_sta_a(&a, 0x4120u); /* EXT_SPR_CLEAR */

    /* Active nametable base high byte: $20 if ($00 & 1)==0 else $24 */
    a_lda_z(&a, 0x00); a_and_i(&a, 1);
    a_b(&a, 0x0A); a_b(&a, 0x0A); /* ASL x2 -> 0 or 4 */
    a_b(&a, 0x18); a_adc_i(&a, 0x20);
    a_sta_a(&a, RAM_NT_HI);

    /* Compute top_row = (scroll_y >> 3) % 30 */
    a_lda_z(&a, 0x03);
    a_b(&a, 0x4A); a_b(&a, 0x4A); a_b(&a, 0x4A); /* LSR x3 -> 0..31 */
    a_cmp_i(&a, 30);
    size_t br_m1 = a_br(&a, 0x90); /* BCC < 30 */
    a_b(&a, 0x38); a_sbc_i(&a, 30);
    a_patch_br(&a, br_m1, a_pc(&a));
    a_sta_a(&a, RAM_TOP_BASE);

    /* Ensure +1 VRAM increment during CIRAM reads */
    a_lda_z(&a, 0x00); a_and_i(&a, 0xFB); a_sta_a(&a, 0x2000u);

    /* --- Forward jump to main band streaming body; helper sub follows --- */
    size_t j_main = a.pos; a_jmp(&a, 0);

    /* Subroutine: stream_row
     * Reads CIRAM row RAM_NT_ROW (0..29) + its attribute row into RAM_ROW_BUF / RAM_ATTR_BUF,
     * then writes 32 tiles + exact 2-bit attribute quadrant to EXT_BG row RAM_BAND_Y. */
    uint16_t sub_stream_row = a_pc(&a);

    /* Tile row address = (RAM_NT_HI << 8) + (RAM_NT_ROW * 32)
     * High byte = RAM_NT_HI + (RAM_NT_ROW >> 3)
     * Low byte  = (RAM_NT_ROW & 7) << 5 */
    a_lda_a(&a, RAM_NT_ROW);
    a_b(&a, 0x4A); a_b(&a, 0x4A); a_b(&a, 0x4A); /* LSR x3 */
    a_b(&a, 0x18); a_b(&a, 0x6D); a_w(&a, RAM_NT_HI); /* ADC RAM_NT_HI */
    a_sta_a(&a, RAM_ADDR_HI);
    a_lda_a(&a, RAM_NT_ROW);
    a_and_i(&a, 7);
    a_b(&a, 0x0A); a_b(&a, 0x0A); a_b(&a, 0x0A); a_b(&a, 0x0A); a_b(&a, 0x0A); /* ASL x5 */
    a_sta_a(&a, RAM_ADDR_LO);

    /* First read full 8-byte attribute row for RAM_NT_ROW */
    a_lda_a(&a, RAM_NT_HI); a_b(&a, 0x18); a_adc_i(&a, 3);
    a_sta_a(&a, RAM_COL_SAVE); /* temp attr_hi */
    a_lda_a(&a, RAM_NT_ROW);
    a_b(&a, 0x4A); a_b(&a, 0x4A); /* LSR x2 -> 0..7 */
    a_b(&a, 0x0A); a_b(&a, 0x0A); a_b(&a, 0x0A); /* ASL x3 */
    a_b(&a, 0x18); a_adc_i(&a, 0xC0);
    a_sta_a(&a, RAM_ATTR_VAL); /* temp attr_lo */

    a_lda_a(&a, 0x2002u);
    a_lda_a(&a, RAM_COL_SAVE); a_sta_a(&a, 0x2006u);
    a_lda_a(&a, RAM_ATTR_VAL); a_sta_a(&a, 0x2006u);
    a_lda_a(&a, 0x2007u); /* dummy read */
    a_ldx_i(&a, 0);
    uint16_t lp_rda = a_pc(&a);
    a_lda_a(&a, 0x2007u);
    a_b(&a, 0x9D); a_w(&a, RAM_ATTR_BUF);
    a_b(&a, 0xE8); a_cpx_i(&a, 8);
    size_t br_rda = a_br(&a, 0xD0); a_patch_br(&a, br_rda, lp_rda);

    /* Stream 32 cols in 4 chunks of 8 bytes using RAM_ROW_BUF ($0454-$045B) */
    a_lda_i(&a, 0); a_sta_a(&a, RAM_CHUNK_COL);
    a_sta_a(&a, RAM_ROW_NZ);
    uint16_t lp_chk = a_pc(&a);

    /* Read 8 tiles starting at (RAM_ADDR_HI, RAM_ADDR_LO + RAM_CHUNK_COL) */
    a_lda_a(&a, 0x2002u);
    a_lda_a(&a, RAM_ADDR_HI); a_sta_a(&a, 0x2006u);
    a_lda_a(&a, RAM_ADDR_LO); a_b(&a, 0x18); a_b(&a, 0x6D); a_w(&a, RAM_CHUNK_COL);
    a_sta_a(&a, 0x2006u);
    a_lda_a(&a, 0x2007u); /* dummy buffered read */
    a_ldx_i(&a, 0);
    uint16_t lp_rdt = a_pc(&a);
    a_lda_a(&a, 0x2007u);
    a_b(&a, 0x9D); a_w(&a, RAM_ROW_BUF);
    a_cmp_i(&a, 0);
    size_t br_tzero = a_br(&a, 0xF0);
    a_b(&a, 0xEE); a_w(&a, RAM_ROW_NZ);
    a_patch_br(&a, br_tzero, a_pc(&a));
    a_b(&a, 0xE8); a_cpx_i(&a, 8);
    size_t br_rdt = a_br(&a, 0xD0); a_patch_br(&a, br_rdt, lp_rdt);

    /* Mask Ironsword's Sprite 0 anchor tile ($B8) at col 1 of row 22 (chunk 0) */
    a_lda_a(&a, RAM_CHUNK_COL);
    size_t br_nc0 = a_br(&a, 0xD0);
    a_lda_a(&a, RAM_NT_ROW); a_cmp_i(&a, 22);
    size_t br_nb8 = a_br(&a, 0xD0);
    a_lda_a(&a, RAM_ROW_BUF + 1u); a_cmp_i(&a, 0xB8u);
    size_t br_nb8b = a_br(&a, 0xD0);
    a_lda_a(&a, RAM_ROW_BUF + 5u);
    a_sta_a(&a, RAM_ROW_BUF + 1u);
    a_patch_br(&a, br_nc0, a_pc(&a));
    a_patch_br(&a, br_nb8, a_pc(&a));
    a_patch_br(&a, br_nb8b, a_pc(&a));

    /* Set EXT_BG cursor to (RAM_CHUNK_COL, RAM_BAND_Y) */
    a_lda_a(&a, RAM_CHUNK_COL); a_sta_a(&a, 0x4111u);
    a_lda_a(&a, RAM_BAND_Y);    a_sta_a(&a, 0x4112u);

    /* Write 8 cols with exact 2-bit attribute quadrant */
    a_ldx_i(&a, 0);
    uint16_t lp_wr = a_pc(&a);
    a_stx_a(&a, RAM_COL_SAVE); /* local 0..7 */
    a_b(&a, 0x8A); /* TXA */
    a_b(&a, 0x18); a_b(&a, 0x6D); a_w(&a, RAM_CHUNK_COL); /* global col 0..31 */
    a_b(&a, 0x4A); a_b(&a, 0x4A); /* LSR x2 -> attr idx 0..7 */
    a_b(&a, 0xAA);
    a_b(&a, 0xBD); a_w(&a, RAM_ATTR_BUF);
    a_sta_a(&a, RAM_ATTR_VAL);
    a_lda_a(&a, RAM_NT_ROW); a_and_i(&a, 2);
    size_t br_s4 = a_br(&a, 0xF0);
    a_lda_a(&a, RAM_ATTR_VAL);
    a_b(&a, 0x4A); a_b(&a, 0x4A); a_b(&a, 0x4A); a_b(&a, 0x4A);
    a_sta_a(&a, RAM_ATTR_VAL);
    a_patch_br(&a, br_s4, a_pc(&a));
    a_lda_a(&a, RAM_COL_SAVE); a_and_i(&a, 2);
    size_t br_s2 = a_br(&a, 0xF0);
    a_lda_a(&a, RAM_ATTR_VAL);
    a_b(&a, 0x4A); a_b(&a, 0x4A);
    a_sta_a(&a, RAM_ATTR_VAL);
    a_patch_br(&a, br_s2, a_pc(&a));
    a_lda_a(&a, RAM_ATTR_VAL); a_and_i(&a, 3);
    a_sta_a(&a, 0x4114u); /* EXT_BG_ATTR */
    a_ldx_a(&a, RAM_COL_SAVE);
    a_b(&a, 0xBD); a_w(&a, RAM_ROW_BUF);
    a_sta_a(&a, 0x4113u); /* EXT_BG_TILE (auto-inc X) */
    a_b(&a, 0xE8); a_cpx_i(&a, 8);
    size_t br_wr = a_br(&a, 0xD0); a_patch_br(&a, br_wr, lp_wr);

    /* Advance chunk by 8 up to 32 */
    a_lda_a(&a, RAM_CHUNK_COL); a_b(&a, 0x18); a_adc_i(&a, 8);
    a_sta_a(&a, RAM_CHUNK_COL);
    a_cmp_i(&a, 32);
    size_t br_chk_done = a_br(&a, 0xF0); a_jmp(&a, lp_chk); a_patch_br(&a, br_chk_done, a_pc(&a));
    a_b(&a, 0x60); /* RTS */

    /* === Main band streaming body === */
    uint16_t lbl_main = a_pc(&a);
    b8[j_main + 1] = (uint8_t)(lbl_main & 0xFFu);
    b8[j_main + 2] = (uint8_t)(lbl_main >> 8);

    /* ---------- BAND 0 (TOP, 60px -> up to 9 rows 0..8) ---------- */
    a_lda_i(&a, 0);    a_sta_a(&a, 0x4110u); /* select band 0 */
    a_lda_z(&a, 0x02); a_sta_a(&a, 0x4115u); /* fine_x = scroll_x */

    /* Shop ($3E) Opt B2: Flush HUD + 24px roof (36px black above, 24px real r00..r02 shingles) */
    a_lda_z(&a, 0x42); a_cmp_i(&a, 0x3Eu);
    size_t br_not_shop = a_br(&a, 0xD0);
    a_lda_i(&a, 0x01); a_sta_a(&a, 0x4117u); /* clear Band 0 (rows 0..4 black) */
    a_lda_i(&a, 4);    a_sta_a(&a, 0x4116u); /* fine_y = 4 -> dy=36..59 = rows 5..7 */
    a_lda_i(&a, 0);    a_sta_a(&a, RAM_NT_ROW);
    a_lda_i(&a, 5);    a_sta_a(&a, RAM_BAND_Y);
    a_jsr(&a, sub_stream_row);
    a_lda_i(&a, 1);    a_sta_a(&a, RAM_NT_ROW);
    a_lda_i(&a, 6);    a_sta_a(&a, RAM_BAND_Y);
    a_jsr(&a, sub_stream_row);
    a_lda_i(&a, 2);    a_sta_a(&a, RAM_NT_ROW);
    a_lda_i(&a, 7);    a_sta_a(&a, RAM_BAND_Y);
    a_jsr(&a, sub_stream_row);
    size_t j_bot_shop = a.pos; a_jmp(&a, 0);
    a_patch_br(&a, br_not_shop, a_pc(&a));

    a_lda_z(&a, 0x03); /* scroll_y */
    size_t br_top_sy = a_br(&a, 0xD0);
    /* scroll_y == 0:
     *  - Stage 1 ($00) night sky -> clear Band 0 cleanly.
     *  - All other sy==0 rooms -> extrude CIRAM row 0 straight upward across Band 0 (rows 0..7).
     *    (Repeating 4 rows r00..r03 duplicated curved arches, hanging ledges & stalactites;
     *    extruding r00 only keeps solid ceilings & vertical stone walls like $2B/$2C continuous!) */
    a_lda_i(&a, 0); a_sta_a(&a, 0x4116u); /* fine_y = 0 */
    a_lda_z(&a, 0x42); a_cmp_i(&a, 0x00u);
    size_t br_not_s1 = a_br(&a, 0xD0);
    a_lda_i(&a, 0x01); a_sta_a(&a, 0x4117u); /* EXT_BG_CLEAR bit 0 (clean night sky) */
    size_t j_bot_clear = a.pos; a_jmp(&a, 0);
    a_patch_br(&a, br_not_s1, a_pc(&a));
    a_lda_i(&a, 0); a_sta_a(&a, RAM_LOOP_Y);
    uint16_t lp_t0 = a_pc(&a);
    a_lda_i(&a, 0); a_sta_a(&a, RAM_NT_ROW); /* always extrude row 0 straight upward */
    a_lda_a(&a, RAM_LOOP_Y); a_sta_a(&a, RAM_BAND_Y);
    a_jsr(&a, sub_stream_row);
    a_b(&a, 0xEE); a_w(&a, RAM_LOOP_Y);
    a_lda_a(&a, RAM_LOOP_Y); a_cmp_i(&a, 8);
    size_t br_t0 = a_br(&a, 0xD0); a_patch_br(&a, br_t0, lp_t0);
    size_t j_bot = a.pos; a_jmp(&a, 0);

    /* scroll_y > 0: stream real ceiling rows with fine_y strictly in 0..7 (no core &7 wrap!).
     * If (sy & 7) >= 4: start = top_row + 23, fine_y = (sy & 7) - 4.
     * Else:             start = top_row + 22, fine_y = (sy & 7) + 4. */
    a_patch_br(&a, br_top_sy, a_pc(&a));
    a_lda_z(&a, 0x03); a_and_i(&a, 7);
    a_cmp_i(&a, 4);
    size_t br_lt4 = a_br(&a, 0x90); /* BCC < 4 */
    a_b(&a, 0x38); a_sbc_i(&a, 4);
    a_sta_a(&a, 0x4116u);
    a_lda_a(&a, RAM_TOP_BASE); a_b(&a, 0x18); a_adc_i(&a, 23);
    size_t j_st = a.pos; a_jmp(&a, 0);
    a_patch_br(&a, br_lt4, a_pc(&a));
    a_b(&a, 0x18); a_adc_i(&a, 4);
    a_sta_a(&a, 0x4116u);
    a_lda_a(&a, RAM_TOP_BASE); a_b(&a, 0x18); a_adc_i(&a, 22);
    uint16_t lbl_st = a_pc(&a);
    b8[j_st + 1] = (uint8_t)(lbl_st & 0xFFu); b8[j_st + 2] = (uint8_t)(lbl_st >> 8);
    a_sta_a(&a, RAM_ATTR_SHIFT);
    a_lda_i(&a, 0); a_sta_a(&a, RAM_LOOP_Y);
    uint16_t lp_ts = a_pc(&a);
    a_lda_a(&a, RAM_ATTR_SHIFT);
    a_b(&a, 0x18); a_b(&a, 0x6D); a_w(&a, RAM_LOOP_Y);
    a_cmp_i(&a, 30);
    size_t br_tw1 = a_br(&a, 0x90);
    a_b(&a, 0x38); a_sbc_i(&a, 30);
    a_patch_br(&a, br_tw1, a_pc(&a));
    a_cmp_i(&a, 30);
    size_t br_tw2 = a_br(&a, 0x90);
    a_b(&a, 0x38); a_sbc_i(&a, 30);
    a_patch_br(&a, br_tw2, a_pc(&a));
    a_sta_a(&a, RAM_NT_ROW);
    a_lda_a(&a, RAM_LOOP_Y); a_sta_a(&a, RAM_BAND_Y);
    a_jsr(&a, sub_stream_row);
    a_b(&a, 0xEE); a_w(&a, RAM_LOOP_Y);
    a_lda_a(&a, RAM_LOOP_Y); a_cmp_i(&a, 9);
    size_t br_ts = a_br(&a, 0xD0); a_patch_br(&a, br_ts, lp_ts);

    /* ---------- BAND 1 (BOTTOM, 44px -> 6 rows 0..5) ---------- */
    uint16_t lbl_bot = a_pc(&a);
    b8[j_bot + 1] = (uint8_t)(lbl_bot & 0xFFu);
    b8[j_bot + 2] = (uint8_t)(lbl_bot >> 8);
    b8[j_bot_clear + 1] = (uint8_t)(lbl_bot & 0xFFu);
    b8[j_bot_clear + 2] = (uint8_t)(lbl_bot >> 8);
    b8[j_bot_shop + 1] = (uint8_t)(lbl_bot & 0xFFu);
    b8[j_bot_shop + 2] = (uint8_t)(lbl_bot >> 8);

    a_lda_i(&a, 1);    a_sta_a(&a, 0x4110u); /* select band 1 */
    a_lda_z(&a, 0x02); a_sta_a(&a, 0x4115u); /* fine_x = scroll_x */
    a_lda_z(&a, 0x03); a_and_i(&a, 7); a_sta_a(&a, 0x4116u); /* fine_y = scroll_y & 7 */

    a_lda_i(&a, 0); a_sta_a(&a, RAM_LOOP_Y);
    uint16_t lp_b = a_pc(&a);
    a_lda_a(&a, RAM_TOP_BASE);
    a_b(&a, 0x18); a_adc_i(&a, 22);
    a_b(&a, 0x18); a_b(&a, 0x6D); a_w(&a, RAM_LOOP_Y);
    a_cmp_i(&a, 30);
    size_t br_bw1 = a_br(&a, 0x90);
    a_b(&a, 0x38); a_sbc_i(&a, 30);
    a_patch_br(&a, br_bw1, a_pc(&a));
    a_cmp_i(&a, 30);
    size_t br_bw2 = a_br(&a, 0x90);
    a_b(&a, 0x38); a_sbc_i(&a, 30);
    a_patch_br(&a, br_bw2, a_pc(&a));
    a_sta_a(&a, RAM_NT_ROW);
    a_lda_a(&a, RAM_LOOP_Y); a_sta_a(&a, RAM_BAND_Y);
    a_jsr(&a, sub_stream_row);
    /* When sy==0, CIRAM rows 24..27 were hidden behind the HUD in the original game
     * (causing black stripes in $2B/$2C and floor notches in $21/$3C). Extrude the real
     * bottom floor row (r23) straight down across Band 1 rows 2..5 for clean continuity! */
    a_lda_z(&a, 0x03);
    size_t br_b_skip = a_br(&a, 0xD0);
    a_lda_a(&a, RAM_LOOP_Y); a_cmp_i(&a, 2);
    size_t br_b_skip2 = a_br(&a, 0x90);
    a_lda_i(&a, 23);
    a_sta_a(&a, RAM_NT_ROW);
    a_lda_a(&a, RAM_LOOP_Y); a_sta_a(&a, RAM_BAND_Y);
    a_jsr(&a, sub_stream_row);
    a_patch_br(&a, br_b_skip, a_pc(&a));
    a_patch_br(&a, br_b_skip2, a_pc(&a));
    a_b(&a, 0xEE); a_w(&a, RAM_LOOP_Y);
    a_lda_a(&a, RAM_LOOP_Y); a_cmp_i(&a, 6);
    size_t br_b = a_br(&a, 0xD0); a_patch_br(&a, br_b, lp_b);

    /* Restore PPU scroll latch & PPUCTRL safely */
    a_lda_a(&a, 0x2002u);
    a_lda_i(&a, 0x20); a_sta_a(&a, 0x2006u);
    a_lda_i(&a, 0x00); a_sta_a(&a, 0x2006u);
    a_lda_z(&a, 0x02); a_sta_a(&a, 0x2005u);
    a_lda_z(&a, 0x03); a_sta_a(&a, 0x2005u);
    a_lda_z(&a, 0x00); a_sta_a(&a, 0x2000u);

    /* Exit virtual coprocessor turbo window */
    a_lda_i(&a, 0); a_sta_a(&a, 0x410Eu);

    a_jmp(&a, RAM_EXIT_TRAMP);

    /* Emit exit_code table and patch reference */
    uint16_t tbl1_addr = a_pc(&a);
    b8[tbl1_ref]     = (uint8_t)(tbl1_addr & 0xFFu);
    b8[tbl1_ref + 1] = (uint8_t)(tbl1_addr >> 8);
    for (size_t i = 0; i < sizeof(exit_code); i++) a_b(&a, exit_code[i]);

    printf("  Bank 8 runtime: %zu bytes at $8000..$%04X\n", a.pos, a_pc(&a) - 1u);
}

static void make_default_out_path(const char *in_path, char *out, size_t out_sz) {
    const char *dot = strrchr(in_path, '.');
    const char *sep = strrchr(in_path, '/');
    if (dot && (!sep || dot > sep)) {
        size_t stem = (size_t)(dot - in_path);
        if (stem + 16 < out_sz) {
            memcpy(out, in_path, stem);
            snprintf(out + stem, out_sz - stem, " (Vert)%s", dot);
            return;
        }
    }
    snprintf(out, out_sz, "%s.vert.nes", in_path);
}

int main(int argc, char **argv) {
    if (argc < 2 || strcmp(argv[1], "-h") == 0 || strcmp(argv[1], "--help") == 0) {
        printf("ironsword_transform - Ironsword: W&W2 (USA) -> nes_vert v3 ROM Transformer\n");
        printf("Usage: ironsword_transform <input.nes> [output.nes]\n");
        return (argc < 2) ? 2 : 0;
    }

    const char *in_path = argv[1];
    char default_out[1024];
    const char *out_path = (argc >= 3) ? argv[2] : (make_default_out_path(in_path, default_out, sizeof(default_out)), default_out);

    size_t in_len = 0;
    uint8_t *in_buf = read_file(in_path, &in_len);
    if (!in_buf) { fprintf(stderr, "ERROR: cannot read %s\n", in_path); return 1; }

    if (in_len < 16u + IS_SRC_PRG_SIZE ||
        in_buf[0] != 'N' || in_buf[1] != 'E' || in_buf[2] != 'S' || in_buf[3] != 0x1A) {
        fprintf(stderr, "REJECTED: not a valid 256KB iNES ROM\n");
        free(in_buf); return 1;
    }
    uint8_t mapper = (uint8_t)((in_buf[6] >> 4) | (in_buf[7] & 0xF0u));
    if (mapper != 7u || in_buf[4] != 16u || in_buf[5] != 0u) {
        fprintf(stderr, "REJECTED: expected Mapper 7 (AxROM), 256KB PRG, CHR-RAM\n");
        free(in_buf); return 1;
    }

    uint8_t digest[20];
    char sha1_hex[41];
    ww_sha1(in_buf + 16u, IS_SRC_PRG_SIZE, digest);
    ww_sha1_hex(digest, sha1_hex);
    if (strcmp(sha1_hex, IS_SRC_SHA1) != 0) {
        fprintf(stderr, "REJECTED: SHA-1 mismatch (got %s)\n", sha1_hex);
        free(in_buf); return 1;
    }

    printf("TRANSFORMING Ironsword: W&W2 (USA) -> nes_vert v3\n");
    printf("  Source SHA-1: %s (EXACT MATCH)\n", sha1_hex);

    size_t out_len = 16u + IS_DST_PRG_SIZE + NESV3_FOOTER_SIZE;
    uint8_t *out = (uint8_t *)malloc(out_len);
    if (!out) { free(in_buf); return 1; }
    memset(out, 0xFF, out_len);

    memcpy(out, in_buf, 16u);
    out[4] = 32u; /* 512KB PRG = 16 x 32KB AxROM */
    memcpy(out + 16u, in_buf + 16u, IS_SRC_PRG_SIZE);
    free(in_buf);

    uint8_t *b0 = out + 16u + 0u * 0x8000u;
    uint8_t *b8 = out + 16u + 8u * 0x8000u;

    build_bank8_code(b8, b0 + 0x7F80u);

    /* Bank 0 NMI trampoline: $FFE3 JMP ($0452) -> JMP $FF54 */
    b0[0x7FE3u] = 0x4C; b0[0x7FE4u] = 0x54; b0[0x7FE5u] = 0xFF;
    static const uint8_t b0_enter[] = {
        0x08,                   /* PHP */
        0x48,                   /* PHA */
        0x8A, 0x48,             /* TXA; PHA */
        0x98, 0x48,             /* TYA; PHA */
        0xA9, 0x08,             /* LDA #$08 (Bank 8) */
        0x8D, 0x00, 0x80,       /* STA $8000 */
        0x4C, 0x00, 0x80        /* JMP $8000 */
    };
    memcpy(b0 + 0x7F54u, b0_enter, sizeof(b0_enter));
    b8[0x7F5Fu] = 0x4C; b8[0x7F60u] = 0x00; b8[0x7F61u] = 0x80;
    static const uint8_t b0_exit[] = {
        0x68, 0xA8,             /* PLA; TAY */
        0x68, 0xAA,             /* PLA; TAX */
        0x68,                   /* PLA */
        0x28,                   /* PLP */
        0x6C, 0x52, 0x04        /* JMP ($0452) */
    };
    memcpy(b0 + 0x7F70u, b0_exit, sizeof(b0_exit));

    /* Append 64-byte NESV v3 trailer */
    uint8_t *ftr = out + 16u + IS_DST_PRG_SIZE;
    memset(ftr, 0, NESV3_FOOTER_SIZE);
    memcpy(ftr, "NESV", 4u);
    ftr[4] = 3u;
    ftr[5] = 0x03u;
    write_le16(ftr + 6,  256u);
    write_le16(ftr + 8,  344u);
    write_le16(ftr + 10, 60u);
    write_le16(ftr + 12, 44u);
    const char *gid = "ironsword_usa";
    memcpy(ftr + 16, gid, strlen(gid));
    memcpy(ftr + 48, digest, 16u);

    FILE *fp = fopen(out_path, "wb");
    if (!fp) { fprintf(stderr, "ERROR: cannot write %s\n", out_path); free(out); return 1; }
    bool ok = (fwrite(out, 1, out_len, fp) == out_len);
    fclose(fp);
    free(out);
    if (!ok) { fprintf(stderr, "ERROR: failed writing %s\n", out_path); return 1; }

    printf("  Output:       %s (%zu bytes, 512KB AxROM + NESV v3 trailer)\n", out_path, out_len);
    return 0;
}
