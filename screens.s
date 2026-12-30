; The spell screen: places of the choices. The game puts the white frame there, too.
; runtime.s moves the rest of the screen.
.bank 0

; QUIT, at the lower end of the list
.org $D993
    LDA #$7B                    ; x
.org $D998
    LDA #$98                    ; y

; x, y of each spell, for lists of 1 to 6
ONE   = $7C                     ; the only column
LEFT  = $64                     ; two columns
RIGHT = $94
.org $EA91
    .byte ONE, 71
    .byte ONE, 51, ONE, 91
    .byte ONE, 31, ONE, 71, ONE, 111
    .byte LEFT, 51, LEFT, 91, RIGHT, 51, RIGHT, 91
    .byte LEFT, 31, LEFT, 71, LEFT, 111, RIGHT, 51, RIGHT, 91
    .byte LEFT, 31, LEFT, 71, LEFT, 111, RIGHT, 31, RIGHT, 71, RIGHT, 111
