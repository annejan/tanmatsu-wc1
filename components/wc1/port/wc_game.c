// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The places where the port looks into the engine: its waits, its end, and
// how long a frame of flight takes. The linker sends the engine's own calls
// here (--wrap, sources.cmake).

#include <stdio.h>
#include <stdlib.h>

#include "wc1.h"
#include "wc_platform.h"

wcp_stats_t wcp_stats;

void wcp_take_stats(wcp_stats_t* out) {
    *out      = wcp_stats;
    wcp_stats = (wcp_stats_t){0};
}

void __wrap_exit(int status) {
    wcp_exit(status);
}

// The original waits for its timer in a loop that does nothing else.
void __wrap_WaitForFrameTick(void) {
    while (bFrameTickPendingFlag) {
        wcp_delay_ms(1);
    }
}

int __real_IsFrameTickElapsed(void);
int __wrap_IsFrameTickElapsed(void) {
    const int elapsed = __real_IsFrameTickElapsed();
    if (!elapsed) {
        wcp_delay_ms(1);
    }
    return elapsed;
}

bool wc_game_in_flight(void) {
    return SdlSpaceflightInputActive() != 0;
}

// RunSpaceFlight reads the clock six times in a frame, in this order: start,
// after the input, the simulation, the drawing and the cockpit, and after
// the picture was shown.
#define RECORDS 8192
typedef struct {
    uint32_t ms;
    uint16_t part[5];  // microseconds, at most 65535
    uint8_t  view, cockpitless, ships, objects;
    int8_t   pitch, yaw, roll;  // what the player steers, -9 to 9
} flight_record_t;

static flight_record_t* records;

// A scripted run has the same random numbers each time, on the badge and on a
// PC: the game seeds them from the clock, and each C library has its own.
int  __real_rand(void);
void __real_srand(unsigned seed);

void __wrap_srand(unsigned seed) {
    __real_srand(seed);
}

int __wrap_rand(void) {
    static uint32_t state = 1;
    if (records == NULL) {
        return __real_rand();
    }
    state = state * 214013u + 2531011u;
    return (int)(state >> 16 & 0x7fff);
}

// How long the engine's sound takes: the music and the effects on the OPL2.
static SdlAudioMixer real_mixer;
static void timed_mixer(void* stream, unsigned int bytes) {
    const uint64_t start = wcp_micros();
    real_mixer(stream, bytes);
    const uint32_t us = (uint32_t)(wcp_micros() - start);
    wcp_stats.mix_us += us;
    wcp_stats.mix_blocks++;
    if (us > wcp_stats.mix_worst_us) {
        wcp_stats.mix_worst_us = us;
    }
}

int __real_SdlStartAudio(SdlAudioMixer mixer, CRITICAL_SECTION* section, unsigned int* tick, int ahead);
int __wrap_SdlStartAudio(SdlAudioMixer mixer, CRITICAL_SECTION* section, unsigned int* tick, int ahead) {
    real_mixer = mixer;
    return __real_SdlStartAudio(timed_mixer, section, tick, ahead);
}

static int              record_count;
static const char*      record_path;

void wc_game_record_flight(const char* path) {
    records     = malloc(RECORDS * sizeof(*records));
    record_path = path;
}

void wc_game_finish_record(void) {
    FILE* f = records != NULL && record_count > 0 ? fopen(record_path, "w") : NULL;
    if (f == NULL) {
        return;
    }
    fprintf(f, "ms,input,sim,render,cockpit,present,view,cockpitless,ships,objects,pitch,yaw,roll\n");
    for (int i = 0; i < record_count; i++) {
        const flight_record_t* r = &records[i];
        fprintf(f, "%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%d,%d,%d\n", (unsigned)r->ms, r->part[0], r->part[1], r->part[2], r->part[3],
                r->part[4], r->view, r->cockpitless, r->ships, r->objects, r->pitch, r->yaw, r->roll);
    }
    fclose(f);
    record_count = 0;
}

void __real_ReadPerformanceCounter(LARGE_INTEGER* counter);
void __wrap_ReadPerformanceCounter(LARGE_INTEGER* counter) {
    static const void* site[6];
    static uint64_t    at[6];
    const void*        from = __builtin_return_address(0);
    int                i    = 0;
    __real_ReadPerformanceCounter(counter);
    while (i < 6 && site[i] != NULL && site[i] != from) {
        i++;
    }
    if (i == 6) {
        return;
    }
    site[i] = from;
    // The game's own way into a flight sets this. A flight started from the
    // command line has no keys for the views and the weapons without it.
    bKeyEventQueueEnabled = 1;
    at[i]                 = wcp_cost();
    if (i != 5) {
        return;
    }
    int ships = 0, objects = 0;
    for (int k = 0; k < SPACE_OBJECT_COUNT; k++) {
        objects += aeObjectClass[k] != OBJECT_CLASS_NULL;
        ships += aeObjectClass[k] >= OBJECT_CLASS_SHIP;
    }
    const uint32_t work = (uint32_t)(at[4] - at[0]);
    wcp_stats.flight_frames++;
    wcp_stats.flight_us += work;
    wcp_stats.ships += (uint32_t)ships;
    if (work > wcp_stats.flight_worst_us) {
        wcp_stats.flight_worst_us = work;
    }
    if (records != NULL && record_count < RECORDS) {
        flight_record_t* r = &records[record_count++];
        r->ms              = wcp_ticks_ms();
        for (int k = 0; k < 5; k++) {
            const uint64_t us = at[k + 1] - at[k];
            r->part[k]        = us > 65535 ? 65535 : (uint16_t)us;
        }
        r->view        = (uint8_t)cScreenViewMode;
        r->cockpitless = bCockpitlessView != 0;
        r->ships       = (uint8_t)ships;
        r->objects     = (uint8_t)objects;
        r->pitch       = (int8_t)stRotationInput.x;
        r->yaw         = (int8_t)stRotationInput.y;
        r->roll        = (int8_t)stRotationInput.z;
    }
}
