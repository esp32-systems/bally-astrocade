// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      input.c
//      Purpose :   Keys for the emulator itself, gamepads, and starting a cartridge
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Ctrl-Esc                Turn it off and on
//      Ctrl-F12                Turbo, on or off
//      Delete                  The console's RESET button. So is Backspace, unless the keyboard is BASIC's
//
//      A gamepad is a controller : the left stick or the pad is its eight ways, and the bottom button its trigger. The right stick turns the
//      knob, and so do
//      the shoulders.
//

#include "astrocade.h"
#include "ast_module.h"
#include "usb_keycodes.h"
#include "input.h"
#include "menu.h"
#ifdef CPU_DEBUGGER
#include "z80_debugger.h"
#endif

#define CTRL            (0x11)                                                      // Either
#define FULL_TURN       (96)
#define DEAD            (64)                                                        // A stick this near its middle is there

static volatile bool turboWanted = false,resetWanted = false,clearWanted = false;
static const char *problem = "";

static void _KeyChanged(uint8_t code,uint8_t modifiers,bool isDown) {               // (This is in the keyboard's task.)
    if (!isDown || MENKey(code)) return;
    #ifdef CPU_DEBUGGER
    const bool isDebuggers = DBGIsStopped();
    DBGKeyPressed(code);
    if (isDebuggers) return;
    #endif
    if (code == KEY_DELETE || (code == KEY_BACKSPACE && CONGetKeys() != KEYS_BASIC)) clearWanted = true;
    CONKeyPressed(code,modifiers);
    if (code == KEY_ESC && (modifiers & CTRL)) resetWanted = true;
    if (code == KEY_F12 && (modifiers & CTRL)) turboWanted = true;
}

void INPInitialise(void) { KBDSetKeyHandler(_KeyChanged); }
void INPRestart(void) { MCHReset(); }
const char *INPProblem(void) { return problem; }

bool INPStartFile(const char *name) {
    const char *p = CARInsert(name);
    problem = (p == NULL) ? "" : p;
    if (p != NULL) { LOG("%s : %s",name,p);return false; }
    if (name[0] != '\0') LOG("Cartridge : %s",CARTitle());
    CONSetKeys(CARIsBASIC() ? KEYS_BASIC : KEYS_CALCULATOR);
    INPRestart();
    return true;
}

static void _Gamepad(int n,const HIDGAMEPAD *p) {
    if (p == NULL || !p->connected) { CONSetGamepad(n,0,0);return; }
    const int x = (p->dx != 0) ? p->dx * 128 : p->lx,y = (p->dy != 0) ? p->dy * 128 : p->ly;
    const int turn = (p->buttons & HIDPAD_LB) ? -FULL_TURN : (p->buttons & HIDPAD_RB) ? FULL_TURN : p->rx;
    CONSetGamepad(n,((x > DEAD) ? PAD_RIGHT : (x < -DEAD) ? PAD_LEFT : 0) | ((y > DEAD) ? PAD_DOWN : (y < -DEAD) ? PAD_UP : 0) |
                    ((p->buttons & HIDPAD_A) ? PAD_TRIGGER : 0),turn);
}

void INPUpdate(void) {
    for (int i = 0;i < PADS;i++) _Gamepad(i,HIDReadGamepad(i));
    if (clearWanted) { clearWanted = false;MCHPressReset(); }
    if (turboWanted) { turboWanted = false;MCHSetSpeed(MCHGetSpeed() == 0 ? MCH_NORMAL : 0); }
    if (resetWanted) { resetWanted = false;INPRestart(); }
}
