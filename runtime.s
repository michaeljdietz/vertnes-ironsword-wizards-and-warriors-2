; Code added to Ironsword for the tall view, in the order it runs:
;   bank 0   the game's frame interrupt jumps here first
;   bank 8   works out the view and draws the extra background
;   bank 9   draws the enemies and items the game leaves out
;
; Bank 8 starts as a copy of bank 5 (the room maps), bank 9 as a copy of bank 1 (how
; objects look), so this code can read them. Assembled by kit/asm6502.c.

; ---- vertical NES core registers
VIEW_CTRL     = $4100
VIEW_TOP      = $4105       ; extra lines above the game's own picture
VIEW_BOTTOM   = $4106       ; extra lines below it
STATUS_MODE   = $4107
STATUS_LINE   = $4108       ; first line of the game's status bar
STATUS_H      = $4109
BLANK_COLOR   = $410A
FREE_TIME     = $410E       ; 1: what runs now costs the game no time
BAND_SELECT   = $4110       ; 0 above, 1 below, 2 left edge column
BAND_COLUMN   = $4111
BAND_ROW      = $4112
BAND_TILE     = $4113       ; also moves to the next column
BAND_COLORS   = $4114
BAND_FINE_X   = $4115
BAND_FINE_Y   = $4116
BAND_CLEAR    = $4117
SPR_CLEAR     = $4120
SPR_X         = $4121
SPR_Y         = $4122
SPR_Y_HI      = $4123
SPR_TILE      = $4124
SPR_ATTR      = $4125       ; also adds the sprite

VIEW_ON       = $0F         ; tall view, extra sprites, no flicker, extra background
EDGE_OFF      = $04         ; for BAND_CLEAR
BANK_SWITCH   = $8000

; ---- the picture
VIEW_H        = 280         ; lines of the level in the tall view
GAME_H        = 177         ; of these the game draws itself: its split comes after line 176
GAME_H_TILES  = 176         ; the same in whole tiles, and the rest
GAME_H_FINE   = 1
STATUS_LINES  = 63          ; 240 - GAME_H
EXTRA_LINES   = 103         ; VIEW_H - GAME_H
TOP_LINES     = 60          ; how many of them go above, unless the level ends there
FLOOR_LINES   = 24          ; one-page rooms: 256 lines + 24 = VIEW_H
SPLIT_LINE    = 175         ; where the game parks sprite 0 in live play

; ---- the game's memory
g_scroll_x    = $02         ; what the next frame will be drawn with
g_tile        = $3F
g_page_grid   = $31
g_page_table  = $33
g_block_table = $35
g_last_page_x = $40
g_last_page_y = $41
g_room        = $42
g_cam_x       = $53
g_cam_y       = $55
g_bob         = $CC         ; the knight's up and down while he walks
g_backdrop    = $DE
g_blink       = $F5         ; the knight's attribute bits
g_x_lo        = $0213       ; objects 0-18: the knight, 2 effects, 8 items, 8 enemies
g_x_hi        = $0226
g_y_lo        = $024C
g_y_hi        = $025F
g_state       = $02BE       ; 0 = free
g_mirror      = $02D1
g_frame       = $030A       ; which look, $FF = none
g_row_offset  = $038B
g_handler     = $0452       ; what the frame interrupt runs:
PLAYING       = $BA66
PAUSED        = $B543
g_sprites     = $0700

; ---- the game's object looks, low and high address bytes (copied to bank 9)
g_room_look   = $8A8C       ; per room: which enemy set
KNIGHT_LO     = $A93D
KNIGHT_HI     = $AA3C
LOOK_A_LO     = $AB3B
LOOK_A_HI     = $AC17
LOOK_B_LO     = $ACF3
LOOK_B_HI     = $ADF0
ITEM_LO       = $AEED
ITEM_HI       = $AFBF
EFFECT_LO     = $B113
EFFECT_HI     = $B142

; ---- rooms that need special care
ROOM_DUMMIES  = $10
ROOM_DRAGON   = $21
ROOM_SHOP     = $3E

; ---- our memory
; Zero page $05-$17 is free in live play: the game's interrupt never returns to the code it
; interrupted, and the game sets these bytes before it reads them.
; Use no other memory. $0454-$045D is the inventory, $067A-$0699 belongs to the sound.
; The game never touches $0447-$044E, which hold what was drawn last.
drawn_key     = $0447       ; same layout as new_key
drawn_cam_y   = $0448
drawn_top     = $044A
drawn_cam_x   = $044C
drawn_edge_x  = $044E
KEY_LENGTH    = 8

new_key       = $05         ; room; all others without the part inside a tile:
key_cam_y     = $06         ;   camera Y + 1
key_top       = $08         ;   first line of the tall view
key_cam_x     = $0A         ;   camera X + 7
key_edge_x    = $0C         ;   camera X, low byte
temp          = $0D

block         = $05         ; while drawing rows
page          = $07
map_x         = $09
map_y         = $0B
rows_left     = $0D
band_row      = $0E
tiles_left    = $0F
ring_column   = $10
colors        = $11
page_row      = $12
tile_row      = $13
block_row     = $14
first_x       = $15         ; first map column (2 bytes)
row_tiles     = $17         ; tiles per row

obj_x         = $05         ; while drawing objects: place in the game's picture
obj_y         = $07
layout        = $09
parts_left    = $0B
mirror        = $0C
slot          = $0D
part_x        = $0E
part_y        = $0F
game_drew_it  = $11
extra_attr    = $12

FLOOR_TABLE   = $85D8       ; bank 8: per one-page room the blocks under its floor (add_floors)

; ==== bank 0: way in and out ================================================
.bank 0
.org $8CD6
    LDA g_tile                  ; was LDA #$B8, a marker tile for the split. The core needs no marker

.org $FFE3
    JMP enter                   ; was JMP (g_handler)

.org $FF54
enter:
    PHP
    PHA
    TXA
    PHA
    TYA
    PHA
    LDA #8
    STA BANK_SWITCH             ; bank 8 goes on at the next address
    JMP draw_view

.org $FF70
    PLA                         ; back from bank 8 or 9
    TAY
    PLA
    TAX
    PLA
    PLP
    JMP (g_handler)

; ==== bank 8: the view and the extra background =============================
.bank 8
.org $FF50
switch_bank:
    STA BANK_SWITCH             ; to bank 9, which goes on at the next address

.org $FF5F
    JMP draw_view

.org $FF6B
leave_bank:
    LDA #0
    STA BANK_SWITCH             ; bank 0 goes on at the next address

.org $FA00
draw_view:
    LDA #1
    STA FREE_TIME

    ; paused: leave the picture as it is
    LDA g_handler
    CMP #<PAUSED
    BNE not_paused
    LDA g_handler+1
    CMP #>PAUSED
    BNE not_paused
    STA SPR_CLEAR               ; the game hides its sprites too
leave_tiles:
    LDA #0
    STA FREE_TIME
    JMP leave_bank
not_paused:
    ; in live play sprite 0 is parked at the split
    LDA g_handler
    CMP #<PLAYING
    BNE not_playing
    LDA g_handler+1
    CMP #>PLAYING
    BNE not_playing
    LDA g_sprites
    CMP #SPLIT_LINE
    BEQ playing
not_playing:
    LDA #0
    STA VIEW_CTRL
    LDA #$FF
    STA drawn_key               ; no such room: forces a redraw
    JMP leave_tiles

playing:
    ; Sprite 0 is only the split marker. The core needs its Y, not its pixels.
    LDA #$60
    STA g_sprites+2             ; flipped, column 0 is empty
    LDA #$FF
    STA g_sprites+3

    ; top = line of the map shown at the top of the tall view
    ;     = camera Y - TOP_LINES, kept between 0 and map height - VIEW_H
    LDA g_cam_y
    SEC
    SBC #TOP_LINES
    STA key_top
    LDA g_cam_y+1
    SBC #0
    STA key_top+1
    BCC top_is_zero
    LDY g_last_page_y
    BEQ top_is_zero             ; one page and its extra floor: never scrolls
    DEY
    STY temp                    ; limit = pages*256 - VIEW_H
    LDA #256-FLOOR_LINES
    CMP key_top
    LDA temp
    SBC key_top+1
    BCS top_known
    LDA #256-FLOOR_LINES
    STA key_top
    LDA temp
    STA key_top+1
    JMP top_known
top_is_zero:
    LDA #0
    STA key_top
    STA key_top+1
top_known:
    ; the game picture sits (camY - top) lines down; the rest goes below it
    LDA g_cam_y
    SEC
    SBC key_top
    STA temp
    STA VIEW_TOP
    LDA #EXTRA_LINES
    SEC
    SBC temp
    STA VIEW_BOTTOM
    LDA #1
    STA STATUS_MODE
    LDA #GAME_H
    STA STATUS_LINE
    LDA #STATUS_LINES+1
    STA STATUS_H                ; one spare line keeps the total at 344
    LDA g_backdrop
    STA BLANK_COLOR
    LDA #VIEW_ON
    STA VIEW_CTRL

    ; the edge column first: cores before 3.0.2 take it for band 0, which is rewritten below
    LDA #2
    STA BAND_SELECT
    LDA g_scroll_x
    STA BAND_FINE_X
    LDA key_top
    AND #7
    STA BAND_FINE_Y
    LDA g_room
    CMP #ROOM_SHOP
    BNE edge_wanted
    LDA #EDGE_OFF               ; the shop never scrolls and mixes color sets
    STA BAND_CLEAR
edge_wanted:
    LDA #0
    STA BAND_SELECT
    LDA g_scroll_x
    STA BAND_FINE_X
    LDA key_top
    AND #7
    STA BAND_FINE_Y
    LDA #1
    STA BAND_SELECT
    LDA g_scroll_x
    STA BAND_FINE_X
    LDA g_cam_y
    CLC
    ADC #GAME_H_FINE
    AND #7
    STA BAND_FINE_Y

    ; tiles only change when the view crosses an 8-pixel line or the room changes
    LDA g_room
    STA new_key
    LDA g_cam_y
    CLC
    ADC #GAME_H_FINE
    PHP
    AND #$F8
    STA key_cam_y
    PLP
    LDA g_cam_y+1
    ADC #0
    STA key_cam_y+1
    LDA key_top
    AND #$F8
    STA key_top
    LDA g_cam_x
    CLC
    ADC #7
    PHP
    AND #$F8
    STA key_cam_x
    PLP
    LDA g_cam_x+1
    ADC #0
    STA key_cam_x+1
    LDA g_cam_x
    AND #$F8
    STA key_edge_x
    LDX #KEY_LENGTH-1
compare_key:
    LDA new_key,X
    CMP drawn_key,X
    BNE redraw
    DEX
    BPL compare_key
    JMP sprites_next
redraw:
    LDX #KEY_LENGTH-1
store_key:
    LDA new_key,X
    STA drawn_key,X
    DEX
    BPL store_key

    ; first ring column: the first whole tile column, as the game does
    LDA g_scroll_x
    CLC
    ADC #7
    ROR
    LSR
    LSR
    AND #31
    STA ring_column

    LDX #0
    LDA g_room
    CMP #ROOM_DRAGON
    BNE colors_known
    INX
colors_known:
    STX colors

    ; left edge column: 36 map rows from the top, one tile each
    LDA #2
    STA BAND_SELECT
    LDA drawn_edge_x
    STA first_x
    LDA g_cam_x+1
    STA first_x+1
    LDA #1
    STA row_tiles
    LDA #36
    STA rows_left
    LDA drawn_top
    STA map_y
    LDA drawn_top+1
    STA map_y+1
    JSR draw_rows
    LDA drawn_cam_x
    STA first_x
    LDA drawn_cam_x+1
    STA first_x+1
    LDA #32
    STA row_tiles

    ; band 0, above: map rows top/8 to (camera Y + 1)/8
    LDA #0
    STA BAND_SELECT
    LDA drawn_cam_y
    SEC
    SBC drawn_top
    LSR
    LSR
    LSR
    PHA
    CLC
    ADC #1
    STA rows_left
    LDA drawn_top
    STA map_y
    LDA drawn_top+1
    STA map_y+1
    LDA g_room
    CMP #ROOM_SHOP
    BNE shop_checked
    LDA #2
    STA colors                  ; the shop's roof uses color set 2
shop_checked:
    JSR draw_rows

    ; band 1, below: map rows (camera Y + GAME_H)/8 to top/8 + 35: 14 rows less those above
    LDA #1
    STA BAND_SELECT
    PLA
    STA rows_left
    LDA #14
    SEC
    SBC rows_left
    STA rows_left
    LDA drawn_cam_y
    CLC
    ADC #GAME_H_TILES
    STA map_y
    LDA drawn_cam_y+1
    ADC #0
    STA map_y+1
    LDA colors
    BEQ lower_colors
    LDA #1
    STA colors
lower_colors:
    JSR draw_rows

sprites_next:
    LDA #9
    JMP switch_bank

; ---- draw rows_left map rows from line map_y into the selected band
draw_rows:
    LDA #0
    STA band_row
draw_row:
    LDA first_x
    STA map_x
    LDA first_x+1
    STA map_x+1
    LDA row_tiles
    STA tiles_left
    LDX ring_column
    STX BAND_COLUMN
    LDA band_row
    STA BAND_ROW
    LDA map_y
    LSR
    AND #$0C                    ; tile row inside the block, times 4
    STA tile_row
    LDA map_y
    LSR
    LSR
    AND #$38                    ; block row inside the page, times 8
    STA block_row
    LDY map_y+1
    LDA g_last_page_y
    CMP map_y+1
    BCS row_in_map
    JMP floor_row
row_in_map:
    LDA g_row_offset,Y          ; where this row of pages starts in the grid
    STA page_row

next_page:
    LDA page_row
    CLC
    ADC map_x+1
    TAY
    LDA (g_page_grid),Y         ; page number -> address of its 64 blocks
    ASL
    TAY
    LDA (g_page_table),Y
    STA page
    INY
    LDA (g_page_table),Y
    STA page+1
next_block:
    LDA map_x
    LSR
    LSR
    LSR
    LSR
    LSR
    CLC
    ADC block_row               ; block column 0-7 and row
    TAY
read_block:
    LDA (page),Y                ; block number -> address of its 16 tiles
    ASL
    TAY
    LDA (g_block_table),Y
    STA block
    INY
    LDA (g_block_table),Y
    STA block+1
    LDA map_x
    LSR
    LSR
    LSR
    AND #3
    ORA tile_row                ; tile column 0-3 and row
    TAY
next_tile:
    LDA colors
    STA BAND_COLORS
    LDA (block),Y
    STA BAND_TILE
    INX
    CPX #32
    BNE same_ring_row
    LDX #0
    LDA band_row
    STA BAND_ROW                ; the core steps a row at column 31
same_ring_row:
    DEC tiles_left
    BEQ row_done
    INY
    LDA map_x
    CLC
    ADC #8
    STA map_x
    BCS page_crossed
    AND #31                     ; still inside this block?
    BNE next_tile
    LDA block_row               ; negative: this is extra floor
    BPL next_block
    BMI floor_block
page_crossed:
    INC map_x+1
    LDA g_last_page_x
    CMP map_x+1
    BCC row_done                ; past the map's right edge, never visible
    LDA block_row
    BPL next_page
    BMI floor_block

row_done:
    INC band_row
    LDA map_y
    CLC
    ADC #8
    STA map_y
    BCC same_page_row
    INC map_y+1
same_page_row:
    DEC rows_left
    BEQ rows_done
    JMP draw_row
rows_done:
    RTS

    ; below a one-page room: its extra floor. block_row = $80 marks it
floor_row:
    LDA #$80
    STA block_row
    LDA g_room
    CMP #ROOM_SHOP
    BNE floor_block
    LDA #$0C
    STA tile_row
floor_block:
    LDA g_room
    ASL
    TAY
    LDA FLOOR_TABLE,Y
    STA page
    LDA FLOOR_TABLE+1,Y
    BEQ rows_done               ; taller room: spare row, never visible
    STA page+1
    LDA map_x
    LSR
    LSR
    LSR
    LSR
    LSR
    STA page_row
    LDA map_x+1
    ASL
    ASL
    ASL
    ORA page_row
    TAY
    JMP read_block

; ==== bank 9: objects the game leaves out ===================================
; The game drops the parts of an object above line 0 and below line 246 of its picture.
; Same tables and tests as its own draw loop (bank 1, $83E3 and $867E).
.bank 9
.org $FF53
    JMP draw_objects

.org $FF6B
    LDA #0
    STA BANK_SWITCH             ; bank 0 goes on at the next address

.org $8000
draw_objects:
    STA SPR_CLEAR

    ; One room stacks eight dummy sprites at X=0 to hit the console's limit of 8 per line.
    ; A TV never shows them (the left 8 pixels are blanked), so hide them.
    LDA g_room
    CMP #ROOM_DUMMIES
    BNE no_dummies
    LDA g_sprites+7
    ORA g_sprites+11
    ORA g_sprites+35
    BNE no_dummies
    LDA #$F8
    LDX #$1C
hide_dummy:
    STA g_sprites+4,X
    DEX
    DEX
    DEX
    DEX
    BPL hide_dummy
no_dummies:
    LDY #18
    STY slot
next_object:
    LDY slot
    LDA g_state,Y
    BNE object_alive
skip_object:
    JMP object_done
object_alive:
    LDA g_x_lo,Y
    SEC
    SBC g_cam_x
    STA obj_x
    LDA g_x_hi,Y
    SBC g_cam_x+1
    STA obj_x+1
    BEQ x_in_reach
    CMP #1
    BEQ right_of_view
    CMP #$FF
    BNE skip_object
    LDA obj_x
    CMP #$C0
    BCC skip_object
    BCS x_in_reach
right_of_view:
    LDA obj_x
    CMP #$40
    BCS skip_object
x_in_reach:
    LDA g_y_lo,Y
    SEC
    SBC g_cam_y
    STA obj_y
    LDA g_y_hi,Y
    SBC g_cam_y+1
    STA obj_y+1
    ; did the game itself draw this one?
    LDX #1
    LDA obj_y+1
    BEQ sight_known
    CMP #1
    BEQ below_view
    CMP #$FF
    BNE skip_object
    LDA obj_y
    CMP #$C0
    BCS sight_known
    CMP #$60
    BCC skip_object
    BCS game_skipped_it         ; more than 160 lines above
below_view:
    LDA obj_y
    CMP #$60
    BCS skip_object
game_skipped_it:
    DEX
sight_known:
    STX game_drew_it

    LDX #0
    LDA g_mirror,Y
    LSR
    BCC not_mirrored
    LDX #$40
not_mirrored:
    STX mirror
    LDX #0
    TYA
    BNE not_the_knight
    ; the knight
    LDA g_bob
    BPL bob_known
    DEC obj_y+1
bob_known:
    CLC
    ADC obj_y
    STA obj_y
    BCC bob_added
    INC obj_y+1
bob_added:
    LDX g_blink
not_the_knight:
    STX extra_attr

    LDA g_frame,Y
    CMP #$FF
    BNE has_frame
    JMP object_done
has_frame:
    TAX
    TYA
    BEQ knight_layout
    CMP #3
    BCC effect_layout
    CMP #$0B
    BCC item_layout
    LDY g_room
    LDA g_room_look,Y
    BEQ knight_layout
    BMI look_b_layout
    LDA LOOK_A_HI,X
    TAY
    LDA LOOK_A_LO,X
    JMP have_layout
look_b_layout:
    LDA LOOK_B_HI,X
    TAY
    LDA LOOK_B_LO,X
    JMP have_layout
knight_layout:
    LDA KNIGHT_HI,X
    TAY
    LDA KNIGHT_LO,X
    JMP have_layout
effect_layout:
    LDA EFFECT_HI,X
    TAY
    LDA EFFECT_LO,X
    JMP have_layout
item_layout:
    LDA ITEM_HI,X
    TAY
    LDA ITEM_LO,X
have_layout:
    STA layout
    STY layout+1

    LDY #0
    LDA (layout),Y
    BEQ object_done
    STA parts_left
next_part:
    INY
    LDA (layout),Y              ; dx
    LDX mirror
    BEQ dx_as_is
    EOR #$FF
    CLC
    ADC #1
dx_as_is:
    LDX #0
    CMP #0
    BPL dx_known
    DEX
dx_known:
    CLC
    ADC obj_x
    STA part_x
    TXA
    ADC obj_x+1
    BNE skip_part
    INY
    LDX #0
    LDA (layout),Y
    BPL dy_known
    DEX
dy_known:
    CLC
    ADC obj_y
    STA part_y
    TXA
    ADC obj_y+1
    STA part_y+1
    BNE add_sprite              ; off the game's picture
    LDA game_drew_it
    BEQ add_sprite
    LDA part_y
    CMP #247
    BCS add_sprite
    INY
    INY
    JMP part_done
add_sprite:
    LDA part_x
    STA SPR_X
    LDA part_y
    CLC
    ADC #1
    STA SPR_Y                   ; hardware sprites show one line lower
    LDA part_y+1
    ADC #0
    STA SPR_Y_HI
    INY
    LDA (layout),Y
    STA SPR_TILE
    INY
    LDA (layout),Y
    EOR mirror
    ORA extra_attr
    STA SPR_ATTR
    JMP part_done
skip_part:
    INY
    INY
    INY
part_done:
    DEC parts_left
    BNE next_part

object_done:
    DEC slot
    BMI leave_sprites
    JMP next_object
leave_sprites:
    LDA #0
    STA FREE_TIME
    JMP leave_bank
