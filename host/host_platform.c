// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// wc_platform.h on a PC, without a window. The input comes from a script, a
// "shot" of it writes a PPM file, the sound goes to a raw file, and the end
// prints how long things took.
//
//   wchost <folder with GAMEDAT> <output folder> <seconds> [script] -- [the engine's options]
//
// The saves go to the output folder. The script: port/wc_script.h.

#include <pthread.h>
#include <stdarg.h>
#include <linux/perf_event.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>
#include <unistd.h>

#include "wc_platform.h"
#include "wc_script.h"

static const char *game_dir, *out_dir;
static uint32_t    run_ms;
static uint16_t    buffer[WCP_W * WCP_H];
static int         shots;

static wcp_audio_fill_t fill_fn;
static FILE*            sound;
static volatile bool    sound_on;
static pthread_t        sound_thread;

uint64_t wcp_micros(void) {
    static uint64_t first;
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    const uint64_t now = (uint64_t)t.tv_sec * 1000000 + (uint64_t)t.tv_nsec / 1000;
    if (first == 0) {
        first = now;
    }
    return now - first;
}

uint32_t wcp_ticks_ms(void) {
    return (uint32_t)(wcp_micros() / 1000);
}

// The game's thread alone asks for this.
uint64_t wcp_cost(void) {
    static int counter = -2;
    uint64_t   count;
    if (counter == -2) {
        struct perf_event_attr attr = {
            .type = PERF_TYPE_HARDWARE, .size = sizeof(attr), .config = PERF_COUNT_HW_INSTRUCTIONS,
            .exclude_kernel = 1, .exclude_hv = 1};
        counter = getenv("WC_COUNT") == NULL ? -1 : (int)syscall(SYS_perf_event_open, &attr, 0, -1, -1, 0);
    }
    if (counter < 0 || read(counter, &count, sizeof(count)) != sizeof(count)) {
        return wcp_micros();
    }
    return count / 1000;
}

void wcp_delay_ms(uint32_t ms) {
    usleep(ms * 1000);
}

static void* sound_main(void* arg) {
    int16_t        block[512 * 2];
    uint64_t       mixed = 0;
    const uint64_t start = wcp_micros();
    (void)arg;
    while (sound_on) {
        while (mixed < (wcp_micros() - start) * WCP_AUDIO_RATE / 1000000) {
            fill_fn(block, 512);
            fwrite(block, 4, 512, sound);
            mixed += 512;
        }
        usleep(2000);
    }
    return NULL;
}

bool wcp_audio_start(wcp_audio_fill_t fill) {
    char name[512];
    snprintf(name, sizeof(name), "%s/sound-44100-s16-stereo.raw", out_dir);
    sound    = fopen(name, "wb");
    fill_fn  = fill;
    sound_on = sound != NULL;
    return sound_on && pthread_create(&sound_thread, NULL, sound_main, NULL) == 0;
}

void wcp_audio_stop(void) {
    if (sound_on) {
        sound_on = false;
        pthread_join(sound_thread, NULL);
        fclose(sound);
    }
}

void wcp_thread_config(const char* name) {
    (void)name;
}

static void __attribute__((noreturn)) finish(int status) {
    wcp_stats_t s;
    wcp_take_stats(&s);
    wc_game_finish_record();
    printf("host: %u pictures in %u ms; %u frames of flight, work %.0f us a frame, worst %u; "
           "sound %u blocks, %.0f us a block, worst %u, %u late\n",
           s.pictures, wcp_ticks_ms(), s.flight_frames, s.flight_frames ? (double)s.flight_us / s.flight_frames : 0.0,
           s.flight_worst_us, s.mix_blocks, s.mix_blocks ? (double)s.mix_us / s.mix_blocks : 0.0, s.mix_worst_us,
           s.late_blocks);
    fflush(NULL);
    _exit(status);
}

uint16_t* wcp_picture(void) {
    return buffer;
}

// The last picture: many screens stand still.
static void take_shot(void) {
    const uint16_t* p = buffer;
    if (wc_script_take_shot()) {
        char name[512];
        snprintf(name, sizeof(name), "%s/shot%03d.ppm", out_dir, shots++);
        FILE* f = fopen(name, "wb");
        if (f != NULL) {
            fprintf(f, "P6\n%d %d\n255\n", WCP_W, WCP_H);
            for (int i = 0; i < WCP_W * WCP_H; i++) {
                const uint8_t rgb[3] = {(uint8_t)((p[i] >> 11) << 3), (uint8_t)(((p[i] >> 5) & 63) << 2),
                                        (uint8_t)((p[i] & 31) << 3)};
                fwrite(rgb, 1, 3, f);
            }
            fclose(f);
        }
        printf("host: %u ms: %s\n", wcp_ticks_ms(), name);
    }
}

void wcp_present(const uint16_t* picture) {
    (void)picture;
}

bool wcp_poll(wcp_event_t* ev) {
    const uint32_t now = wcp_ticks_ms();
    if (now >= run_ms || wc_script_ended()) {
        finish(0);
    }
    take_shot();
    return wc_script_poll(now, ev);
}

void wcp_pad(wcp_pad_t* out) {
    static bool seen;
    *out = (wcp_pad_t){.buttons = wc_script_pad()};
    seen |= out->buttons != 0;
    out->connected = seen;
}

void wcp_log(const char* format, ...) {
    va_list args;
    va_start(args, format);
    printf("port: ");
    vprintf(format, args);
    printf("\n");
    va_end(args);
}

const char* wcp_game_dir(void) {
    return game_dir;
}

const char* wcp_save_dir(void) {
    return out_dir;
}

void wcp_exit(int status) {
    printf("host: exit(%d) at %u ms\n", status, wcp_ticks_ms());
    finish(status);
}

int main(int argc, char* argv[]) {
    static char game[512], out[512], record[600];
    if (argc < 4 || realpath(argv[1], game) == NULL) {
        fprintf(stderr,
                "wchost <folder with GAMEDAT> <output folder> <seconds> [script] -- [the engine's options]\n");
        return 2;
    }
    mkdir(argv[2], 0777);
    if (realpath(argv[2], out) == NULL) {
        return 2;
    }
    game_dir = game;
    out_dir  = out;
    run_ms   = (uint32_t)(atof(argv[3]) * 1000);
    int at   = 4;
    if (at < argc && strcmp(argv[at], "--") != 0 && !wc_script_load(argv[at++])) {
        fprintf(stderr, "no script\n");
        return 2;
    }
    if (at < argc && strcmp(argv[at], "--") == 0) {
        at++;
    }
    char* args[32] = {"wc1"};
    int   n        = 1;
    while (at < argc && n < 31) {
        args[n++] = argv[at++];
    }
    snprintf(record, sizeof(record), "%s/flight.csv", out);
    wc_game_record_flight(record);
    wcp_exit(wc1_main(n, args));
}
