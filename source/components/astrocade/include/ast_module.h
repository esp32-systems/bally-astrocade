// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      ast_module.h
//      Purpose :   The Bally Astrocade.
//      Date :      31st December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The machine, and what goes with it. (The framework is the Fairchild Channel F emulator's.)
//

#pragma once

#ifndef RUNTIME
#include "sdkconfig.h"
#endif
#include <stdint.h>
#include <stdbool.h>
#include "z80_module.h"

enum { MODEL_1978,MODEL_1977,MODEL_LIBRARY,MODELS };                                // They differ only in their ROM

typedef struct {
    const char *name;
    int clock;                                                                      // The Z80's, Hz
} MCHMODEL;

typedef struct {
    const char *file;
    int size;
    bool isOptional;
} MCHROM;

#define ROMS            (MODELS)                                                    // One each
#define MCH_NORMAL      (100)                                                       // Speeds are percentages
#define MCH_MAX_SPEED   (1600)
#define MCH_MIN_SPEED   (25)
#define ROM_MOST        (0x2000)
#define ROM_DIRECTORY   "bally-astrocade"

//
//      The picture : 320 x 204 fine pixels at the most, or 160 x 102 twice the size, with a border.
//
#define SEEN_LINES      (240)                                                       // Of the television's 262
#define SEEN_WIDTH      (352)                                                       // Fine pixels
#define LINE_BYTES      (80)                                                        // The most in a line
typedef struct {
    uint8_t line;                                                                   // 0-239
    bool all;                                                                       // Draw it even if it is the same
    bool isFine;                                                                    // 80 bytes and not 40
    bool isBorder;                                                                  // There is no picture on it
    uint8_t split;                                                                  // Left of this the colours are 4-7. In 4 fine pixels
    uint8_t border;                                                                 // The colour round it, four times
    uint8_t colours[8];
    uint8_t data[LINE_BYTES];
} MCHLINE;

typedef struct {
    uint64_t cycles,busy;                                                           // The CPU's clocks, and microseconds
    uint32_t frames,drawn;
} MCHSTATISTICS;

//      ast_machine.c
bool MCHInitialise(void);                                                           // false if there isn't enough memory
const MCHROM *MCHROMFile(int rom);
void MCHSetROM(int rom,const uint8_t *data);
bool MCHHasROM(int model);
bool MCHSetModel(int model);                                                        // Then reset it. false if it has no ROM
int MCHGetModel(void);
const MCHMODEL *MCHModel(int model);
const MCHMODEL *MCHThis(void);                                                      // The one that it is
void MCHSetMemory(int isMore);                                                      // 44K more, from $5000. Then reset it
int MCHGetMemory(void);
void MCHReset(void);                                                                // Turn it off, and on
void MCHPressReset(void);                                                           // The console's RESET button
void MCHRunFrame(bool draw);
int64_t MCHClock(void);                                                             // The CPU's clocks since the start, at the frame's start
int64_t MCHNow(void);                                                               // and now
int MCHFrameTime(void);                                                             // Microseconds
int MCHFrameClocks(void);                                                           // The CPU's in this frame : it isn't a whole number
uint8_t MCHPeek(uint16_t address);                                                  // As the CPU sees it
void MCHPoke(uint16_t address,uint8_t data);                                        // Any of it, the ROM too
void MCHGetDebugInfo(int line,char *buffer);                                        // Names and values, with tabs between them
//      ast_run.c
bool MCHUpdate(void);                                                               // Run a frame, if it is time for one
void MCHSetSpeed(int percent);                                                      // 0 is flat out
int MCHGetSpeed(void);
void MCHPause(bool on);
bool MCHIsPaused(void);
void MCHRunFrames(uint32_t frames);                                                 // Then pause
uint32_t MCHFramesLeft(void);
void MCHDrawNextFrame(void);
MCHSTATISTICS *MCHGetStatistics(void);
//      ast_video.c
bool VIDInitialise(void);
bool VIDReady(void);                                                                // The last frame has all been drawn
void VIDFlush(void);                                                                // Wait until it has
void VIDRedraw(void);                                                               // All of the next
bool VIDStart(void);                                                                // A frame : true if all of it is to be drawn
void VIDLine(const MCHLINE *l);
void VIDEnd(void);
//      ast_sound.c
enum { SOUND_MASTER,SOUND_A,SOUND_B,SOUND_C,SOUND_VIBRATO,SOUND_C_VOLUME,SOUND_AB_VOLUME,SOUND_NOISE,SOUND_RESET }; // Ports 10-17
bool AUDInitialise(int sampleRate);
void AUDWrite(int what,uint8_t data,int64_t now);
void AUDAdvance(int64_t now);
void AUDFill(int16_t *stereo,int frames);
void AUDSetOn(int on);                                                              // The menu's "Sound"
int AUDGetOn(void);
//      ast_cartridge.c
#define CART_ADDRESS    (0x2000)
#define CART_PLAIN      (0x2000)                                                    // The most without banks
#define CART_MOST       (0x80000)
#define CART_TITLE      (33)
const char *CARCheck(uint8_t first,int32_t size);                                   // NULL, or what is wrong with a file
const char *CARInsert(const char *name);                                            // On the storage, "" for none. Then the machine is to be reset
const char *CARInsertData(const char *name,const uint8_t *data,int32_t size);       // Or one that has been read
uint8_t *CARPage(int half);                                                         // What is at $2000 (0) or $3000 (1), 4K, or NULL
int CARSwitches(void);                                                              // From here to $3FFF a read chooses a bank
uint8_t CARSetBank(uint16_t address);                                               // Such a read, and what it gives
void CARReset(void);                                                                // Turned off, and on
bool CARIsIn(void);
bool CARIsBASIC(void);                                                              // Its title says that it is one
const char *CARWhere(void);                                                         // Its file, or ""
const char *CARTitle(void);
//      ast_controls.c
enum { PADS = 4,COLUMNS_OF_KEYS = 4,KEY_ROWS = 6 };                                 // Four controllers, and the keypad
enum { PAD_UP = 1,PAD_DOWN = 2,PAD_LEFT = 4,PAD_RIGHT = 8,PAD_TRIGGER = 16 };
enum { KEYS_CALCULATOR,KEYS_BASIC,KEYS_TYPES };                                     // What the PC's keyboard is
void CONUpdate(void);                                                               // Once a frame
uint8_t CONReadHandle(int pad);                                                     // A bit is 1 for what is pushed
uint8_t CONReadKnob(int pad);                                                       // 0-255 : less as it turns right
uint8_t CONReadKeys(int column);                                                    // 0 is the right one, of + - x and so on
void CONHold(int pad,uint8_t bits);                                                 // From control.py
void CONHoldKeys(int column,uint8_t bits);
void CONSetKnob(int pad,uint8_t value);
bool CONAddHold(const char *spec);                                                  // -hold 1U@1000-2000 : milliseconds. false if it isn't understood
void CONSetGamepad(int n,uint8_t bits,int turn);                                    // What a gamepad has. turn is -128 to 127
void CONKeyPressed(uint8_t code,uint8_t modifiers);                                 // For BASIC. (This is in the keyboard's task.)
void CONType(const char *text);                                                     // On the keypad, as BASIC has it
bool CONIsTyping(void);
void CONSetKeys(int type);
int CONGetKeys(void);
