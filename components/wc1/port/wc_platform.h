// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// What the SDL stand-in (wc_sdl.c), the picture (wc_video.c) and the files
// (wc_files.c) need from the machine below them. The badge has it in
// wc_tanmatsu.c, a PC in host/host_platform.c. After tanmatsu-tyrian's
// ty_platform.h.

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define WCP_W 320
#define WCP_H 200

#define WCP_AUDIO_RATE 44100

typedef enum {
    WCP_NONE = 0,
    WCP_KEY_DOWN,     // code: an SDL scancode
    WCP_KEY_UP,
    WCP_MOVE,         // dx, dy: how far the mouse moved, in its own counts
    WCP_AT,           // dx, dy: the pointer goes to this place on the 320x200 screen
    WCP_BUTTON_DOWN,  // code: 1 left, 2 middle, 3 right
    WCP_BUTTON_UP,
    WCP_QUIT,
} wcp_event_type_t;

typedef struct {
    wcp_event_type_t type;
    uint32_t         code;
    int              dx, dy;
} wcp_event_t;

// The gamepad, buttons by their place on an Xbox pad.
enum {
    WCP_PAD_A     = 1 << 0,
    WCP_PAD_B     = 1 << 1,
    WCP_PAD_X     = 1 << 2,
    WCP_PAD_Y     = 1 << 3,
    WCP_PAD_START = 1 << 4,
    WCP_PAD_BACK  = 1 << 5,
    WCP_PAD_LB    = 1 << 6,
    WCP_PAD_RB    = 1 << 7,
    WCP_PAD_UP    = 1 << 8,
    WCP_PAD_DOWN  = 1 << 9,
    WCP_PAD_LEFT  = 1 << 10,
    WCP_PAD_RIGHT = 1 << 11,
    WCP_PAD_LS    = 1 << 12,
    WCP_PAD_RS    = 1 << 13,
};
typedef struct {
    bool     connected;
    uint32_t buttons;         // down now, or down for a moment since the last call
    int16_t  lx, ly, rx, ry;  // sticks, -32767 to 32767, down is positive
    int16_t  lt, rt;          // triggers, 0 to 32767
} wcp_pad_t;
void wcp_pad(wcp_pad_t* out);

// A picture of WCP_W x WCP_H RGB565 pixels that nothing reads now, and the
// call that shows it.
uint16_t* wcp_picture(void);
void      wcp_present(const uint16_t* picture);

uint32_t wcp_ticks_ms(void);
uint64_t wcp_micros(void);
// What the parts of a frame of flight are counted in: microseconds. On a PC
// with WC_COUNT=1 thousands of instructions of the calling thread.
uint64_t wcp_cost(void);
void     wcp_delay_ms(uint32_t ms);

bool wcp_poll(wcp_event_t* ev);

// Fills `frames` stereo frames of signed 16 bit at WCP_AUDIO_RATE.
typedef void (*wcp_audio_fill_t)(int16_t* samples, int frames);
bool wcp_audio_start(wcp_audio_fill_t fill);
void wcp_audio_stop(void);

// Called before pthread_create() for a thread of SDL's: core, priority and
// stack go by its name.
void wcp_thread_config(const char* name);

// A line of the port's or the engine's, for the log.
void wcp_log(const char* format, ...) __attribute__((format(printf, 1, 2)));

// The folder with GAMEDAT in it, and the one for saves and settings. No "/"
// at the end.
const char* wcp_game_dir(void);
const char* wcp_save_dir(void);

// The end of the program. status 0 is a normal end.
void wcp_exit(int status) __attribute__((noreturn));

// wc_sdl.c, wc_video.c and wc_game.c count these. A call takes the numbers
// and sets them to zero.
typedef struct {
    uint32_t pictures;      // presented
    uint32_t convert_us;    // 8 bit to RGB565
    uint32_t mix_us;        // the engine's sound, all of it
    uint32_t mix_blocks;    // of 256 frames
    uint32_t mix_worst_us;  // the longest block
    uint32_t late_blocks;   // the sound output found none ready
    uint32_t flight_frames;
    uint32_t flight_us;     // of work: input, simulation, drawing, cockpit
    uint32_t flight_worst_us;
    uint32_t ships;         // the sum over the frames
} wcp_stats_t;
extern wcp_stats_t wcp_stats;
void               wcp_take_stats(wcp_stats_t* out);

// wc_game.c. The file gets a line for each frame of flight.
void wc_game_record_flight(const char* path);
void wc_game_finish_record(void);
// True while the arrow keys steer a ship, and not the pointer.
bool wc_game_in_flight(void);

int wc1_main(int argc, char** argv);  // the engine's main(), launcher.c

#ifdef __cplusplus
}
#endif
