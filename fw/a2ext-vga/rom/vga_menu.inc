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
