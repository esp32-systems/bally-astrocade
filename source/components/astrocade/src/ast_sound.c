// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      ast_sound.c
//      Purpose :   The Astrocade's sound.
//      Date :      31st December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      One chip, which reads the keypad and the controllers too. Its eight registers are ports 10 to 17 :
//
//          0       The master counter's length
//          1-3     Tones A, B and C's
//          4       Vibrato : how fast (bits 6-7), and how far
//          5       C's volume (bits 0-3), whether noise or vibrato changes the master counter (4), and if noise is heard (5)
//          6       A's volume (0-3), and B's (4-7)
//          7       The noise's volume (4-7), and how much of it changes the master counter (all of it)
//
//      The master counter counts the Z80's clocks. Each time that it runs out all three tones count one, and when one of those does it changes
//      over. So
//      a tone is clock / (2 * (master + 1) * (tone + 1)). Vibrato makes the master counter shorter and longer by turns, and noise does it at random.
//      The noise is 15 bits that go round every 64 clocks.
//
//      The machine puts each change in a queue with its time, and the sound's own task does it that much later. Times here are in the
//      Z80's clocks. (The queue is from mz-700's mz_sound.c.)
//

#include <stdlib.h>
#include <string.h>
#include "common_module.h"
#include "ast_module.h"
#ifndef RUNTIME
#include "esp_heap_caps.h"
#endif

#define EVENTS          (4096)                                                      // A power of 2
#define BEHIND_MS       (36)                                                        // More than a frame and a block
#define MOST_MS         (120)                                                       // Any more, and miss some out
#define LEVEL           (22000.0f / 60)                                             // All four at 15 are 60.
#define SLOWLY          (0.001f)
#define NOISE_CLOCKS    (64)
#define NOISE_HEARD     (0x4000)

typedef struct { uint32_t time;uint8_t what,data; } EVENT;

static EVENT *events;
static uint32_t in = 0,out = 0;
static uint32_t machineTime = 0;                                                    // How far the machine has got
static uint32_t playTime = 0;                                                       // How far the sound has
static float playPart = 0.0f;                                                       // and part of a clock
static int rate = 48000;
static volatile bool isOn = true;
static struct {
    uint8_t reg[8];
    int left;                                                                       // Clocks until the master counter runs out,
    int noiseLeft;                                                                  // and until the noise changes
    int count[3];                                                                   // The same for each tone, in the master's
    bool isHigh[3];
    uint16_t noise;
    uint32_t vibrato;                                                               // Counts with the noise
} chip = { .left = 1,.noiseLeft = NOISE_CLOCKS,.count = { 1,1,1 } };

#define GET(v)          __atomic_load_n(&(v),__ATOMIC_ACQUIRE)
#define SET(v,n)        __atomic_store_n(&(v),n,__ATOMIC_RELEASE)

void AUDSetOn(int on) { isOn = on != 0; }
int AUDGetOn(void) { return isOn; }

bool AUDInitialise(int sampleRate) {
    #ifdef RUNTIME
    events = malloc(sizeof(EVENT) * EVENTS);
    #else
    events = heap_caps_malloc(sizeof(EVENT) * EVENTS,MALLOC_CAP_SPIRAM);
    #endif
    rate = sampleRate;
    return events != NULL;
}

void KEEPINRAM(AUDWrite)(int what,uint8_t data,int64_t now) {
    if (events == NULL || in - GET(out) >= EVENTS) return;                          // (Full : it is running flat out.)
    events[in % EVENTS] = (EVENT){ (uint32_t)now,what,data };
    SET(in,in + 1);
}

void KEEPINRAM(AUDAdvance)(int64_t now) { SET(machineTime,(uint32_t)now); }

static void _Do(const EVENT *e) {
    if (e->what == SOUND_RESET) memset(chip.reg,0,sizeof(chip.reg)); else chip.reg[e->what] = e->data;
}

/**
 * @brief      How many clocks the master counter has this time. (It counts up, in 8 bits, so more added to it is less.)
 */
static int KEEPINRAM(_Master)(void) {
    int less = 0;
    if (chip.reg[SOUND_C_VOLUME] & 0x10) {                                          // The top 8 bits of the noise, the other way round
        for (int bit = 0;bit < 8;bit++) if (chip.noise & (NOISE_HEARD >> bit)) less |= 1 << bit;
        less &= chip.reg[SOUND_NOISE];
    } else if (((chip.vibrato >> (chip.reg[SOUND_VIBRATO] >> 6)) & 0x200) == 0) {
        less = chip.reg[SOUND_VIBRATO] & 0x3F;
    }
    return ((chip.reg[SOUND_MASTER] - less) & 0xFF) + 1;
}

/**
 * @brief      The noise's next state. The vibrato counts with it.
 */
static inline void _NextNoise(void) {
    chip.noise = (chip.noise << 1) | (~((chip.noise >> 14) ^ (chip.noise >> 13)) & 1);
    chip.noiseLeft = NOISE_CLOCKS;chip.vibrato++;
}

/**
 * @brief      Some clocks of it : its level, added up.
 */
static float KEEPINRAM(_Run)(uint32_t clocks) {
    const uint8_t volumes[3] = { chip.reg[SOUND_AB_VOLUME] & 15,chip.reg[SOUND_AB_VOLUME] >> 4,chip.reg[SOUND_C_VOLUME] & 15 };
    const uint8_t noise = (chip.reg[SOUND_C_VOLUME] & 0x20) ? chip.reg[SOUND_NOISE] >> 4 : 0;
    uint32_t sum = 0;
    //
    //      When nothing is heard the tones can stand still. (When all the registers are 0 it would be every clock.)
    //
    if (volumes[0] + volumes[1] + volumes[2] + noise == 0) {
        while ((int)clocks >= chip.noiseLeft) { clocks -= chip.noiseLeft;_NextNoise(); }
        chip.noiseLeft -= clocks;
        return 0.0f;
    }
    for (int todo = clocks;todo > 0;) {
        int n = (todo < chip.left) ? todo : chip.left;
        if (chip.noiseLeft < n) n = chip.noiseLeft;
        int level = (chip.noise & NOISE_HEARD) ? noise : 0;
        for (int i = 0;i < 3;i++) if (chip.isHigh[i]) level += volumes[i];
        sum += level * n;
        todo -= n;chip.left -= n;chip.noiseLeft -= n;
        if (chip.noiseLeft == 0) _NextNoise();
        if (chip.left == 0) {
            chip.left = _Master();
            for (int i = 0;i < 3;i++) if (--chip.count[i] == 0) { chip.isHigh[i] = !chip.isHigh[i];chip.count[i] = chip.reg[SOUND_A + i] + 1; }
        }
    }
    return sum * LEVEL;
}

static float KEEPINRAM(_Sample)(uint32_t until) {
    float sum = 0.0f;
    const uint32_t from = playTime;
    while (out != GET(in)) {
        const EVENT *e = &events[out % EVENTS];
        if ((int32_t)(e->time - until) > 0) break;
        if ((int32_t)(e->time - playTime) > 0) { sum += _Run(e->time - playTime);playTime = e->time; }
        _Do(e);
        SET(out,out + 1);
    }
    if (until != playTime) sum += _Run(until - playTime);
    playTime = until;
    return (until == from) ? 0.0f : sum / (until - from);
}

void AUDFill(int16_t *stereo,int frames) {
    static float average = 0.0f,slow = 0.0f;
    const int clock = MCHThis()->clock;
    const uint32_t now = GET(machineTime);
    const float usual = (float)clock * BEHIND_MS / 1000;
    int32_t behind = (int32_t)(now - playTime);
    if (behind > clock / 1000 * MOST_MS || behind < 0 || average == 0.0f) {     // Faster than real, or restarted
        playTime = now - (uint32_t)usual;
        while (out != GET(in) && (int32_t)(events[out % EVENTS].time - playTime) <= 0) { _Do(&events[out % EVENTS]);SET(out,out + 1); }
        behind = usual;average = usual;
    }
    average += ((float)behind - average) * 0.02f;
    float change = (average - usual) * (0.015f / (usual / 2));
    change = (change > 0.015f) ? 0.015f : (change < -0.015f) ? -0.015f : change;
    const float step = (float)clock / rate * (1.0f + change);
    for (;frames > 0;frames--) {
        playPart += step;
        const uint32_t clocks = playPart;
        playPart -= clocks;
        const bool isRunning = (int32_t)(now - playTime) > (int32_t)clocks;         // (Stopped, or slower than real : the same goes on.)
        const float y = isRunning ? _Sample(playTime + clocks) : _Run(clocks) / clocks;
        slow += (y - slow) * SLOWLY;                                                // (It is only ever above 0, and a speaker is in the middle.)
        const int16_t v = isOn ? y - slow : 0;
        *stereo++ = v;*stereo++ = v;
    }
}
