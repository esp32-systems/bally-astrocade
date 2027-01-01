// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      ast_machine.c
//      Purpose :   The Astrocade : its memory, data chip and frames.
//      Date :      31st December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      0000    The ROM, 8K : the calculator, the menu, Gunfight, Checkmate and Scribbling, and what cartridges use
//      2000    The cartridge, 8K (ast_cartridge.c)
//      4000    4K of RAM, which is the picture and everything else
//      5000    Nothing, or up to 44K more in a box on the back
//
//      What is written from 0000 to 0FFF goes to 4000-4FFF by way of the data chip's "magic", which port 0C says how to change on the way :
//      make two bits of each one (expand), shift it along by up to three pixels, turn it on its side, turn it over, and OR or XOR it with what is
//      there. It notices if either would have put a pixel on another (the intercept, port 8).
//
//          0-7     out     The colours. The first four are for the right of the picture, and the others for the left
//          8       out     Bit 0 : fine pixels
//          9       out     Where left meets right (bits 0-5), and which colour the border is (6-7)
//          A       out     The line where the picture ends
//          B       out     Colour B (the Z80's register) : for OTIR, which does all eight
//          C       out     How the magic works
//          D       out     The interrupt's vector
//          E       out     Which interrupts there are
//          F       out     The line of the interrupt
//          10-18   out     The sound (ast_sound.c)
//          19      out     The two colours that expanding makes
//          8       in      The intercept
//          10-13   in      The controllers
//          14-17   in      The keypad's columns
//          1C-1F   in      The controllers' knobs
//
//      The Z80's clock is a quarter of the fine pixels', of which a line is 455 : 113.75 clocks. There are 262 lines. The picture starts on the 23rd,
//      and the lines that the program counts from are those of the picture. Each line is drawn as it is when it has finished.
//

#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include "common_module.h"
#include "ast_module.h"
#ifdef CPU_DEBUGGER
#include "z80_debugger.h"
#endif
#ifndef RUNTIME
#include "esp_heap_caps.h"
#endif

#define PAGE            (4096)
#define PAGES           (16)
#define RAM_ADDRESS     (0x4000)
#define MORE_ADDRESS    (0x5000)
#define MORE_SIZE       (0x10000 - MORE_ADDRESS)

#define DOTS            (4)                                                         // Fine pixels in a clock
#define LINE            (455)                                                       // and in a line
#define LINES           (262)
#define FRAME           (LINE * LINES)
#define FIRST_LINE      (22)                                                        // The picture's, on the television

enum { MAGIC_SHIFT = 3,MAGIC_ROTATE = 4,MAGIC_EXPAND = 8,MAGIC_OR = 16,MAGIC_XOR = 32,MAGIC_FLOP = 64 };
enum { INT_ONCE = 4,INT_LINE = 8 };                                                 // Port E : for one instruction only ; the line's

static const MCHMODEL models[MODELS] = {
    { "Bally Professional Arcade",1789773 },{ "Bally Computer System, 1977",1789773 },{ "Bally Home Library Computer",1789773 }
};
static const MCHROM romFiles[ROMS] = { { "astro.bin",ROM_MOST,false },{ "bioswhit.bin",ROM_MOST,true },{ "ballyhlc.bin",ROM_MOST,true } };

static uint8_t *roms;                                                               // All of them
static bool hasROM[ROMS];
static uint8_t *ram,*more;                                                          // The 4K, and the 44K
static bool hasMore = false;
static uint8_t *readPage[PAGES],*writePage[PAGES];
static uint8_t *nothing,*dump;                                                      // Read, and written, where there is nothing
static int model = MODEL_1978;
static const MCHMODEL *this = &models[MODEL_1978];

static struct {
    uint8_t colours[8],isFine,split,border,end;                                     // Ports 0 to A
    uint8_t vector,enable,line;                                                     // D to F
    uint8_t how,expand[2],intercept;                                                // C, 19 and 8
    uint8_t half,last,count,rotate[4];                                              // The magic's own : which half to expand, the byte before, and
} chip;                                                                             // those that are being turned
static bool isAsking = false;                                                       // The interrupt's line is on
static int switches = 0x10000;                                                      // Reads from here to 3FFF change a cartridge's bank

static uint32_t resets = 0;
static int64_t frameStart = 0;                                                      // Fine pixels, ever
static int64_t before = 0;                                                          // The CPU's clocks, up to this Z80Execute()
static int lineNow = 0;

int64_t MCHClock(void) { return frameStart / DOTS; }
int64_t KEEPINRAM(MCHNow)(void) { return before + z80.elapsed; }
const MCHMODEL *MCHModel(int n) { return &models[n]; }
const MCHMODEL *MCHThis(void) { return this; }
const MCHROM *MCHROMFile(int n) { return &romFiles[n]; }
int MCHGetModel(void) { return model; }
bool MCHHasROM(int n) { return hasROM[n]; }
int MCHFrameTime(void) { return (int)((int64_t)FRAME * 1000000 / DOTS / this->clock); }
int MCHFrameClocks(void) { return (int)((frameStart + FRAME) / DOTS - frameStart / DOTS); }
void MCHSetMemory(int isMore) { hasMore = isMore != 0; }
int MCHGetMemory(void) { return hasMore; }

// *******************************************************************************************
//
//                                           Memory
//
// *******************************************************************************************

/**
 * @brief      Work out what is where.
 */
static void _MakeMap(void) {
    for (int p = 0;p < PAGES;p++) { readPage[p] = nothing;writePage[p] = dump; }
    readPage[0] = roms + model * ROM_MOST;readPage[1] = readPage[0] + PAGE;
    for (int half = 0;half < 2;half++) if (CARPage(half) != NULL) readPage[CART_ADDRESS / PAGE + half] = CARPage(half);
    readPage[RAM_ADDRESS / PAGE] = writePage[RAM_ADDRESS / PAGE] = ram;
    if (hasMore) for (int p = MORE_ADDRESS / PAGE;p < PAGES;p++) readPage[p] = writePage[p] = more + p * PAGE - MORE_ADDRESS;
    switches = CARSwitches();
}

/**
 * @brief      Make two bits of each of four, from the top half of a byte and then from the bottom.
 */
static inline uint8_t _Expand(uint8_t data) {
    uint8_t result = 0;
    chip.half ^= 1;
    if (chip.half) data >>= 4;
    for (int bit = 3;bit >= 0;bit--) result = (result << 2) | chip.expand[(data >> bit) & 1];
    return result;
}

/**
 * @brief      A write to 0000-0FFF.
 */
static void KEEPINRAM(_Magic)(uint16_t a,uint8_t data) {
    uint8_t *to = ram + a;
    if (chip.how & MAGIC_EXPAND) data = _Expand(data);
    const uint8_t last = chip.last;
    chip.last = data;
    if (chip.how & MAGIC_ROTATE) {                                                  // Four are kept, and the next four writes have them on their side.
        const int n = chip.count++ & 7;
        if (n < 4) { chip.rotate[n] = data;return; }
        const int shift = 2 * (7 - n);
        data = 0;
        for (int i = 3;i >= 0;i--) data = (data << 2) | ((chip.rotate[i] >> shift) & 3);
    } else {
        const int shift = 2 * (chip.how & MAGIC_SHIFT);
        data = ((last << 8) | data) >> shift;
    }
    if (chip.how & MAGIC_FLOP) data = (data >> 6) | ((data >> 2) & 0x0C) | ((data << 2) & 0x30) | (data << 6);
    if (chip.how & (MAGIC_OR | MAGIC_XOR)) {
        const uint8_t old = *to;
        uint8_t hit = 0;
        for (int i = 0;i < 4;i++) if (((old << (2 * i)) & 0xC0) && ((data << (2 * i)) & 0xC0)) hit |= 1 << i;
        chip.intercept = (chip.intercept & 0x0F) | hit | (hit << 4);                // The last write's, and any since it was read
        data = (chip.how & MAGIC_OR) ? data | old : data ^ old;
    }
    *to = data;
}

static inline void _Write(uint16_t a,uint8_t data) {
    if (a < PAGE) _Magic(a,data); else writePage[a >> 12][a & (PAGE - 1)] = data;
}

static uint8_t KEEPINRAM(_Bank)(uint16_t a) {
    const uint8_t data = CARSetBank(a);
    _MakeMap();
    return data;
}

static inline uint8_t _Read(uint16_t a) {
    if (a >= switches && a < RAM_ADDRESS) return _Bank(a);
    return readPage[a >> 12][a & (PAGE - 1)];
}

uint8_t MCHPeek(uint16_t a) { return readPage[a >> 12][a & (PAGE - 1)]; }
void MCHPoke(uint16_t a,uint8_t data) { if (readPage[a >> 12] != nothing) readPage[a >> 12][a & (PAGE - 1)] = data; }

// *******************************************************************************************
//
//                                          The ports
//
// *******************************************************************************************

static void _Ask(bool on) { isAsking = on;Z80SetIRQ(on); }
static int _Acknowledge(void) { _Ask(false);return chip.vector; }

static uint8_t KEEPINRAM(_In)(uint16_t port) {
    const int n = port & 0xFF;
    if (n == 0x08) { const uint8_t was = chip.intercept;chip.intercept = 0;return was; }
    if (n == 0x0E || n == 0x0F) return 0;                                           // Where a light pen was
    if (n >= 0x10 && n < 0x14) return CONReadHandle(n & 3);
    if (n >= 0x14 && n < 0x18) return CONReadKeys(n & 3);
    return (n >= 0x1C && n < 0x20) ? CONReadKnob(n & 3) : 0xFF;
}

static void KEEPINRAM(_Out)(uint16_t port,uint8_t data) {
    const int n = port & 0xFF;
    if (n < 8) { chip.colours[n] = data;return; }
    if (n >= 0x10 && n < 0x19) { AUDWrite(((n & 8) ? port >> 8 : n) & 7,data,MCHNow());return; }
    switch (n) {
        case 0x08: chip.isFine = data & 1;break;
        case 0x09: chip.split = 2 * (data & 0x3F);chip.border = (data >> 6) * 0x55;break;
        case 0x0A: chip.end = data;break;
        case 0x0B: chip.colours[(port >> 8) & 7] = data;break;
        case 0x0C: chip.how = data;chip.half = chip.last = chip.count = 0;break;
        case 0x0D: chip.vector = data;_Ask(false);break;
        case 0x0E: chip.enable = data;_Ask(false);break;
        case 0x0F: chip.line = data;_Ask(false);break;
        case 0x19: chip.expand[0] = data & 3;chip.expand[1] = (data >> 2) & 3;break;
    }
}

#define Z80_READ(a)         _Read(a)
#define Z80_FETCH(a)        (readPage[(uint16_t)(a) >> 12][(a) & (PAGE - 1)])
#define Z80_M1(a)           Z80_FETCH(a)
#define Z80_WRITE(a,d)      _Write(a,d)
#define Z80_IN(p)           _In(p)
#define Z80_OUT(p,d)        _Out(p,d)
#define Z80_NEXTREG(r,d)    ((void)(d))                                             // (There is none.)
#define Z80_RETN()          { }
#define Z80_RETI()          { }
#define Z80_IM()            { }
#define Z80_ACKNOWLEDGE()   _Acknowledge()
#include "z80_execute.h"

#ifdef CPU_DEBUGGER
int Z80Execute(int cycles) { return DBGExecute(cycles); }
#else
int Z80Execute(int cycles) { return Z80ExecuteInstructions(cycles); }
#endif

void MCHGetDebugInfo(int n,char *buffer) {
    if (n == 0) sprintf(buffer,"LN\t%02X\tIL\t%02X",(lineNow + LINES - FIRST_LINE) % LINES & 0xFF,chip.line);
    if (n == 1) sprintf(buffer,"MG\t%02X\tIC\t%02X",chip.how,chip.intercept);
}

// *******************************************************************************************
//
//                                     Starting, and reset
//
// *******************************************************************************************

static uint8_t *_Allocate(int size,bool isFast) {
    #ifdef RUNTIME
    return calloc(1,size);
    #else
    return heap_caps_calloc(1,size,MALLOC_CAP_8BIT | (isFast ? MALLOC_CAP_INTERNAL : MALLOC_CAP_SPIRAM));
    #endif
}

bool MCHInitialise(void) {
    roms = _Allocate(ROMS * ROM_MOST,false);ram = _Allocate(PAGE,true);more = _Allocate(MORE_SIZE,false);
    nothing = _Allocate(PAGE,false);dump = _Allocate(PAGE,false);
    if (roms == NULL || ram == NULL || more == NULL || nothing == NULL || dump == NULL) return false;
    memset(nothing,0xFF,PAGE);
    _MakeMap();
    return VIDInitialise();
}

void MCHSetROM(int n,const uint8_t *data) { if (data != NULL) { memcpy(roms + n * ROM_MOST,data,ROM_MOST);hasROM[n] = true; } }

bool MCHSetModel(int n) {
    if (!MCHHasROM(n)) return false;
    model = n;this = &models[n];
    return true;
}

/**
 * @brief      The console's RESET button. What is in the memory stays.
 */
void MCHPressReset(void) {
    resets++;
    memset(&chip,0,sizeof(chip));
    CARReset();_MakeMap();
    Z80Reset();_Ask(false);
    AUDWrite(SOUND_RESET,0,MCHNow());
}

void MCHReset(void) {
    memset(ram,0,PAGE);memset(more,0,MORE_SIZE);
    MCHPressReset();
    VIDRedraw();
}

// *******************************************************************************************
//
//                                           A frame
//
// *******************************************************************************************

/**
 * @brief      Run the CPU to a time. It can take several goes, as the debugger may stop it.
 *
 * @return     false if it was reset on the way, or it is all being closed.
 */
static bool KEEPINRAM(_RunTo)(int64_t time) {
    const uint32_t was = resets;
    while (before < time) {
        const int ran = Z80Execute((int)(time - before));
        before += ran;z80.elapsed = 0;
        #ifdef CPU_DEBUGGER
        if (!COMAppRunning()) return false;                                         // (The debugger ran nothing.)
        #endif
        if (resets != was) return false;
    }
    return true;
}

/**
 * @brief      The start of a line : perhaps its interrupt. That lasts until it is taken or the picture starts again, or for one instruction.
 */
static bool KEEPINRAM(_StartLine)(void) {
    if (lineNow == 0 && isAsking) _Ask(false);
    if ((chip.enable & INT_LINE) == 0 || chip.line != (lineNow + LINES - FIRST_LINE) % LINES) return true;
    _Ask(true);
    if ((chip.enable & INT_ONCE) == 0) return true;
    const bool isRunning = _RunTo(before + 1);
    _Ask(false);
    return isRunning;
}

/**
 * @brief      Queue a line of the picture, as it is now.
 */
static void KEEPINRAM(_SendLine)(bool all) {
    MCHLINE job;
    const int y = lineNow - FIRST_LINE,bytes = chip.isFine ? LINE_BYTES : LINE_BYTES / 2;
    job.line = lineNow;job.all = all;job.isFine = chip.isFine;job.split = chip.split;job.border = chip.border;
    job.isBorder = y < 0 || y >= chip.end;
    memcpy(job.colours,chip.colours,sizeof(job.colours));
    memset(job.data,0,sizeof(job.data));
    if (!job.isBorder) {
        const int from = (chip.isFine ? y : y / 2) * bytes;
        for (int i = 0;i < bytes;i++) job.data[i] = ram[(from + i) & (PAGE - 1)];
    }
    VIDLine(&job);
}

void KEEPINRAM(MCHRunFrame)(bool draw) {
    #ifdef CPU_DEBUGGER
    DBGNewFrame();
    #endif
    const int64_t start = before;
    const bool all = draw && VIDStart();
    CONUpdate();
    for (lineNow = 0;lineNow < LINES;lineNow++) {
        if (!_StartLine() || !_RunTo((frameStart + (lineNow + 1) * LINE) / DOTS)) { frameStart = before * DOTS;return; }
        if (draw && lineNow < SEEN_LINES) _SendLine(all);
    }
    if (draw) VIDEnd();
    frameStart += FRAME;
    AUDAdvance(frameStart / DOTS);
    MCHGetStatistics()->cycles += before - start;
}
