; Native 6502 controls for the A2DVI renderer. No BASIC or disk required.
commands:
    .byte "1",0,1, "2",0,2
    .byte "3",1,0, "4",1,1, "5",1,2
    .byte "6",7,0, "7",7,1, "8",7,2
    .byte "M",6,128, "C",6,0, "D",4,0, "L",4,1
commands_end:
screen:
    .byte " A2EXT DVI    /    SETUP       SLOT ?",13
    .byte " -------------------------------------",13,13
    .byte " SCANLINES     1 ON       2 OFF",13,13
    .byte " DISPLAY       M MONO     C COLOR",13
    .byte " TEXT / MONO   3 WHITE 4 GREEN 5 AMBER",13,13
    .byte " LORES AND DOUBLE HIRES PALETTE",13
    .byte " 6 DEFAULT    7 ORIGINAL    8 IMPROVED",13,13
    .byte " F SELECT FONT       V VIEW CHARACTERS",13
    .byte " P COLOR BARS        I ABOUT",13,13
    .byte " D LOAD DEFAULTS     L RELOAD SAVED",13,13
    .byte " S SAVE AND EXIT     Q EXIT UNSAVED",13,13
    .byte " CHANGES ARE LIVE ON DVI.",13
    .byte " ANY KEY RETURNS FROM A PREVIEW.",0
