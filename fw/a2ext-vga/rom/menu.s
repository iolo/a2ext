; Native port of AppleII-VGA config-disk/STARTUP.bas (MIT, see ../LICENSE).
; No Applesoft program, DOS buffers or screen holes used for scratch storage.
.setcpu "6502"
src = $06
dst = $08
row = $0a
slotx = $0b
key = $0c

.repeat 7, i
.scope
slot = i+1
.segment .sprintf("io_sel%d", slot)
entry:
    php
    sei
    cld
    pha
    txa
    pha
    tya
    pha
    ; PR#n routes COUT here. Restore the normal screen vector.
    lda #$f0
    sta $36
    lda #$fd
    sta $37
    ldx #6
save:
    lda src,x
    pha
    dex
    bpl save
    lda $07f8
    pha
    lda #$c0+slot
    sta $07f8
    lda #slot*16
    sta slotx
    jsr verify
    bcs invalid_rom
    jsr menu
    jmp finish_menu
invalid_rom:
    jsr print_result
finish_menu:
    jsr install_exit
    pla
    sta $07f8
    ldx #0
restore:
    pla
    sta src,x
    inx
    cpx #7
    bne restore
    pla
    tay
    pla
    tax
    pla
    jmp $02f8
install_exit:
    ; Fetching even one more Cnxx instruction after CFFF would reselect
    ; this slot. Finish in the tail of the Monitor input buffer instead.
    ldx #4
copy_exit:
    lda release,x
    sta $02f8,x
    dex
    bpl copy_exit
    rts
release:
    bit $cfff
    plp
    rts
; Check every byte of the six menu pages as data before executing any
; expansion opcode. The instruction after CFFF reselects this slot.
verify:
    bit $cfff
    ldx #0
    lda #0
sum:
.repeat 6, page
    clc
    adc $c800 + page*$100,x
.endrepeat
    inx
    bne sum
    cmp expected
    bne bad
    lda $c800
    cmp #$8d
    bne bad
    clc
    rts
bad:
    sec
    rts

    .res $a0 - (* - entry), 0
; Monitor-only CnA0G test. No calls into expansion ROM.
probe:
    php
    sei
    cld
    jsr verify
    jsr print_result
    jsr install_exit
    jmp $02f8
print_result:
    ldx #0
    bcs print
    ldx #9
print:
    lda messages,x
    beq printed
    ora #$80
    jsr $fdf0
    inx
    bne print
printed:
    rts
messages:
    .byte "C8 FAIL",13,0,"C8 OK",13,0
    .res $f0 - (* - entry), 0
expected:
    .byte 0 ; filled by seal.py after linking
.assert * - entry <= 255, error, "slot bootstrap overflow"
.endscope
.endrep

.segment "io_strb"
menu:
    ; Enter from a main-memory 40-column prompt.
    sta $c000
    sta $c004
    sta $c00c
    sta $c00e
    bit $c054
    bit $c051
    bit $c052
    bit $c010
main:
    lda #<screen
    ldx #>screen
    jsr show
    lda slotx
    lsr
    lsr
    lsr
    lsr
    ora #$b0
    sta $0424
waitkey:
    jsr getkey
    cmp #27
    beq quit
    cmp #'Q'
    beq quit
    cmp #'V'
    beq viewer
    cmp #'P'
    beq pattern
    cmp #'F'
    beq font
    cmp #'T'
    beq triangles
    cmp #'I'
    beq about
    cmp #'S'
    beq saveconfig
    ldx #commands_end-commands-3
find:
    cmp commands,x
    beq send
    dex
    dex
    dex
    bpl find
    bmi waitkey
send:
    lda commands+1,x
    clc
    adc slotx
    tay
    lda commands+2,x
    sta $c080,y
    jmp waitkey
quit:
    jsr clear
    rts
viewer:
    jmp viewchars
pattern:
    jmp colors
triangles:
    jmp preview
about:
    lda #<credits
    ldx #>credits
    jsr show
    jsr getkey
    jmp main
font:
    lda #<fonts
    ldx #>fonts
    jsr show
    jsr getkey
    cmp #'0'
    bcc invalid
    cmp #':'
    bcc digit
    cmp #'A'
    bcc invalid
    cmp #'G'
    bcs invalid
    sec
    sbc #7
digit:
    sec
    sbc #'0'-$10
    ldx slotx
    sta $c084,x
invalid:
    jmp main
saveconfig:
    lda #<confirm
    ldx #>confirm
    jsr show
    jsr getkey
    cmp #'Y'
    bne cancel
    ldx slotx
    lda #2
    sta $c084,x
    ; +5 returns busy ($80), verified (1), or an error (2-4).
    lda #0
    sta row
    lda #8
    sta key
    ldy #0
poll:
    lda $c085,x
    cmp #1
    beq quit
    cmp #2
    bcc pending
    cmp #5
    bcc failed
pending:
    dey
    bne poll
    dec row
    bne poll
    dec key
    bne poll
    lda #5
failed:
    ; Fixed-width messages, including the terminator.
    sec
    sbc #2
    asl
    asl
    asl
    asl
    clc
    adc #<failure
    ldx #>failure
    bcc :+
    inx
:
    jsr show
    jsr getkey
cancel:
    jmp main

getkey:
    lda $c000
    bpl getkey
    bit $c010
    and #$7f
    cmp #'a'
    bcc done
    and #$df
done:
    rts

; Direct screen access keeps C800 mapped even with IIe firmware installed.
setrow:
    lda rowslo,x
    sta dst
    lda rowshi,x
    sta dst+1
    rts
clear:
    ldx #23
nextrow:
    jsr setrow
    ldy #39
    lda #$a0
blank:
    sta (dst),y
    dey
    bpl blank
    dex
    bpl nextrow
    rts
show:
    sta src
    stx src+1
    jsr clear
    ldx #0
line:
    jsr setrow
    ldy #0
char:
    lda (src),y
    beq done
    cmp #13
    beq newline
    ora #$80
    sta (dst),y
    iny
    bne char
newline:
    tya
    sec
    adc src
    sta src
    bcc :+
    inc src+1
:   inx
    bne line
viewchars:
    jsr clear
    ldx #0
    lda #0
    sta key
:   jsr setrow
    ldy #0
:   lda key
    sta (dst),y
    inc key
    iny
    cpy #32
    bne :-
    inx
    cpx #8
    bne :--
    jsr getkey
    jmp main
colors:
    bit $c056
    bit $c050
    ldx #23
:   jsr setrow
    ldy #39
:   tya
    lsr
    and #15
    sta key
    asl
    asl
    asl
    asl
    ora key
    sta (dst),y
    dey
    bpl :-
    dex
    bpl :--
    jsr getkey
    bit $c051
    jmp main

preview:
    ldx slotx
    lda #1
    sta $c088,x
again:
    jsr getkey
    cmp #'R'
    beq sharp
    cmp #'H'
    bne finish
    lda #$80
    bne change
sharp:
    lda #0
change:
    sta $c087,x
    jmp again
finish:
    lda #0
    sta $c088,x
    jmp main

rowslo:
.repeat 24, i
    .byte <($400+(i .mod 8)*128+(i/8)*40)
.endrep
rowshi:
.repeat 24, i
    .byte >($400+(i .mod 8)*128+(i/8)*40)
.endrep

commands:
    .byte "1",0,1, "2",0,2
    .byte "3",1,1, "4",1,2, "5",1,3
    .byte "6",1,16, "7",1,32, "8",1,48
    .byte "9",1,64, "0",1,128
    .byte "M",6,128, "C",6,0, "H",7,128, "R",7,0
    .byte "D",4,0, "L",4,1
commands_end:
screen:
    .byte " A2EXT VGA    /    SETUP       SLOT ?",13
    .byte " -------------------------------------",13,13
    .byte " SCANLINES     1 ON       2 OFF",13,13
    .byte " FOREGROUND    3 WHITE 4 GREEN 5 AMBER",13
    .byte " BACKGROUND    6 BLACK 7 GREEN 8 AMBER",13
    .byte " TEXT TINT     9 ALWAYS   0 MONO ONLY",13,13
    .byte " DISPLAY       M MONO     C COLOR",13
    .byte " HIRES         H SMOOTH   R SHARP",13
    .byte " T TRIANGLES   H/R COMPARE IN PREVIEW",13
    .byte " F SELECT FONT       V VIEW CHARACTERS",13
    .byte " P COLOR BARS        I ABOUT",13,13
    .byte " D LOAD DEFAULTS     L RELOAD SAVED",13,13
    .byte " S SAVE AND EXIT     Q EXIT UNSAVED",13,13
    .byte " CHANGES ARE LIVE.",13
    .byte " ANY KEY RETURNS FROM A PREVIEW.",0
fonts:
    .byte " CHARACTER SET   /   PRESS 0-F",13,13
.ifdef IIPLUS
    .byte " 0 US      1 VIDEX 1     2 VIDEX 2",13
    .byte " 3 PIG     4 KATAKANA    5 CYRILLIC",13
    .byte " 6-F DEFAULT",0
.else
    .byte " 0 US ENHANCED     1 US ORIGINAL",13
    .byte " 2 REACTIVE        3 UK",13
    .byte " 4 FRENCH CANADA   5 GERMAN",13
    .byte " 6 SPANISH         7 ITALIAN",13
    .byte " 8 HEBREW          9 SWEDISH FINNISH",13
    .byte " A CYRILLIC        B-F DEFAULT",0
.endif
credits:
    .byte " A2EXT VGA  /  APPLE II",13,13
    .byte " BASED ON APPLEII-VGA BY",13
    .byte " MARK AIKENS AND DAVID KUDER",13,13
    .byte " PRESS ANY KEY",0
confirm:
    .byte " SAVE SETTINGS TO FLASH AND EXIT?",13,13
    .byte " Y SAVE    ANY OTHER KEY CANCELS",0
failure:
    .byte " NO SAVE SPACE ",0
.assert * - failure = 1 * 16, error, "save messages must be 16 bytes each"
    .byte " VERIFY FAILED ",0
.assert * - failure = 2 * 16, error, "save messages must be 16 bytes each"
    .byte " COMMAND LOST  ",0
.assert * - failure = 3 * 16, error, "save messages must be 16 bytes each"
    .byte " SAVE TIMEOUT  ",0
.assert * - failure = 4 * 16, error, "save messages must be 16 bytes each"
.assert * - menu <= $600, error, "menu exceeds six checksummed pages"
