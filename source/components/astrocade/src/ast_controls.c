// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      ast_controls.c
//      Purpose :   The four controllers, and the keypad.
//      Date :      31st December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A controller is a pistol grip with a trigger, and a knob on top that goes eight ways and also turns, through most of a circle. It stays
//      where it
//      is left. Turning it right makes its number less.
//
//                              First               Second
//          Eight ways          The arrows          I, K, J, L
//          Trigger             Space               ;
//          Turn left, right    Z, X                U, O
//
//      Gamepads (input.c) are the first to the fourth. control.py and -hold can hold them as well.
//
//      The keypad has 24 keys, in four columns. The PC's keyboard is either the calculator's keys, by what is on them, or what BASIC has them for
//      : on that
//      one of the four in the bottom row is pressed first, to choose what the next one is. Here a letter does both, one after the other. The
//      words need
//      theirs, as BASIC doesn't know all of them by their letters : Ctrl and a letter here, or {RUN} in what is typed by -type.
//

#include <stdio.h>
#include <string.h>
#include "common_module.h"
#include "keyboard_module.h"
#include "usb_keycodes.h"
#include "ast_module.h"

#define MOST_HOLDS      (32)
#define SWITCHES        (5)
#define KEYBOARD_PADS   (2)
#define TURN            (4)                                                         // In a frame, with a key
#define MIDDLE          (128)
#define TYPED           (256)                                                       // A power of 2
#define PRESS_FRAMES    (4)                                                         // BASIC sees a key that is down for this long,
#define GAP_FRAMES      (4)                                                         // and up for this.
#define WORD_FRAMES     (20)                                                        // After a word or a line it is busy.

static const uint8_t padCodes[KEYBOARD_PADS][SWITCHES] = {                          // In the order of the bits
    { KEY_UP,KEY_DOWN,KEY_LEFT,KEY_RIGHT,KEY_SPACE },{ KEY_I,KEY_K,KEY_J,KEY_L,KEY_SEMICOLON }
};
static const uint8_t turnCodes[KEYBOARD_PADS][2] = { { KEY_Z,KEY_X },{ KEY_U,KEY_O } };
static const uint8_t keyCodes[COLUMNS_OF_KEYS][KEY_ROWS][2] = {                     // The keypad's columns, from the right
    { { KEY_BACKSLASH,0 },{ KEY_KPSLASH,KEY_SLASH },{ KEY_KPASTERISK,0 },{ KEY_KPMINUS,KEY_MINUS },{ KEY_KPPLUS,0 },{ KEY_KPENTER,KEY_EQUAL } },
    { { KEY_PAGEDOWN,0 },{ KEY_H,0 },{ KEY_9,KEY_KP9 },{ KEY_6,KEY_KP6 },{ KEY_3,KEY_KP3 },{ KEY_DOT,KEY_KPDOT } },
    { { KEY_PAGEUP,0 },{ KEY_S,0 },{ KEY_8,KEY_KP8 },{ KEY_5,KEY_KP5 },{ KEY_2,KEY_KP2 },{ KEY_0,KEY_KP0 } },
    { { KEY_C,0 },{ KEY_R,0 },{ KEY_7,KEY_KP7 },{ KEY_4,KEY_KP4 },{ KEY_1,KEY_KP1 },{ KEY_E,0 } }
};
static const char letters[] = "UDLRT";                                              // In -hold, and the keypad's : ^ and v are U and D, and CH is H
static const char keyLetters[COLUMNS_OF_KEYS][KEY_ROWS+1] = { "%/X-+=","DH963.","US8520","CR741E" };

//
//      What BASIC has on each key : on its own, and after GREEN, RED and BLUE. A space is none of them, but on its own key. '\n' is GO and '\b'
//      is ERASE.
//
#define SHIFT_ROW       (5)
static const char basicKeys[COLUMNS_OF_KEYS][SHIFT_ROW][5] = {
    { "\x7F\x7F[]","*JKL","-VWX","+&@\x7F","=#%:" },
    { "\x7F\x7F\x7F\x7F","9GHI","6STU","3^.\x7F","\b(;)" },
    { "\x7F\x7F/\\","8DEF","5PQR","2\x7F'\x7F","0<\">" },
    { "\n\x7F\x7F\x7F","7ABC","4MNO","1YZ!"," $,?" }
};
static const uint8_t shiftColumns[5] = { 0xFF,3,2,1,0 };                            // GREEN is CE, RED is 0, BLUE is the point, and WORDS is =.

#define WORD            (0x80)                                                      // With the column in bits 3-4, and the row in 0-2
#define WORDS_SHIFT     (4)
typedef struct { const char *name;char letter;uint8_t column,row; } BASICWORD;
static const BASICWORD words[] = {
    { "LIST",'L',0,0 },{ "NEXT",'N',0,1 },{ "IF",'I',0,2 },{ "GOTO",'G',0,3 },{ "PRINT",'P',0,4 },{ "RUN",'R',1,0 },{ "STEP",'S',1,1 },
    { "RND",'D',1,2 },{ "BOX",'B',1,3 },{ "TO",'T',2,1 },{ "RETN",'E',2,2 },{ "LINE",'K',2,3 },{ "INPUT",'U',2,4 },{ "+10",'X',3,0 },
    { "FOR",'F',3,1 },{ "GOSB",'O',3,2 },{ "CLEAR",'C',3,3 }
};
#define WORDS           ((int)(sizeof(words) / sizeof(words[0])))

typedef struct { int pad,column;uint8_t bits;int from,to; } HOLD;                   // Milliseconds. pad is -1 for the keypad

static HOLD holds[MOST_HOLDS];
static int holdCount = 0;
static uint8_t handles[PADS],held[PADS],gamepad[PADS],keys[COLUMNS_OF_KEYS],heldKeys[COLUMNS_OF_KEYS];
static uint8_t knobs[PADS] = { MIDDLE,MIDDLE,MIDDLE,MIDDLE };
static int turns[PADS];
static int type = KEYS_CALCULATOR;
static char typed[TYPED];                                                           // Waiting to be typed
static volatile uint32_t typedIn = 0,typedOut = 0;
static int step = 0;                                                                // Frames into the one at typedOut

uint8_t KEEPINRAM(CONReadHandle)(int pad) { return handles[pad]; }
uint8_t KEEPINRAM(CONReadKnob)(int pad) { return knobs[pad]; }
uint8_t KEEPINRAM(CONReadKeys)(int column) { return keys[column]; }
void CONHold(int pad,uint8_t bits) { held[pad] = bits; }
void CONHoldKeys(int column,uint8_t bits) { heldKeys[column] = bits; }
void CONSetKnob(int pad,uint8_t value) { knobs[pad] = value; }
void CONSetGamepad(int n,uint8_t bits,int turn) { gamepad[n] = bits;turns[n] = turn; }
void CONSetKeys(int newType) { type = newType; }
int CONGetKeys(void) { return type; }
bool CONIsTyping(void) { return typedIn != typedOut; }

bool CONAddHold(const char *spec) {
    char side,which;
    unsigned from,to;
    if (holdCount == MOST_HOLDS || sscanf(spec,"%c%c@%u-%u",&side,&which,&from,&to) != 4 || to <= from) return false;
    if (which >= 'a') which &= ~0x20;
    if (side >= '1' && side < '1' + PADS) {
        const char *w = strchr(letters,which);
        if (w == NULL) return false;
        holds[holdCount++] = (HOLD){ side - '1',0,1 << (w - letters),from,to };
        return true;
    }
    for (int column = 0;column < COLUMNS_OF_KEYS && (side & ~0x20) == 'K';column++) {
        const char *w = strchr(keyLetters[column],which);
        if (w == NULL) continue;
        holds[holdCount++] = (HOLD){ -1,column,1 << (w - keyLetters[column]),from,to };
        return true;
    }
    return false;
}

// *******************************************************************************************
//
//                                      Typing, for BASIC
//
// *******************************************************************************************

static void _Add(char c) { if (typedIn - typedOut < TYPED) { typed[typedIn % TYPED] = c;typedIn = typedIn + 1; } }
static void _AddWord(const BASICWORD *w) { _Add((char)(WORD | w->column << 3 | w->row)); }

/**
 * @brief      Type it. {RUN}, or another of the words, is the keypad's.
 */
void CONType(const char *text) {
    for (;*text != '\0';text++) {
        int n = (*text == '{') ? 0 : WORDS;
        while (n < WORDS && (strncmp(text + 1,words[n].name,strlen(words[n].name)) != 0 || text[1 + strlen(words[n].name)] != '}')) n++;
        if (n < WORDS) { _AddWord(&words[n]);text += strlen(words[n].name) + 1; } else _Add((*text >= 'a' && *text <= 'z') ? *text - 32 : *text);
    }
}

/**
 * @brief      A key of the PC's keyboard went down.
 */
void CONKeyPressed(uint8_t code,uint8_t modifiers) {
    static const char plain[] = "\n\x7F\b\x7F -=[]\\\x7F;'`,./",shifted[] = "\n\x7F\b\x7F _+{}|\x7F:\"~<>?";  // From KEY_ENTER
    static const char digits[] = "1234567890",symbols[] = "!@#$%^&*()",pad[] = "/*-+\n1234567890.";           // From KEY_1, and KEY_KPSLASH
    const bool isShifted = (modifiers & 0x22) != 0;
    char text[2] = { 0,0 };
    if (type != KEYS_BASIC) return;
    if (modifiers & 0x11) {                                                         // Ctrl
        for (int i = 0;i < WORDS;i++) if (code == KEY_A + words[i].letter - 'A') _AddWord(&words[i]);
        return;
    }
    if (code >= KEY_A && code <= KEY_Z) text[0] = 'A' + code - KEY_A;
    else if (code >= KEY_1 && code <= KEY_0) text[0] = (isShifted ? symbols : digits)[code - KEY_1];
    else if (code >= KEY_ENTER && code <= KEY_SLASH) text[0] = (isShifted ? shifted : plain)[code - KEY_ENTER];
    else if (code >= KEY_KPSLASH && code <= KEY_KPDOT) text[0] = pad[code - KEY_KPSLASH];
    CONType(text);
}

/**
 * @brief      The next frame of what is being typed : perhaps a shift, a gap, the key, and a gap.
 */
static void _TypeFrame(void) {
    const char c = typed[typedOut % TYPED];
    for (int column = 0;column < COLUMNS_OF_KEYS;column++) for (int row = 0;row < SHIFT_ROW;row++) for (int shift = 0;shift <= WORDS_SHIFT;shift++) {
        const char here = (shift == WORDS_SHIFT) ? (char)(WORD | column << 3 | row) : basicKeys[column][row][shift];
        if (here != c || c == 0x7F) continue;
        const int at = (shift == 0) ? step + PRESS_FRAMES + GAP_FRAMES : step;
        if (at < PRESS_FRAMES) keys[shiftColumns[shift]] |= 1 << SHIFT_ROW;
        if (at >= PRESS_FRAMES + GAP_FRAMES && at < 2 * PRESS_FRAMES + GAP_FRAMES) keys[column] |= 1 << row;
        step++;
        const int extra = (shift == WORDS_SHIFT || c == '\n') ? WORD_FRAMES : 0;
        if (at + 1 == 2 * (PRESS_FRAMES + GAP_FRAMES) + extra) { step = 0;typedOut = typedOut + 1; }
        return;
    }
    step = 0;typedOut = typedOut + 1;                                               // It hasn't got one.
}

// *******************************************************************************************
//
//                                          A frame
//
// *******************************************************************************************

static uint8_t _Turned(int from,int by) { return (from - by < 0) ? 0 : (from - by > 255) ? 255 : from - by; }

void CONUpdate(void) {
    const int now = (int)(MCHClock() * 1000 / MCHThis()->clock);
    for (int pad = 0;pad < PADS;pad++) {
        uint8_t bits = held[pad] | gamepad[pad];
        if (pad < KEYBOARD_PADS && (type == KEYS_CALCULATOR || pad == 0)) {         // (BASIC has the letters, and the space bar.)
            for (int i = 0;i < SWITCHES;i++) if (KBDIsUSBKeyDown(padCodes[pad][i]) && (type == KEYS_CALCULATOR || i < SWITCHES - 1)) bits |= 1 << i;
            const int turn = (type == KEYS_CALCULATOR) ? KBDIsUSBKeyDown(turnCodes[pad][1]) - KBDIsUSBKeyDown(turnCodes[pad][0]) : 0;
            knobs[pad] = _Turned(knobs[pad],turn * TURN);
        }
        knobs[pad] = _Turned(knobs[pad],turns[pad] / 16);
        for (int i = 0;i < holdCount;i++) if (holds[i].pad == pad && now >= holds[i].from && now < holds[i].to) bits |= holds[i].bits;
        handles[pad] = bits;
    }
    for (int column = 0;column < COLUMNS_OF_KEYS;column++) {
        uint8_t bits = heldKeys[column];
        if (type == KEYS_CALCULATOR) for (int row = 0;row < KEY_ROWS;row++) for (int i = 0;i < 2;i++)
            if (keyCodes[column][row][i] != 0 && KBDIsUSBKeyDown(keyCodes[column][row][i])) bits |= 1 << row;
        for (const HOLD *h = holds;h < holds + holdCount;h++) if (h->pad < 0 && h->column == column && now >= h->from && now < h->to) bits |= h->bits;
        keys[column] = bits;
    }
    if (CONIsTyping()) _TypeFrame();
}
