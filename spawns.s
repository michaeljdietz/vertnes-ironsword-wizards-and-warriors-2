; Where the game creates enemies and items.
;
; It puts them just outside its own picture: 48 pixels above the camera or 208 below it. In
; the tall view both places can be seen, so things popped into view. The view reaches at most
; 96 pixels above the camera and 279 below it.
;
; Only numbers inside the game's own instructions change. The tests make the same changes to
; the original game before they compare its memory with the upright one's.
ABOVE = 144
BELOW = 280

; enemies from a random side; the routine exists in banks 0 and 4
.bank 0
.org $F43D
    SBC #ABOVE
.org $F44F
    ADC #<BELOW
.org $F456
    ADC #>BELOW

.bank 4
.org $FA39
    SBC #ABOVE
.org $FA4B
    ADC #<BELOW
.org $FA52
    ADC #>BELOW

; enemies that only come from above
.bank 0
.org $AA2B
    SBC #ABOVE

; items of the room: brought in 112 pixels above the camera instead of 48
.org $EB5B
    CPY #256-112
