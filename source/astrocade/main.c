// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      main.c
//      Purpose :   Bally Astrocade emulator
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Options, on the PC :
//
//          -console <name>     1978, 1977 or library : which ROM
//          -memory             44K more of it
//          -start <file>       A cartridge, on the storage
//          -cart <file>        The same, but from the PC. -load does it too
//          -load <file>@<a>    A binary file, put in memory at an address (hex)
//          -speed <n>          Run at n times the speed, 0.25 to 16 ; 0 is flat out
//          -mute               No sound
//          -hold <key>@<a>-<b> Hold a switch from a to b milliseconds : 1U is the first controller up (ast_controls.c), and K7 the keypad's 7
//          -knob <n>@<value>   Where controller n's knob is, 0-255
//          -type <text>        Type it, for BASIC : \n is RETURN, \w waits a second, and {RUN} is the word
//          -frames <n>         Run for n frames, then close
//          -screenshot <file>  Save the display (a PPM file on the PC) when it closes
//          -dump <file>        Save the 64K when it closes
//          -samples <file>     Save the sound : 16 bits, two channels, 48000Hz
//          -debug              Start stopped, in the debugger (Scroll Lock)
//

#include "astrocade.h"
#include "ast_module.h"
#include "roms_module.h"
#include "control_module.h"
#include "network_module.h"
#include "input.h"
#include "menu.h"
#ifdef CPU_DEBUGGER
#include "z80_debugger.h"
#endif
#include <string.h>
#include <strings.h>
#include <stdlib.h>

#define FLAT_OUT_US     (14000)
#define REPORT_FRAMES   (500)
#define TYPE_AFTER      (120)                                                       // Frames, for it to start

static ROMFILE roms[ROMS + 1];                                                      // Those that MCHROMFile() has

static float speed = -1.0f;
static bool isMute = false;
static FILE *samples = NULL;                                                        // -samples
static uint32_t framesWanted = 0;
static const char *pictureFile = NULL,*dumpFile = NULL;
static const char *typing = NULL;                                                   // What is left of -type
static const char *loadFiles[2] = { NULL,NULL },*startFile = NULL;                  // A cartridge ; a binary file

/**
 * @brief      -console : which.
 */
static void _Console(const char *name) {
    static const char *names[MODELS] = { "1978","1977","library" };
    for (int i = 0;i < MODELS;i++) if (strcasecmp(name,names[i]) == 0) {
        if (!MCHSetModel(i)) LOG("There is no ROM for the %s",MCHModel(i)->name);
        return;
    }
    LOG("-console %s : it isn't known",name);
}

/**
 * @brief      -knob : a controller, and where its knob is.
 */
static bool _Knob(const char *text) {
    unsigned n,at;
    if (sscanf(text,"%u@%u",&n,&at) != 2 || n < 1 || n > PADS || at > 255) return false;
    CONSetKnob(n - 1,at);
    return true;
}

/**
 * @brief      -type : the next of it, when the last has been typed.
 */
static void _Type(void) {
    static uint32_t waitUntil = TYPE_AFTER;
    if (typing == NULL || *typing == '\0' || CONIsTyping() || MCHGetStatistics()->frames < waitUntil) return;
    char text[16] = { *typing++,0 };
    if (text[0] == '{') {                                                           // One of BASIC's words
        int n = 1;
        while (n < (int)sizeof(text) - 1 && *typing != '\0' && text[n - 1] != '}') text[n++] = *typing++;
        text[n] = '\0';
    }
    if (text[0] == '\\' && *typing != '\0') {
        text[0] = (*typing == 'n') ? '\n' : *typing;
        if (*typing++ == 'w') { waitUntil = MCHGetStatistics()->frames + 60;return; }
    }
    CONType(text);
}

static void _Options(void) {
    for (int i = 0;i < COMArgumentCount();i++) {
        const char *option = COMArgument(i),*value = COMArgument(i + 1);
        #ifdef CPU_DEBUGGER
        if (strcmp(option,"-debug") == 0) DBGStartStopped();
        #endif
        if (strcmp(option,"-mute") == 0) isMute = true;
        if (strcmp(option,"-memory") == 0) MCHSetMemory(true);
        if (value == NULL) continue;
        if (strcmp(option,"-console") == 0) _Console(value);
        if (strcmp(option,"-speed") == 0) speed = atof(value);
        if (strcmp(option,"-frames") == 0) framesWanted = atoi(value);
        if (strcmp(option,"-screenshot") == 0) pictureFile = value;
        if (strcmp(option,"-dump") == 0) dumpFile = value;
        if (strcmp(option,"-load") == 0 || strcmp(option,"-cart") == 0) loadFiles[strchr(value,'@') != NULL] = value;
        if (strcmp(option,"-start") == 0) startFile = value;
        if (strcmp(option,"-hold") == 0 && !CONAddHold(value)) LOG("-hold %s : it isn't understood",value);
        if (strcmp(option,"-knob") == 0 && !_Knob(value)) LOG("-knob %s : it isn't understood",value);
        if (strcmp(option,"-type") == 0) typing = value;
        if (strcmp(option,"-samples") == 0) samples = fopen(value,"wb");
    }
}

/**
 * @brief      -load, -cart : a cartridge from the PC, or a binary file and its address.
 */
static bool _Load(const char *loadFile) {
    char path[1024];
    snprintf(path,sizeof(path),"%s",loadFile);
    char *at = strrchr(path,'@');
    if (at != NULL) *at++ = '\0';
    FILE *f = fopen(path,"rb");
    uint8_t *data = (f == NULL) ? NULL : malloc(CART_MOST + 1);
    const int size = (data == NULL) ? 0 : (int)fread(data,1,CART_MOST + 1,f);
    if (f != NULL) fclose(f);
    const char *problem = "it can't be read";
    if (size > 0 && at != NULL) {
        const uint32_t address = strtoul(at,NULL,16);
        problem = (address + size > 0x10000) ? "it doesn't fit there" : NULL;
        for (int n = 0;n < size && problem == NULL;n++) MCHPoke(address + n,data[n]);
        if (problem == NULL) LOG("%s : %d bytes at $%04X",path,size,(unsigned)address);
    } else if (size > 0) {
        const char *name = strrchr(path,'/');                                       // (It isn't on the storage, so its directory is left out.)
        problem = CARInsertData((name == NULL) ? path : name + 1,data,size);
        INPRestart();
        if (problem == NULL) LOG("Cartridge : %s",CARTitle());
    }
    free(data);
    if (problem != NULL) LOG("%s : %s",path,problem);
    return problem == NULL;
}

static bool _SavePicture(void) {
    FILE *f = fopen(pictureFile,"wb");
    if (f == NULL) { LOG("Can't write %s",pictureFile);return false; }
    VIDRedraw();MCHRunFrame(true);
    fprintf(f,"P6\n%d %d\n255\n",DSP_WIDTH,DSP_HEIGHT);
    const uint8_t *p = DSPGetFrameBuffer();
    for (int i = 0;i < DSP_WIDTH * DSP_HEIGHT;i++,p += 3) { fputc(p[2],f);fputc(p[1],f);fputc(p[0],f); }
    return fclose(f) == 0;
}

static bool _SaveMemory(void) {
    FILE *f = fopen(dumpFile,"wb");
    if (f == NULL) { LOG("Can't write %s",dumpFile);return false; }
    for (int a = 0;a < 0x10000;a++) fputc(MCHPeek(a),f);
    return fclose(f) == 0;
}

/**
 * @brief      -samples : a frame's.
 */
static void _SaveSamples(void) {
    static int16_t buffer[2 * 1000];
    static int64_t part = 0;
    part += (int64_t)SNDGetSampleFrequency() * MCHFrameClocks();
    const int count = part / MCHThis()->clock;
    part %= MCHThis()->clock;
    AUDFill(buffer,count);
    fwrite(buffer,4,count,samples);
}

int MAINPROGRAM(void) {
    STGInitialise();
    DSPInitialise();
    HIDInitialise();
    SNDInitialise();
    NETInitialise();
    if (!MCHInitialise()) { LOG("Not enough memory");return 1; }
    for (int i = 0;i < ROMS;i++) roms[i] = (ROMFILE){ MCHROMFile(i)->file,MCHROMFile(i)->size,MCHROMFile(i)->isOptional,NULL };
    CTLSetWaiting(true);
    if (!ROMLoad(ROM_DIRECTORY,roms,CTLUpdate)) return 1;
    CTLSetWaiting(false);
    for (int i = 0;i < ROMS;i++) if (roms[i].data != NULL) { MCHSetROM(i,roms[i].data);ROMFree(&roms[i]); }
    const bool hasSound = AUDInitialise(SNDGetSampleFrequency());
    INPInitialise();
    #ifdef CPU_DEBUGGER
    DBGSetMachine(MCHPeek,MCHGetDebugInfo,INPRestart);
    DBGSetIdle(CTLUpdate);                                                          // Commands work in the debugger too.
    #endif
    SETSetVolume(SETGetVolume());
    SETLoad();
    _Options();
    if (isMute) AUDSetOn(false);
    if (hasSound && samples == NULL) SNDSetSource(AUDFill);
    INPRestart();
    if (startFile != NULL && !INPStartFile(startFile)) return 1;
    for (int i = 0;i < 2;i++) if (loadFiles[i] != NULL && !_Load(loadFiles[i])) return 1;
    if (speed >= 0.0f) MCHSetSpeed((int)(speed * MCH_NORMAL + 0.5f));
    LOG("Astrocade started");
    MCHSTATISTICS *s = MCHGetStatistics(),last = *s;
    while (COMAppRunning()) {
        const uint64_t from = COMClockMicroseconds();
        bool enough = false;
        CTLUpdate();
        const char *start = CTLStartWanted();
        if (start != NULL) INPStartFile(start);
        if (MENUpdate()) { COMUpdate();continue; }
        INPUpdate();
        while (MCHUpdate()) {
            _Type();
            if (samples != NULL) _SaveSamples();
            enough = framesWanted != 0 && s->frames >= framesWanted;
            if (s->frames % REPORT_FRAMES == 0 && framesWanted == 0) {
                LOG("%d%% busy, %d of %d drawn",(int)((s->busy - last.busy) * 100 / ((uint64_t)REPORT_FRAMES * MCHFrameTime())),
                    (int)(s->drawn - last.drawn),REPORT_FRAMES);
                last = *s;
            }
            if (enough || MCHGetSpeed() != 0 || COMClockMicroseconds() - from >= FLAT_OUT_US) break;
        }
        if (enough) break;
        COMUpdate();
    }
    if (samples != NULL) fclose(samples);
    if (pictureFile != NULL && !_SavePicture()) return 1;
    if (dumpFile != NULL && !_SaveMemory()) return 1;
    return 0;
}
