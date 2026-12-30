/* ironsword_transform v2.1.0 - Standalone ROM transformer for
 * Ironsword: Wizards & Warriors II (USA) -> nes_vert v3.
 * Zero copyrighted ROM bytes are embedded in this source file.
 *
 * v2: the extra picture above and below the playfield is decoded from the
 * game's own room maps. v1.x copied it out of video memory (CIRAM), which only
 * holds 240 lines while the tall view needs 280, so rows had to repeat.
 *
 * ROM layout after the transform (32KB AxROM banks):
 *   0-7  original game (bank 0 gets the NMI trampoline)
 *   8    copy of bank 5 (room maps) + background runtime at $FA00
 *   9    copy of bank 1 (sprite layouts) + sprite runtime at $8000
 *
 * Map format, bank 5, one 6-byte record per room at $88AF + room*6:
 *   +0 page grid    byte  [pageY*pagesWide + pageX] -> page id
 *   +2 page table   word  [page id]  -> 64 block ids (8x8 blocks of 32x32 px)
 *   +4 block table  word  [block id] -> 16 tiles     (4x4 tiles)
 * The game keeps the live copies in $31-$36, page row offsets in $038B,
 * camera X in $53/$54, camera Y in $55/$56, last page column/row in $40/$41. */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <stdbool.h>
#include <dirent.h>
#ifdef _WIN32
#include <windows.h>
#endif
#include "sha1.h"

#define VERSION "2.1.0"
#include "spawn_patches.h"

#define IS_SRC_PRG_SIZE   (256u * 1024u)
#define IS_DST_PRG_SIZE   (512u * 1024u)
#define IS_SRC_SHA1       "03130f8464b3f4418427bf124eb15fbaeb86e09d"
#define NESV3_FOOTER_SIZE 64u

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

/* ---- Tiny 6502 assembler with labels ------------------------------------ */
#define MAX_LBL 96
#define MAX_FIX 256
typedef struct {
    uint8_t *bank;               /* 32KB bank image */
    unsigned pc;
    int      lbl[MAX_LBL];
    struct { unsigned at; int l; int rel; } fix[MAX_FIX];
    int      nfix;
} asm_t;

static void a_begin(asm_t *a, uint8_t *bank, unsigned org) {
    memset(a, 0, sizeof(*a)); a->bank = bank; a->pc = org;
    for (int i = 0; i < MAX_LBL; i++) a->lbl[i] = -1;
}
static void a_b(asm_t *a, unsigned v) { a->bank[a->pc++ - 0x8000u] = (uint8_t)v; }
static void op0(asm_t *a, unsigned op)             { a_b(a, op); }
static void op1(asm_t *a, unsigned op, unsigned v) { a_b(a, op); a_b(a, v); }
static void op2(asm_t *a, unsigned op, unsigned w) { a_b(a, op); a_b(a, w & 0xFFu); a_b(a, w >> 8); }
static void L(asm_t *a, int l)                     { a->lbl[l] = (int)a->pc; }
static void add_fix(asm_t *a, int l, int rel) {
    if (a->nfix >= MAX_FIX) { fprintf(stderr, "INTERNAL: too many fixups\n"); exit(2); }
    a->fix[a->nfix].at = a->pc; a->fix[a->nfix].l = l; a->fix[a->nfix++].rel = rel;
}
static void br(asm_t *a, unsigned op, int l) { a_b(a, op); add_fix(a, l, 1); a_b(a, 0); }
static void jp(asm_t *a, unsigned op, int l) { a_b(a, op); add_fix(a, l, 0); a_b(a, 0); a_b(a, 0); }
static void a_end(asm_t *a) {
    for (int i = 0; i < a->nfix; i++) {
        int t = a->lbl[a->fix[i].l]; unsigned at = a->fix[i].at;
        if (t < 0) { fprintf(stderr, "INTERNAL: undefined label %d\n", a->fix[i].l); exit(2); }
        if (a->fix[i].rel) {
            int d = t - (int)(at + 1u);
            if (d < -128 || d > 127) { fprintf(stderr, "INTERNAL: branch out of range (label %d, %d)\n", a->fix[i].l, d); exit(2); }
            a->bank[at - 0x8000u] = (uint8_t)d;
        } else {
            a->bank[at - 0x8000u] = (uint8_t)(t & 0xFF); a->bank[at + 1u - 0x8000u] = (uint8_t)(t >> 8);
        }
    }
}
enum { /* opcodes used below */
    LDA_I=0xA9, LDA_Z=0xA5, LDA_A=0xAD, LDA_AX=0xBD, LDA_AY=0xB9, LDA_IY=0xB1, LDA_ZX=0xB5,
    STA_Z=0x85, STA_A=0x8D, STA_AX=0x9D, STA_ZX=0x95, STX_Z=0x86, STX_A=0x8E, STY_Z=0x84,
    LDX_I=0xA2, LDX_Z=0xA6, LDY_I=0xA0, LDY_Z=0xA4,
    ADC_I=0x69, ADC_Z=0x65, SBC_I=0xE9, SBC_Z=0xE5, CMP_I=0xC9, CMP_Z=0xC5, CMP_A=0xCD, CPX_I=0xE0,
    AND_I=0x29, ORA_I=0x09, ORA_Z=0x05, EOR_I=0x49, EOR_Z=0x45,
    INC_Z=0xE6, DEC_Z=0xC6, ASL_A=0x0A, LSR_A=0x4A, ROL_A=0x2A,
    TAX=0xAA, TAY=0xA8, TXA=0x8A, TYA=0x98, INX=0xE8, INY=0xC8, DEX=0xCA, DEY=0x88,
    CLC=0x18, SEC=0x38, PHA=0x48, PLA=0x68, PHP=0x08, PLP=0x28, ROR_A=0x6A, RTS=0x60,
    BNE=0xD0, BEQ=0xF0, BCC=0x90, BCS=0xB0, BMI=0x30, BPL=0x10, JMP=0x4C, JSR=0x20
};

/* ---- Game state and scratch --------------------------------------------- */
#define G_SCROLL_X   0x02u    /* what the next frame will be drawn with */
#define G_PAGEMAP    0x31u
#define G_PAGETBL    0x33u
#define G_BLKTBL     0x35u
#define G_LASTPAGE_X 0x40u
#define G_LASTPAGE_Y 0x41u
#define G_ROOM       0x42u
#define G_CAM_X      0x53u
#define G_CAM_Y      0x55u
#define G_BACKDROP   0xDEu
#define G_ROWOFS     0x038Bu

/* Zero page $05-$17 is scratch and is not put back: during live play the game's
 * interrupt handler never returns to the code it interrupted (it resets the stack
 * and restarts the main loop at $87B5), and it sets these bytes before reading them.
 * Do NOT use other RAM. $0454-$045D is the inventory (saved in passwords),
 * $067A-$0699 belongs to the sound engine; v1.x and 2.0.0 overwrote both.
 * $0447-$044E holds the redraw key; the game never reads or writes it. */
#define RAM_KEY    0x0447u    /* room, camY+1, top, camX+7, camX: low bytes without the low 3 bits */
#define KEY_LEN    8u
#define ZP_X0      0x15u      /* first map column lo/hi, columns per row */

#define PF_H      177u        /* native playfield lines: the game's split takes effect after line 176 */
#define HUD_H     (240u - PF_H)
#define SPR0_LINE 175u        /* where the game parks sprite 0 during live play */
#define VIEW_H    280u        /* tall playfield lines (344 - HUD, less one line) */
#define PAD_TOTAL (VIEW_H - PF_H)
#define PAD_IDEAL 60u
#define EXT_LINES 24u         /* one-page rooms: 256 map lines + 24 = 280 */

#define BG_CODE   0xFA00u     /* bank 8 */
#define SPR_CODE  0x8000u     /* bank 9 */
#define EXT_PTRS  0x85D8u     /* bank 8, over the copy of unused game code */
#define EXT_LIMIT 0x88AFu
#define BANK_EXIT 0xFF6Bu     /* LDA #n / STA $8000, next byte is $FF70 */

/* ---- Map expansion: which block continues the floor of a one-page room.
 * Values follow what the original maps place under the same floor blocks in
 * taller rooms; only 04, 10, 1B, 21 and 3E have no such example. */
static int ext_block(int room, uint8_t above) {
    switch (room) {
        case 0x04: return 0x15;
        case 0x05: case 0x06: case 0x07: case 0x0B: case 0x0D: case 0x0E: return 0x0F;
        case 0x09: case 0x23: case 0x2B: case 0x2C: case 0x30: case 0x31:
        case 0x32: case 0x33: case 0x36: case 0x38: case 0x3D: return 0x1C;
        case 0x10: return (above == 0x3E) ? 0x00 : 0x0F;   /* keep the pit open */
        case 0x15: case 0x16: return (above == 0x19) ? 0x1B : (above == 0x1D) ? 0x1F : 0x0F;
        case 0x19: return 0x02;
        case 0x1A: return 0x37;
        case 0x1B: return 0x0F;
        case 0x21: return 0x1C;
        case 0x24: case 0x25: case 0x27: case 0x29: return 0x01;
        case 0x3E: return 0x00;                             /* its lowest tile row only */
        default:   return -1;
    }
}

static void emit_exit(uint8_t *bank, unsigned next_bank) {
    bank[BANK_EXIT - 0x8000u + 0u] = LDA_I; bank[BANK_EXIT - 0x8000u + 1u] = (uint8_t)next_bank;
    bank[BANK_EXIT - 0x8000u + 2u] = STA_A; bank[BANK_EXIT - 0x8000u + 3u] = 0x00;
    bank[BANK_EXIT - 0x8000u + 4u] = 0x80;
}

/* Leave turbo, return to bank 0. */
static void emit_leave(asm_t *a) {
    op1(a, LDA_I, 0); op2(a, STA_A, 0x410Eu);
    op2(a, JMP, BANK_EXIT);
}

static void build_bank8(uint8_t *b8, const uint8_t *b5, const uint8_t *b0) {
    memcpy(b8, b5, 0x8000u);
    memset(b8 + (BG_CODE - 0x8000u), 0xFF, 0x7F80u - (BG_CODE - 0x8000u));
    memcpy(b8 + 0x7F80u, b0 + 0x7F80u, 0x80u);
    /* landing pad for the bank 0 trampoline (its JMP is fetched from here) */
    b8[0x7F5Fu] = JMP; b8[0x7F60u] = BG_CODE & 0xFFu; b8[0x7F61u] = BG_CODE >> 8;
    emit_exit(b8, 0u);

    /* Expanded map row for every one-page room: word table by room, then ids */
    unsigned p = EXT_PTRS + 0x3Fu * 2u;
    for (int r = 0; r < 0x3F; r++) {
        const uint8_t *rec = b5 + 0x08AFu + 6 * r;
        unsigned grid = rec[0] | rec[1] << 8, tbl = rec[2] | rec[3] << 8, at = 0;
        if (ext_block(r, 0) >= 0) {
            at = p;
            /* page grids are contiguous per room; width comes from the room header in bank 2 */
            const uint8_t *b2 = b0 + 2u * 0x8000u;
            unsigned h = b2[0x193Bu + (unsigned)r] | b2[0x197Au + (unsigned)r] << 8;
            unsigned w = b2[h - 0x8000u] + 1u;
            if (b2[h - 0x8000u + 1u] != 0) { fprintf(stderr, "INTERNAL: room %02X is not one page high\n", r); exit(2); }
            for (unsigned x = 0; x < w; x++) {
                unsigned pg = b5[grid - 0x8000u + x];
                unsigned blk = b5[tbl - 0x8000u + pg * 2u] | b5[tbl - 0x8000u + pg * 2u + 1u] << 8;
                for (unsigned i = 0; i < 8u; i++) {
                    if (p >= EXT_LIMIT) { fprintf(stderr, "INTERNAL: map expansion table full\n"); exit(2); }
                    b8[p++ - 0x8000u] = (uint8_t)ext_block(r, b5[blk - 0x8000u + 56u + i]);
                }
            }
        }
        b8[EXT_PTRS - 0x8000u + (unsigned)r * 2u] = (uint8_t)(at & 0xFFu);
        b8[EXT_PTRS - 0x8000u + (unsigned)r * 2u + 1u] = (uint8_t)(at >> 8);
    }

    /* zero page while running */
    enum { BLK=0x05, PAGE=0x07, XL=0x09, XH=0x0A, YL=0x0B, YH=0x0C, ROWS=0x0D, BANDY=0x0E,
           LEFT=0x0F, RING=0x10, PAL=0x11, YPAGE=0x12, TROW=0x13, BROW=0x14 };
    /* before the rows are drawn some of the same bytes hold the key ($05-$0C) */
    enum { K=0x05, K_CY=0x06, K_TY=0x08, K_CX=0x0A, K_X0=0x0C, PAD=0x0D };
    enum { l_notpause, l_notlive, l_live, l_top0, l_topok, l_cmp, l_redraw, l_store,
           l_sprites, l_pal2, l_palset, l_row, l_real, l_edgeon, l_block, l_tile, l_nowrap,
           l_rowdone, l_extrow, l_getblk, l_rows, l_nextcol, l_yok, l_band2, l_shoprow, l_doneband, l_nocarry, l_extcol, l_quit };
    asm_t as, *a = &as;
    a_begin(a, b8, BG_CODE);

    op1(a, LDA_I, 1); op2(a, STA_A, 0x410Eu);                 /* turbo: costs the game no vblank time */

    /* Pause ($B543): leave the picture as it is */
    op2(a, LDA_A, 0x0452u); op1(a, CMP_I, 0x43u); br(a, BNE, l_notpause);
    op2(a, LDA_A, 0x0453u); op1(a, CMP_I, 0xB5u); br(a, BNE, l_notpause);
    op2(a, STA_A, 0x4120u);                                   /* the game hides its sprites too */
    L(a, l_quit); op1(a, LDA_I, 0); op2(a, STA_A, 0x410Eu); op2(a, JMP, BANK_EXIT);
    L(a, l_notpause);
    /* Live play: handler $BA66 and sprite 0 parked at line 175 */
    op2(a, LDA_A, 0x0452u); op1(a, CMP_I, 0x66u); br(a, BNE, l_notlive);
    op2(a, LDA_A, 0x0453u); op1(a, CMP_I, 0xBAu); br(a, BNE, l_notlive);
    op2(a, LDA_A, 0x0700u); op1(a, CMP_I, SPR0_LINE); br(a, BEQ, l_live);
    L(a, l_notlive);
    op1(a, LDA_I, 0); op2(a, STA_A, 0x4100u);
    op1(a, LDA_I, 0xFF); op2(a, STA_A, RAM_KEY);              /* no such room: forces a redraw */
    jp(a, JMP, l_quit);

    L(a, l_live);

    /* Sprite 0 is only the split marker. The core needs its Y, not its pixels. */
    op1(a, LDA_I, 0x60u); op2(a, STA_A, 0x0702u);             /* flipped, column 0 is empty */
    op1(a, LDA_I, 0xFFu); op2(a, STA_A, 0x0703u);

    /* top = line of the map shown at the top of the tall view
     *     = clamp(camY - 60, 0, map height - 280) */
    op1(a, LDA_Z, G_CAM_Y); op0(a, SEC); op1(a, SBC_I, PAD_IDEAL); op1(a, STA_Z, K_TY);
    op1(a, LDA_Z, G_CAM_Y + 1u); op1(a, SBC_I, 0); op1(a, STA_Z, K_TY + 1u);
    br(a, BCC, l_top0);
    op1(a, LDY_Z, G_LASTPAGE_Y); br(a, BEQ, l_top0);          /* one page + 24 lines = 280: never scrolls */
    op0(a, DEY); op1(a, STY_Z, PAD);                          /* limit = (pages-2):$E8 = pages*256 - 280 */
    op1(a, LDA_I, 256u - EXT_LINES); op1(a, CMP_Z, K_TY);
    op1(a, LDA_Z, PAD); op1(a, SBC_Z, K_TY + 1u); br(a, BCS, l_topok);
    op1(a, LDA_I, 256u - EXT_LINES); op1(a, STA_Z, K_TY);
    op1(a, LDA_Z, PAD); op1(a, STA_Z, K_TY + 1u);
    jp(a, JMP, l_topok);
    L(a, l_top0); op1(a, LDA_I, 0); op1(a, STA_Z, K_TY); op1(a, STA_Z, K_TY + 1u);
    L(a, l_topok);

    /* the game picture sits (camY - top) lines down; the rest goes below it */
    op1(a, LDA_Z, G_CAM_Y); op0(a, SEC); op1(a, SBC_Z, K_TY); op1(a, STA_Z, PAD); op2(a, STA_A, 0x4105u);
    op1(a, LDA_I, PAD_TOTAL); op0(a, SEC); op1(a, SBC_Z, PAD); op2(a, STA_A, 0x4106u);
    op1(a, LDA_I, 1);         op2(a, STA_A, 0x4107u);
    op1(a, LDA_I, PF_H);      op2(a, STA_A, 0x4108u);
    op1(a, LDA_I, HUD_H + 1u); op2(a, STA_A, 0x4109u);        /* one spare line keeps the total at 344 */
    op1(a, LDA_Z, G_BACKDROP); op2(a, STA_A, 0x410Au);
    op1(a, LDA_I, 0x0F);      op2(a, STA_A, 0x4100u);         /* on, extra sprites, no flicker, extra BG */
    /* surface 2 first: cores before 3.0.2 take it for band 0, which is rewritten below */
    op1(a, LDA_I, 2); op2(a, STA_A, 0x4110u);
    op1(a, LDA_Z, G_SCROLL_X); op2(a, STA_A, 0x4115u);
    op1(a, LDA_Z, K_TY); op1(a, AND_I, 7); op2(a, STA_A, 0x4116u);
    op1(a, LDA_Z, G_ROOM); op1(a, CMP_I, 0x3Eu); br(a, BNE, l_edgeon);
    op1(a, LDA_I, 4); op2(a, STA_A, 0x4117u);                 /* the shop never scrolls and mixes colour sets */
    L(a, l_edgeon);
    op1(a, LDA_I, 0); op2(a, STA_A, 0x4110u);
    op1(a, LDA_Z, G_SCROLL_X); op2(a, STA_A, 0x4115u);
    op1(a, LDA_Z, K_TY); op1(a, AND_I, 7); op2(a, STA_A, 0x4116u);
    op1(a, LDA_I, 1); op2(a, STA_A, 0x4110u);
    op1(a, LDA_Z, G_SCROLL_X); op2(a, STA_A, 0x4115u);
    op1(a, LDA_Z, G_CAM_Y); op0(a, CLC); op1(a, ADC_I, PF_H & 7u); op1(a, AND_I, 7); op2(a, STA_A, 0x4116u);

    /* tiles only change when the view crosses an 8-pixel line or the room changes */
    op1(a, LDA_Z, G_ROOM);       op1(a, STA_Z, K);
    op1(a, LDA_Z, G_CAM_Y); op0(a, CLC); op1(a, ADC_I, PF_H & 7u); op0(a, PHP); op1(a, AND_I, 0xF8); op1(a, STA_Z, K_CY);
    op0(a, PLP); op1(a, LDA_Z, G_CAM_Y + 1u); op1(a, ADC_I, 0); op1(a, STA_Z, K_CY + 1u);
    op1(a, LDA_Z, K_TY);         op1(a, AND_I, 0xF8); op1(a, STA_Z, K_TY);
    op1(a, LDA_Z, G_CAM_X); op0(a, CLC); op1(a, ADC_I, 7); op0(a, PHP); op1(a, AND_I, 0xF8); op1(a, STA_Z, K_CX);
    op0(a, PLP); op1(a, LDA_Z, G_CAM_X + 1u); op1(a, ADC_I, 0); op1(a, STA_Z, K_CX + 1u);
    op1(a, LDA_Z, G_CAM_X);      op1(a, AND_I, 0xF8); op1(a, STA_Z, K_X0);
    op1(a, LDX_I, KEY_LEN - 1u);
    L(a, l_cmp); op1(a, LDA_ZX, K); op0(a, 0xDD); a_b(a, RAM_KEY & 0xFFu); a_b(a, RAM_KEY >> 8);
    br(a, BNE, l_redraw); op0(a, DEX); br(a, BPL, l_cmp);
    jp(a, JMP, l_sprites);
    L(a, l_redraw);
    op1(a, LDX_I, KEY_LEN - 1u);
    L(a, l_store); op1(a, LDA_ZX, K); op2(a, STA_AX, RAM_KEY); op0(a, DEX); br(a, BPL, l_store);

    /* first ring column: the first whole tile column, as the game does */
    op1(a, LDA_Z, G_SCROLL_X); op0(a, CLC); op1(a, ADC_I, 7); op0(a, ROR_A); op0(a, LSR_A); op0(a, LSR_A);
    op1(a, AND_I, 31); op1(a, STA_Z, RING);

    op1(a, LDX_I, 0); op1(a, LDA_Z, G_ROOM); op1(a, CMP_I, 0x21u); br(a, BNE, l_palset); op0(a, INX);
    L(a, l_palset); op1(a, STX_Z, PAL);

    /* left edge column: 36 map rows from the top, one tile each */
    op1(a, LDA_I, 2); op2(a, STA_A, 0x4110u);
    op2(a, LDA_A, RAM_KEY + 7u); op1(a, STA_Z, ZP_X0);
    op1(a, LDA_Z, G_CAM_X + 1u); op1(a, STA_Z, ZP_X0 + 1u);
    op1(a, LDA_I, 1); op1(a, STA_Z, ZP_X0 + 2u);
    op1(a, LDA_I, 36); op1(a, STA_Z, ROWS);
    op2(a, LDA_A, RAM_KEY + 3u); op1(a, STA_Z, YL); op2(a, LDA_A, RAM_KEY + 4u); op1(a, STA_Z, YH);
    jp(a, JSR, l_rows);
    op2(a, LDA_A, RAM_KEY + 5u); op1(a, STA_Z, ZP_X0);
    op2(a, LDA_A, RAM_KEY + 6u); op1(a, STA_Z, ZP_X0 + 1u);
    op1(a, LDA_I, 32); op1(a, STA_Z, ZP_X0 + 2u);

    /* band 0: map rows top>>3 .. (camY+1)>>3 */
    op1(a, LDA_I, 0); op2(a, STA_A, 0x4110u);
    op2(a, LDA_A, RAM_KEY + 1u); op0(a, SEC); op0(a, 0xED); a_b(a, (RAM_KEY + 3u) & 0xFFu); a_b(a, (RAM_KEY + 3u) >> 8);
    op0(a, LSR_A); op0(a, LSR_A); op0(a, LSR_A); op0(a, PHA);
    op0(a, CLC); op1(a, ADC_I, 1); op1(a, STA_Z, ROWS);
    op2(a, LDA_A, RAM_KEY + 3u); op1(a, STA_Z, YL); op2(a, LDA_A, RAM_KEY + 4u); op1(a, STA_Z, YH);
    op1(a, LDA_Z, G_ROOM); op1(a, CMP_I, 0x3Eu); br(a, BNE, l_pal2);
    op1(a, LDA_I, 2); op1(a, STA_Z, PAL);                     /* shop roof uses colour set 2 */
    L(a, l_pal2);
    jp(a, JSR, l_rows);

    /* band 1: map rows (camY+177)>>3 .. (top>>3)+35, 14 rows less the difference */
    op1(a, LDA_I, 1); op2(a, STA_A, 0x4110u);
    op0(a, PLA); op1(a, STA_Z, ROWS); op1(a, LDA_I, 14); op0(a, SEC); op1(a, SBC_Z, ROWS); op1(a, STA_Z, ROWS);
    op2(a, LDA_A, RAM_KEY + 1u); op0(a, CLC); op1(a, ADC_I, PF_H & 0xF8u); op1(a, STA_Z, YL);
    op2(a, LDA_A, RAM_KEY + 2u); op1(a, ADC_I, 0); op1(a, STA_Z, YH);
    op1(a, LDA_Z, PAL); br(a, BEQ, l_band2); op1(a, LDA_I, 1); op1(a, STA_Z, PAL);
    L(a, l_band2); jp(a, JSR, l_rows);

    /* go on in bank 9 at the same address */
    L(a, l_sprites); op1(a, LDA_I, 9); op2(a, JMP, 0xFF50u);
    b8[0x7F50u] = STA_A; b8[0x7F51u] = 0x00; b8[0x7F52u] = 0x80;

    /* --- draw ROWS map rows starting at line YH:YL into the selected band --- */
    L(a, l_rows); op1(a, LDA_I, 0); op1(a, STA_Z, BANDY);
    L(a, l_row);
    op1(a, LDA_Z, ZP_X0); op1(a, STA_Z, XL); op1(a, LDA_Z, ZP_X0 + 1u); op1(a, STA_Z, XH);
    op1(a, LDA_Z, ZP_X0 + 2u); op1(a, STA_Z, LEFT);
    op1(a, LDX_Z, RING); op2(a, STX_A, 0x4111u);
    op1(a, LDA_Z, BANDY); op2(a, STA_A, 0x4112u);
    op1(a, LDA_Z, YL); op0(a, LSR_A); op1(a, AND_I, 0x0C); op1(a, STA_Z, TROW);
    op1(a, LDA_Z, YL); op0(a, LSR_A); op0(a, LSR_A); op1(a, AND_I, 0x38); op1(a, STA_Z, BROW);
    op1(a, LDY_Z, YH);
    op1(a, LDA_Z, G_LASTPAGE_Y); op1(a, CMP_Z, YH); br(a, BCS, l_real); jp(a, JMP, l_extrow);
    L(a, l_real);
    op2(a, LDA_AY, G_ROWOFS); op1(a, STA_Z, YPAGE);

    L(a, l_nextcol);                                          /* new page */
    op1(a, LDA_Z, YPAGE); op0(a, CLC); op1(a, ADC_Z, XH); op0(a, TAY);
    op1(a, LDA_IY, G_PAGEMAP); op0(a, ASL_A); op0(a, TAY);
    op1(a, LDA_IY, G_PAGETBL); op1(a, STA_Z, PAGE); op0(a, INY);
    op1(a, LDA_IY, G_PAGETBL); op1(a, STA_Z, PAGE + 1u);
    L(a, l_block);                                            /* new block */
    op1(a, LDA_Z, XL); op0(a, LSR_A); op0(a, LSR_A); op0(a, LSR_A); op0(a, LSR_A); op0(a, LSR_A);
    op0(a, CLC); op1(a, ADC_Z, BROW); op0(a, TAY);
    L(a, l_getblk);
    op1(a, LDA_IY, PAGE); op0(a, ASL_A); op0(a, TAY);
    op1(a, LDA_IY, G_BLKTBL); op1(a, STA_Z, BLK); op0(a, INY);
    op1(a, LDA_IY, G_BLKTBL); op1(a, STA_Z, BLK + 1u);
    op1(a, LDA_Z, XL); op0(a, LSR_A); op0(a, LSR_A); op0(a, LSR_A); op1(a, AND_I, 3);
    op1(a, ORA_Z, TROW); op0(a, TAY);
    L(a, l_tile);
    op1(a, LDA_Z, PAL); op2(a, STA_A, 0x4114u);
    op1(a, LDA_IY, BLK); op2(a, STA_A, 0x4113u);
    op0(a, INX); op1(a, CPX_I, 32); br(a, BNE, l_nowrap);
    op1(a, LDX_I, 0); op1(a, LDA_Z, BANDY); op2(a, STA_A, 0x4112u); /* the cursor steps a row at column 31 */
    L(a, l_nowrap);
    op1(a, DEC_Z, LEFT); br(a, BEQ, l_rowdone);
    op0(a, INY);
    op1(a, LDA_Z, XL); op0(a, CLC); op1(a, ADC_I, 8); op1(a, STA_Z, XL); br(a, BCS, l_nocarry);
    op1(a, AND_I, 31); br(a, BNE, l_tile);
    op1(a, LDA_Z, BROW); br(a, BPL, l_block); br(a, BMI, l_extcol);
    L(a, l_nocarry); op1(a, INC_Z, XH);
    op1(a, LDA_Z, G_LASTPAGE_X); op1(a, CMP_Z, XH); br(a, BCC, l_rowdone); /* past the map's right edge, never visible */
    op1(a, LDA_Z, BROW); br(a, BPL, l_nextcol); br(a, BMI, l_extcol);

    L(a, l_rowdone);
    op1(a, INC_Z, BANDY);
    op1(a, LDA_Z, YL); op0(a, CLC); op1(a, ADC_I, 8); op1(a, STA_Z, YL); br(a, BCC, l_yok); op1(a, INC_Z, YH);
    L(a, l_yok); op1(a, DEC_Z, ROWS); br(a, BEQ, l_doneband); jp(a, JMP, l_row);
    L(a, l_doneband); op0(a, RTS);

    /* below a one-page room: the expansion row (BROW = $80 marks it) */
    L(a, l_extrow);
    op1(a, LDA_I, 0x80); op1(a, STA_Z, BROW);
    op1(a, LDA_Z, G_ROOM); op1(a, CMP_I, 0x3Eu); br(a, BNE, l_shoprow);
    op1(a, LDA_I, 0x0C); op1(a, STA_Z, TROW);
    L(a, l_shoprow);
    L(a, l_extcol);
    op1(a, LDA_Z, G_ROOM); op0(a, ASL_A); op0(a, TAY);
    op2(a, LDA_AY, EXT_PTRS); op1(a, STA_Z, PAGE); op2(a, LDA_AY, EXT_PTRS + 1u); br(a, BEQ, l_doneband); /* taller room: spare row, never visible */
    op1(a, STA_Z, PAGE + 1u);
    op1(a, LDA_Z, XL); op0(a, LSR_A); op0(a, LSR_A); op0(a, LSR_A); op0(a, LSR_A); op0(a, LSR_A); op1(a, STA_Z, YPAGE);
    op1(a, LDA_Z, XH); op0(a, ASL_A); op0(a, ASL_A); op0(a, ASL_A); op1(a, ORA_Z, YPAGE); op0(a, TAY);
    jp(a, JMP, l_getblk);
    a_end(a);
    if (a->pc > 0xFF50u) { fprintf(stderr, "INTERNAL: bank 8 code too long\n"); exit(2); }
    printf("  Background runtime: %u bytes in bank 8, map expansion data %u bytes\n", a->pc - BG_CODE, p - EXT_PTRS);
}

/* Sprite parts the game drops because they fall outside its own 8-bit picture:
 * everything above line 0 and below line 246. Same tables and tests as the
 * game's draw loop at bank 1 $83E3/$867E. */
static void build_bank9(uint8_t *b9, const uint8_t *b1, const uint8_t *b0) {
    memcpy(b9, b1, 0x8000u);
    memcpy(b9 + 0x7F80u, b0 + 0x7F80u, 0x80u);
    emit_exit(b9, 0u);
    b9[0x7F53u] = JMP; b9[0x7F54u] = SPR_CODE & 0xFFu; b9[0x7F55u] = SPR_CODE >> 8;

    enum { XB=0x05, YB=0x07, PTR=0x09, CNT=0x0B, FLIP=0x0C, SLOT=0x0D, OUTX=0x0E, OUTY=0x0F, OUTYH=0x10, SEEN=0x11, EXTRA=0x12 };
    enum { s_slot, s_next, s_xok, s_x1, s_y1, s_yok, s_vis, s_noflip, s_t0, s_t3, s_tB, s_tneg, s_have,
           s_part, s_dxneg, s_dxpos, s_skip3, s_dyneg, s_emit, s_cont, s_leave, s_noinv, s_ccneg, s_ccdone, s_notplayer, s_next2, s_go, s_frame, s_dummy, s_nodummy };
    asm_t as, *a = &as;
    a_begin(a, b9, SPR_CODE);
    op2(a, STA_A, 0x4120u);                                   /* clear the queue */
    /* Room 10 stacks eight dummy sprites at X=0 to hit the console's 8-per-line
     * limit. A TV never shows them (left 8 pixels are blanked), so drop them. */
    op1(a, LDA_Z, G_ROOM); op1(a, CMP_I, 0x10u); br(a, BNE, s_nodummy);
    op2(a, LDA_A, 0x0707u); op2(a, 0x0D, 0x070Bu); op2(a, 0x0D, 0x0723u); br(a, BNE, s_nodummy); /* ORA abs */
    op1(a, LDA_I, 0xF8u); op1(a, LDX_I, 0x1Cu);
    L(a, s_dummy); op2(a, STA_AX, 0x0704u); op0(a, DEX); op0(a, DEX); op0(a, DEX); op0(a, DEX); br(a, BPL, s_dummy);
    L(a, s_nodummy);
    op1(a, LDY_I, 18); op1(a, STY_Z, SLOT);
    L(a, s_slot);
    op1(a, LDY_Z, SLOT);
    op2(a, LDA_AY, 0x02BEu); br(a, BNE, s_go); L(a, s_next2); jp(a, JMP, s_next);
    L(a, s_go);
    op2(a, LDA_AY, 0x0213u); op0(a, SEC); op1(a, SBC_Z, G_CAM_X); op1(a, STA_Z, XB);
    op2(a, LDA_AY, 0x0226u); op1(a, SBC_Z, G_CAM_X + 1u); op1(a, STA_Z, XB + 1u);
    br(a, BEQ, s_xok); op1(a, CMP_I, 1); br(a, BEQ, s_x1); op1(a, CMP_I, 0xFF); br(a, BNE, s_next2);
    op1(a, LDA_Z, XB); op1(a, CMP_I, 0xC0); br(a, BCC, s_next2); br(a, BCS, s_xok);
    L(a, s_x1); op1(a, LDA_Z, XB); op1(a, CMP_I, 0x40); br(a, BCS, s_next2);
    L(a, s_xok);
    op2(a, LDA_AY, 0x024Cu); op0(a, SEC); op1(a, SBC_Z, G_CAM_Y); op1(a, STA_Z, YB);
    op2(a, LDA_AY, 0x025Fu); op1(a, SBC_Z, G_CAM_Y + 1u); op1(a, STA_Z, YB + 1u);
    /* SEEN: did the game itself draw this one? */
    op1(a, LDX_I, 1); op1(a, LDA_Z, YB + 1u); br(a, BEQ, s_yok);
    op1(a, CMP_I, 1); br(a, BEQ, s_y1); op1(a, CMP_I, 0xFF); br(a, BNE, s_next2);
    op1(a, LDA_Z, YB); op1(a, CMP_I, 0xC0); br(a, BCS, s_yok);
    op1(a, CMP_I, 0x60); br(a, BCC, s_next2); br(a, BCS, s_vis); /* more than 160 lines above */
    L(a, s_y1); op1(a, LDA_Z, YB); op1(a, CMP_I, 0x60); br(a, BCS, s_next2);
    L(a, s_vis); op0(a, DEX);
    L(a, s_yok); op1(a, STX_Z, SEEN);

    op1(a, LDX_I, 0); op2(a, LDA_AY, 0x02D1u); op0(a, LSR_A); br(a, BCC, s_noflip); op1(a, LDX_I, 0x40);
    L(a, s_noflip); op1(a, STX_Z, FLIP);
    op1(a, LDX_I, 0); op0(a, TYA); br(a, BNE, s_notplayer);
    /* player: bobbing offset $CC, blink bits $F5 */
    op1(a, LDA_Z, 0xCC); br(a, BPL, s_ccneg); op1(a, DEC_Z, YB + 1u);
    L(a, s_ccneg); op0(a, CLC); op1(a, ADC_Z, YB); op1(a, STA_Z, YB); br(a, BCC, s_ccdone); op1(a, INC_Z, YB + 1u);
    L(a, s_ccdone); op1(a, LDX_Z, 0xF5);
    L(a, s_notplayer); op1(a, STX_Z, EXTRA);

    op2(a, LDA_AY, 0x030Au); op1(a, CMP_I, 0xFF); br(a, BNE, s_frame); jp(a, JMP, s_next); L(a, s_frame); op0(a, TAX);
    op0(a, TYA); br(a, BEQ, s_t0); op1(a, CMP_I, 3); br(a, BCC, s_t3); op1(a, CMP_I, 0x0B); br(a, BCC, s_tB);
    op1(a, LDY_Z, G_ROOM); op2(a, LDA_AY, 0x8A8Cu); br(a, BEQ, s_t0); br(a, BMI, s_tneg);
    op2(a, LDA_AX, 0xAC17u); op0(a, TAY); op2(a, LDA_AX, 0xAB3Bu); jp(a, JMP, s_have);
    L(a, s_tneg); op2(a, LDA_AX, 0xADF0u); op0(a, TAY); op2(a, LDA_AX, 0xACF3u); jp(a, JMP, s_have);
    L(a, s_t0);   op2(a, LDA_AX, 0xAA3Cu); op0(a, TAY); op2(a, LDA_AX, 0xA93Du); jp(a, JMP, s_have);
    L(a, s_t3);   op2(a, LDA_AX, 0xB142u); op0(a, TAY); op2(a, LDA_AX, 0xB113u); jp(a, JMP, s_have);
    L(a, s_tB);   op2(a, LDA_AX, 0xAFBFu); op0(a, TAY); op2(a, LDA_AX, 0xAEEDu);
    L(a, s_have); op1(a, STA_Z, PTR); op1(a, STY_Z, PTR + 1u);

    op1(a, LDY_I, 0); op1(a, LDA_IY, PTR); br(a, BEQ, s_next); op1(a, STA_Z, CNT);
    L(a, s_part);
    op0(a, INY); op1(a, LDA_IY, PTR);                         /* dx */
    op1(a, LDX_Z, FLIP); br(a, BEQ, s_noinv); op1(a, EOR_I, 0xFF); op0(a, CLC); op1(a, ADC_I, 1);
    L(a, s_noinv);
    op1(a, LDX_I, 0); op1(a, CMP_I, 0); br(a, BPL, s_dxpos); op0(a, DEX);
    L(a, s_dxpos); op0(a, CLC); op1(a, ADC_Z, XB); op1(a, STA_Z, OUTX); op0(a, TXA); op1(a, ADC_Z, XB + 1u);
    br(a, BNE, s_skip3);
    op0(a, INY); op1(a, LDX_I, 0); op1(a, LDA_IY, PTR); br(a, BPL, s_dyneg); op0(a, DEX);   /* dy */
    L(a, s_dyneg); op0(a, CLC); op1(a, ADC_Z, YB); op1(a, STA_Z, OUTY); op0(a, TXA); op1(a, ADC_Z, YB + 1u); op1(a, STA_Z, OUTYH);
    br(a, BNE, s_emit);                                       /* off the game's picture */
    op1(a, LDA_Z, SEEN); br(a, BEQ, s_emit);
    op1(a, LDA_Z, OUTY); op1(a, CMP_I, 247); br(a, BCS, s_emit);
    op0(a, INY); op0(a, INY); jp(a, JMP, s_cont);
    L(a, s_emit);
    op1(a, LDA_Z, OUTX); op2(a, STA_A, 0x4121u);
    op1(a, LDA_Z, OUTY); op0(a, CLC); op1(a, ADC_I, 1); op2(a, STA_A, 0x4122u); /* hardware sprites show one line lower */
    op1(a, LDA_Z, OUTYH); op1(a, ADC_I, 0); op2(a, STA_A, 0x4123u);
    op0(a, INY); op1(a, LDA_IY, PTR); op2(a, STA_A, 0x4124u);
    op0(a, INY); op1(a, LDA_IY, PTR); op1(a, EOR_Z, FLIP); op1(a, ORA_Z, EXTRA); op2(a, STA_A, 0x4125u);
    jp(a, JMP, s_cont);
    L(a, s_skip3); op0(a, INY); op0(a, INY); op0(a, INY);
    L(a, s_cont); op1(a, DEC_Z, CNT); br(a, BNE, s_part);

    L(a, s_next); op1(a, DEC_Z, SLOT); br(a, BMI, s_leave); jp(a, JMP, s_slot);
    L(a, s_leave); emit_leave(a);
    a_end(a);
    if (a->pc > 0x8A8Cu) { fprintf(stderr, "INTERNAL: bank 9 code too long\n"); exit(2); }
    printf("  Sprite runtime: %u bytes in bank 9\n", a->pc - SPR_CODE);
}

/* position of the last folder separator, or NULL */
static const char *last_sep(const char *path) {
    const char *sep = strrchr(path, '/');
#ifdef _WIN32
    const char *b = strrchr(path, '\\');
    if (b && (!sep || b > sep)) sep = b;
#endif
    return sep;
}

static void make_default_out_path(const char *in_path, char *out, size_t out_sz) {
    const char *dot = strrchr(in_path, '.'), *sep = last_sep(in_path);
    size_t stem = (dot && (!sep || dot > sep)) ? (size_t)(dot - in_path) : strlen(in_path);
    snprintf(out, out_sz, "%.*s (Vert).nes", (int)stem, in_path);
}

/* the one game this program knows? (iNES header of any kind + exact PRG) */
static bool is_the_game(const uint8_t *buf, size_t len, char *sha1_hex) {
    uint8_t digest[20];
    sha1_hex[0] = 0;
    if (len < 16u + IS_SRC_PRG_SIZE || memcmp(buf, "NES\x1A", 4) != 0) return false;
    ww_sha1(buf + 16u, IS_SRC_PRG_SIZE, digest);
    ww_sha1_hex(digest, sha1_hex);
    return strcmp(sha1_hex, IS_SRC_SHA1) == 0;
}

/* look through the .nes files in the program's own folder */
static bool find_game(const char *self, char *found, size_t found_sz) {
    const char *sep = last_sep(self);
    char dir[1024];
    snprintf(dir, sizeof dir, "%.*s", sep ? (int)(sep - self) + 1 : 2, sep ? self : "./");
    DIR *d = opendir(dir);
    if (!d) return false;
    bool ok = false;
    for (struct dirent *e; !ok && (e = readdir(d)) != NULL; ) {
        size_t n = strlen(e->d_name), len = 0;
        char hex[41];
        if (n < 5 || e->d_name[0] == '.' || (strcmp(e->d_name + n - 4, ".nes") != 0 && strcmp(e->d_name + n - 4, ".NES") != 0)) continue;
        if (snprintf(found, found_sz, "%s%s", dir, e->d_name) >= (int)found_sz) continue;
        uint8_t *buf = read_file(found, &len);
        /* 256KB only: skips files this program made, which hold the same first 256KB */
        ok = buf && len < 16u + IS_SRC_PRG_SIZE + 1024u && is_the_game(buf, len, hex);
        free(buf);
    }
    closedir(d);
    return ok;
}

static int convert(const char *in_path, const char *out_path) {
    size_t in_len = 0;
    uint8_t *in_buf = read_file(in_path, &in_len);
    if (!in_buf) { fprintf(stderr, "ERROR: cannot read %s\n", in_path); return 1; }

    char sha1_hex[41];
    if (in_len > 4 && memcmp(in_buf, "PK\x03\x04", 4) == 0) {
        fprintf(stderr, "This is a zip file. Unzip it first and use the .nes file inside.\n");
        free(in_buf); return 1;
    }
    if (in_len == 16u + IS_DST_PRG_SIZE + NESV3_FOOTER_SIZE && memcmp(in_buf + 16u + IS_DST_PRG_SIZE, "NESV", 4) == 0) {
        fprintf(stderr, "This file is already the upright version. Use the original game file.\n");
        free(in_buf); return 1;
    }
    if (!is_the_game(in_buf, in_len, sha1_hex)) {
        fprintf(stderr, "This is not the game file this program needs:\n"
                        "  Ironsword: Wizards & Warriors II, USA version, unmodified, .nes format\n"
                        "  (SHA-1 without the 16-byte header: " IS_SRC_SHA1 ")\n");
        if (sha1_hex[0]) fprintf(stderr, "  (this file has:                    %s)\n", sha1_hex);
        free(in_buf); return 1;
    }
    uint8_t digest[20];
    ww_sha1(in_buf + 16u, IS_SRC_PRG_SIZE, digest);

    printf("Found the game: %s\n", in_path);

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
    uint8_t *b9 = out + 16u + 9u * 0x8000u;

    build_bank8(b8, out + 16u + 5u * 0x8000u, b0);
    build_bank9(b9, out + 16u + 1u * 0x8000u, b0);

    /* Bank 0 NMI trampoline: $FFE3 JMP ($0452) -> JMP $FF54 */
    b0[0x7FE3u] = 0x4C; b0[0x7FE4u] = 0x54; b0[0x7FE5u] = 0xFF;
    static const uint8_t b0_enter[] = {
        0x08,                   /* PHP */
        0x48,                   /* PHA */
        0x8A, 0x48,             /* TXA; PHA */
        0x98, 0x48,             /* TYA; PHA */
        0xA9, 0x08,             /* LDA #$08 (Bank 8) */
        0x8D, 0x00, 0x80,       /* STA $8000 */
        0x4C, 0x00, 0xFA        /* (bank 8 has the JMP at this address) */
    };
    memcpy(b0 + 0x7F54u, b0_enter, sizeof(b0_enter));
    static const uint8_t b0_exit[] = {
        0x68, 0xA8,             /* PLA; TAY */
        0x68, 0xAA,             /* PLA; TAX */
        0x68,                   /* PLA */
        0x28,                   /* PLP */
        0x6C, 0x52, 0x04        /* JMP ($0452) */
    };
    memcpy(b0 + 0x7F70u, b0_exit, sizeof(b0_exit));

    /* The game swaps tile $B8 into the picture every frame as the pixel that sprite 0
     * hits. The core tests sprite 0 by line only, so keep the real tile there:
     * bank 0 $8CD6 LDA #$B8 -> LDA $3F (the tile it just read). */
    if (b0[0x0CD6u] != 0xA9 || b0[0x0CD7u] != 0xB8) { fprintf(stderr, "INTERNAL: marker code not found\n"); return 1; }
    b0[0x0CD6u] = 0xA5; b0[0x0CD7u] = 0x3F;

    if (!apply_spawn_patches(out + 16u)) { fprintf(stderr, "INTERNAL: spawn code not found\n"); free(out); return 1; }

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

    printf("Done. The upright game is:\n  %s\n", out_path);
    return 0;
}

static int run(int argc, char **argv) {
    char in[1024], out[1100];
    printf("vertnes-ironsword " VERSION " - upright Ironsword: Wizards & Warriors II\n\n");
    if (argc >= 2 && (strcmp(argv[1], "-h") == 0 || strcmp(argv[1], "--help") == 0)) {
        printf("Usage: vertnes-ironsword [game.nes [upright.nes]]\n"
               "Without a file name it looks for the game in its own folder.\n");
        return 0;
    }
    if (argc < 2 && !find_game(argv[0], in, sizeof in)) {
        fprintf(stderr, "No game found. Put your Ironsword .nes file (USA version, unzipped) in the\n"
                        "same folder as this program and start it again, or drop the file on it.\n");
        return 2;
    }
    const char *in_path = argc >= 2 ? argv[1] : in;
    make_default_out_path(in_path, out, sizeof out);
    return convert(in_path, argc >= 3 ? argv[2] : out);
}

int main(int argc, char **argv) {
    int rc = run(argc, argv);
#ifdef _WIN32
    /* started by double-click or drag and drop: keep the window open */
    DWORD pids[2];
    if (GetConsoleProcessList(pids, 2) == 1) { printf("\nPress Enter to close."); fflush(stdout); getchar(); }
#endif
    return rc;
}
