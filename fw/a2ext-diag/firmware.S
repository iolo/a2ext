.feature c_comments

/*

MIT License

Copyright (c) 2022 Oliver Schmidt (https://a2retro.de/)

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.

*/


.segment "io_strb"

; CnA0G reads the first eight bytes ("A2EXT DE") as a diagnostic.
copyright:
    .byte "A2EXT DEMO", $0D
    .byte "COPYRIGHT (C) 2026 DONGSU JANG", $0D
    .byte "HTTPS://GITHUB.COM/IOLO/A2EXT", $0D, $0D
    .byte "BASED ON A2PICO", $0D
    .byte "COPYRIGHT (C) 2022 OLIVER SCHMIDT", $0D
    .byte "HTTPS://A2RETRO.DE/", $0D, $0D
    .byte "PRESS ESC TO EXIT", $0D, $00
copyright_len = * - copyright - 1
.assert copyright_len < 256, error, "Banner must fit an 8-bit index"

.repeat 7, count
.scope
slot  = count + 1
datareg = $C080 + (slot << 4)
statusreg = datareg + 1

.segment .sprintf("io_sel%d",slot)

slot_start:
    ; Restore char output switch
    lda #<$FDF0
    ldx #>$FDF0
    sta $36     ; CSWL
    stx $37     ; CSWH

    ; Access expansion ROM
    lda #$C0 + slot
    sta $07F8   ; MSLOT
    bit $CFFF   ; CLRROM
    jsr banner

    ; Save caller flags and IRQ vector
    php
    sei
    lda $03FE   ; IRQLOCL
    ldx $03FF   ; IRQLOCH
    sta $0478 + slot
    stx $04F8 + slot

    ; Set IRQ vector
    lda #<interrupt
    ldx #>interrupt
    sta $03FE   ; IRQLOCL
    stx $03FF   ; IRQLOCH
    cli

    ; Idle polling never pushes a return address. Service the mailbox
    ; even when the keyboard is busy. BIT takes N/V from bits 7/6.
poll:
    lda $C000
    bpl receive
    bit $C010
    and #$7F
    cmp #$1B
    beq leave
    cmp #$0D
    bne transmit
    lda #$0A
transmit:
    bit statusreg
    bpl full
    sta datareg
receive:
    bit statusreg
    bvc poll
    lda datareg
    ora #$80
    jsr $FDED
    jmp poll
full:
    jsr $FF3A
    jmp receive

leave:
    sei
    lda $0478 + slot
    ldx $04F8 + slot
    sta $03FE
    stx $03FF
    plp
    rts

interrupt:
    sta statusreg
    lda $07F7
    eor #$80
    sta $07F7
    lda $45
    rti

    .res $80 - (* - slot_start), $00
banner:
    ; Discard the key latched before entry, including a stale Escape.
    bit $C010
    ldx #$00
    ; COUT may use X and change the expansion mapping. Keep the index
    ; on the stack and reselect our slot before fetching each character.
@1: txa
    pha
    bit $CFFF
    lda copyright,x
    ora #$80
    jsr $FDED
    pla
    tax
    inx
    cpx #copyright_len
    bcc @1
    rts

; Monitor entry CnA0G. Reselect before each byte. No loop branch or
; manually balanced stack: a missed iteration must never pop caller data.
    .res $a0 - (* - slot_start), $00
probe:
    lda #$C0 + slot
    sta $07F8
    .repeat 8, offset
        bit $CFFF
        lda copyright + offset
        jsr $FDDA   ; PRBYTE
    .endrepeat
    rts

.assert * - slot_start <= $100, error, "Slot code exceeds one page"
.endscope
.endrep
