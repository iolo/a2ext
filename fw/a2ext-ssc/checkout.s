; Raw 6502 at $0C00. File modes use $1000-$8FFF, 128 bytes at a time.
.ifndef SLOT
SLOT = 2
.endif
.assert SLOT >= 1 .and SLOT <= 7, error, "SLOT must be 1..7"
DATA = $C088 + SLOT * 16
STATUS = DATA + 1
CONTROL = DATA + 3
COUT = $FDED

        jmp verify              ; CALL 3072
        jmp export              ; CALL 3075 (Apple to PC)
        jmp import              ; CALL 3078 (PC to Apple)
verify: lda #0
        beq start
export: lda #'R'
        bne start
import: lda #'W'
start:  sta mode
        tsx
        stx stack
        ldx #banner-text
        jsr print
        lda mode
        bne file
        ldx #pattern-text
        jsr print
file:
        lda #0
        sta CONTROL
        sta block
        sta load+1
        sta store+1
        lda #$10
        sta load+2
        sta store+2
        lda mode
        bne filemode
        ; Before sending the pattern, no reply can be valid yet.
        lda STATUS
        and #8
        beq next
        lda DATA
        sta actual
        ldx #stale-text
        jsr print
        lda actual
        jsr hex
        ldx #retry-text
        jmp report
filemode:
        lda mode
        jsr send
next:   lda #128
        sta count
        lda mode
        beq transmit
        jsr receive
        sta count
        jsr receive
        eor count
        cmp #$FF
        beq :+
        jmp bad
:       lda count
        beq complete
        cmp #129
        bcc :+
        jmp bad
:
        lda mode
        cmp #'W'
        bne transmit
        ldx #0
read:   jsr receive
store:  sta $1000,x
        inx
        cpx count
        bne read
transmit:
        ldx #0
write:  jsr value
        jsr send
        inx
        cpx count
        bne write
        lda mode
        cmp #'W'
        beq advance
        ldx #0
compare:
        jsr value
        sta expected
        jsr receive
        cmp expected
        bne mismatch_byte
        inx
        cpx count
        bne compare
advance:
        lda count
        cmp #128
        bne complete
        lda load+1
        eor #$80
        sta load+1
        sta store+1
        bne half
        inc load+2
        inc store+2
half:   inc block
        lda block
        and #15
        bne more
        lda #$AE                ; dot after each 2 KiB
        jsr COUT
more:   lda block
        beq complete
        jmp next
complete:
        lda #$CB
        jsr send
        jsr receive
        cmp #$CB
        bne bad
        ldx #passed-text
        jmp report
mismatch_byte:
        sta actual
        stx offset
        ldx #mismatch-text
        jsr print
        ldx #location-text
        jsr print
        lda block
        jsr hex
        ldx #byte-text
        jsr print
        lda offset
        jsr hex
        ldx #want-text
        jsr print
        lda expected
        jsr hex
        ldx #got-text
        jsr print
        lda actual
        jsr hex
        ldx #empty-text
        jmp report
bad:    ldx #mismatch-text
report: txa
        ldx stack
        txs                     ; unwind nested waits on timeout
        tax
        jsr print
        lda #$8D
        jmp COUT

hex:    pha
        lsr
        lsr
        lsr
        lsr
        jsr digit
        pla
        and #15
digit:  tax
        lda digits,x
        ora #$80
        jmp COUT
digits: .byte "0123456789ABCDEF"
offset: .byte 0
actual: .byte 0

; Keep the string offset across monitor calls.
print:  lda text,x
        beq printed
        txa
        pha
        lda text,x
        ora #$80
        jsr COUT
        pla
        tax
        inx
        bne print
printed:
        rts

value:  lda mode
        bne load
        txa
        eor block
        rts
load:   lda $1000,x
        rts

send:   sta outgoing
        lda #$10
        jsr wait
        lda outgoing
        sta DATA
        rts
receive:
        lda #8
        jsr wait
        lda DATA
        rts
wait:   sta mask
        lda #4
        sta ticks
        lda #0
        sta ticks+1
        ldy #0
poll:   lda STATUS
        and mask
        bne done
        dey
        bne poll
        dec ticks+1
        bne poll
        dec ticks
        bne poll
        ldx #txfail-text
        lda mask
        cmp #$10
        beq :+
        ldx #rxfail-text
:       jmp report
done:   rts
ticks:  .word 0
block:  .byte 0
mode:   .byte 0
count:  .byte 0
stack:  .byte 0
mask:   .byte 0
outgoing: .byte 0
expected: .byte 0

text:
banner:   .byte 13,"SSC CHECKOUT - SLOT ",$30+SLOT,13,0
pattern:  .byte "32K TEST - LOOPBACK OR PC HELPER",13,0
passed:   .byte 13,"PASS",0
mismatch: .byte 13,"DATA MISMATCH",0
txfail:   .byte 13,"TX TIMEOUT - NO SEND SPACE",0
rxfail:   .byte 13,"RX TIMEOUT - NO REPLY",0
location: .byte 13,"BLOCK $",0
byte:     .byte " BYTE $",0
want:     .byte 13,"EXPECTED $",0
got:      .byte " GOT $",0
stale:    .byte "RX BEFORE TEST $",0
retry:    .byte 13,"RESET AND RETRY",0
empty:    .byte 0
.assert *-text <= 256, error, "Message table too large"
