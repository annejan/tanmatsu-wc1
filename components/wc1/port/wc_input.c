// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// Input on the badge: its keyboard, and a USB keyboard, mouse and gamepad.
// From tanmatsu-tyrian's ty_input.c.
//
// Each key keeps its own name here; wc_sdl.c decides what the arrow keys do.
// Fn with F1 to F6 gives F7 to F12.
// The volume keys change the speaker's volume; the power button leaves.

#include "wc_input.h"

#include <stdatomic.h>
#include <string.h>

#include "badge_hid_host.h"
#include "bsp/input.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "tpk_audio.h"
#include "tpk_crashlog.h"
#include "usb_mouse.h"

typedef struct {
    uint16_t pc;
    uint8_t  key;
} key_map_t;

// PC set 1 (BSP) to SDL scancode.
static const key_map_t key_map[] = {
    {BSP_INPUT_SCANCODE_ESC, 41},
    {BSP_INPUT_SCANCODE_ENTER, 40},
    {BSP_INPUT_SCANCODE_ESCAPED_KPENTER, 88},
    {BSP_INPUT_SCANCODE_BACKSPACE, 42},
    {BSP_INPUT_SCANCODE_TAB, 43},
    {BSP_INPUT_SCANCODE_SPACE, 44},
    {BSP_INPUT_SCANCODE_1, 30},
    {BSP_INPUT_SCANCODE_2, 31},
    {BSP_INPUT_SCANCODE_3, 32},
    {BSP_INPUT_SCANCODE_4, 33},
    {BSP_INPUT_SCANCODE_5, 34},
    {BSP_INPUT_SCANCODE_6, 35},
    {BSP_INPUT_SCANCODE_7, 36},
    {BSP_INPUT_SCANCODE_8, 37},
    {BSP_INPUT_SCANCODE_9, 38},
    {BSP_INPUT_SCANCODE_0, 39},
    {BSP_INPUT_SCANCODE_A, 4},
    {BSP_INPUT_SCANCODE_B, 5},
    {BSP_INPUT_SCANCODE_C, 6},
    {BSP_INPUT_SCANCODE_D, 7},
    {BSP_INPUT_SCANCODE_E, 8},
    {BSP_INPUT_SCANCODE_F, 9},
    {BSP_INPUT_SCANCODE_G, 10},
    {BSP_INPUT_SCANCODE_H, 11},
    {BSP_INPUT_SCANCODE_I, 12},
    {BSP_INPUT_SCANCODE_J, 13},
    {BSP_INPUT_SCANCODE_K, 14},
    {BSP_INPUT_SCANCODE_L, 15},
    {BSP_INPUT_SCANCODE_M, 16},
    {BSP_INPUT_SCANCODE_N, 17},
    {BSP_INPUT_SCANCODE_O, 18},
    {BSP_INPUT_SCANCODE_P, 19},
    {BSP_INPUT_SCANCODE_Q, 20},
    {BSP_INPUT_SCANCODE_R, 21},
    {BSP_INPUT_SCANCODE_S, 22},
    {BSP_INPUT_SCANCODE_T, 23},
    {BSP_INPUT_SCANCODE_U, 24},
    {BSP_INPUT_SCANCODE_V, 25},
    {BSP_INPUT_SCANCODE_W, 26},
    {BSP_INPUT_SCANCODE_X, 27},
    {BSP_INPUT_SCANCODE_Y, 28},
    {BSP_INPUT_SCANCODE_Z, 29},
    {BSP_INPUT_SCANCODE_MINUS, 45},
    {BSP_INPUT_SCANCODE_EQUAL, 46},
    {BSP_INPUT_SCANCODE_LEFTBRACE, 47},
    {BSP_INPUT_SCANCODE_RIGHTBRACE, 48},
    {BSP_INPUT_SCANCODE_BACKSLASH, 49},
    {BSP_INPUT_SCANCODE_SEMICOLON, 51},
    {BSP_INPUT_SCANCODE_APOSTROPHE, 52},
    {BSP_INPUT_SCANCODE_GRAVE, 53},
    {BSP_INPUT_SCANCODE_COMMA, 54},
    {BSP_INPUT_SCANCODE_DOT, 55},
    {BSP_INPUT_SCANCODE_SLASH, 56},
    {BSP_INPUT_SCANCODE_CAPSLOCK, 57},
    {BSP_INPUT_SCANCODE_F7, 64},
    {BSP_INPUT_SCANCODE_F8, 65},
    {BSP_INPUT_SCANCODE_F9, 66},
    {BSP_INPUT_SCANCODE_F10, 67},
    {BSP_INPUT_SCANCODE_F11, 68},
    {BSP_INPUT_SCANCODE_F12, 69},
    {BSP_INPUT_SCANCODE_ESCAPED_GREY_INSERT, 73},
    {BSP_INPUT_SCANCODE_ESCAPED_GREY_HOME, 74},
    {BSP_INPUT_SCANCODE_ESCAPED_GREY_PGUP, 75},
    {BSP_INPUT_SCANCODE_ESCAPED_GREY_DEL, 76},
    {BSP_INPUT_SCANCODE_ESCAPED_GREY_END, 77},
    {BSP_INPUT_SCANCODE_ESCAPED_GREY_PGDN, 78},
    {BSP_INPUT_SCANCODE_ESCAPED_GREY_RIGHT, 79},
    {BSP_INPUT_SCANCODE_ESCAPED_GREY_LEFT, 80},
    {BSP_INPUT_SCANCODE_ESCAPED_GREY_DOWN, 81},
    {BSP_INPUT_SCANCODE_ESCAPED_GREY_UP, 82},
    {BSP_INPUT_SCANCODE_LEFTCTRL, 224},
    {BSP_INPUT_SCANCODE_LEFTSHIFT, 225},
    {BSP_INPUT_SCANCODE_LEFTALT, 226},
    {BSP_INPUT_SCANCODE_ESCAPED_RCTRL, 228},
    {BSP_INPUT_SCANCODE_RIGHTSHIFT, 229},
    {BSP_INPUT_SCANCODE_ESCAPED_RALT, 230},
};

// The game's event queue

#define QUEUE_SIZE 128
static wcp_event_t queue[QUEUE_SIZE];
static int         queue_head, queue_count;

static void push(wcp_event_type_t type, uint32_t code, int dx, int dy) {
    if (queue_count < QUEUE_SIZE) {
        queue[(queue_head + queue_count) % QUEUE_SIZE] = (wcp_event_t){type, code, dx, dy};
        queue_count++;
    }
}

static void poll_mouse(void) {
    static const uint8_t number[3] = {1, 3, 2};  // left, right, middle
    static uint8_t       was;
    int                  dx, dy, wheel;
    uint8_t              now, changed;
    if (!usb_mouse_poll(&dx, &dy, &wheel, &now, &changed)) {
        return;
    }
    if (dx != 0 || dy != 0) {
        push(WCP_MOVE, 0, dx, dy);
    }
    for (int b = 0; b < 3; b++) {
        const bool before = (was >> b) & 1, is = (now >> b) & 1;
        if (before != is) {
            push(is ? WCP_BUTTON_DOWN : WCP_BUTTON_UP, number[b], 0, 0);
        } else if ((changed >> b) & 1) {
            // Down and up again (or up and down) since the last report.
            push(is ? WCP_BUTTON_UP : WCP_BUTTON_DOWN, number[b], 0, 0);
            push(is ? WCP_BUTTON_DOWN : WCP_BUTTON_UP, number[b], 0, 0);
        }
    }
    was = now & 7;
}

static void handle_scancode(uint32_t code) {
    const bool pressed = (code & BSP_INPUT_SCANCODE_RELEASE_MODIFIER) == 0;
    code &= ~(uint32_t)BSP_INPUT_SCANCODE_RELEASE_MODIFIER;
    // The badge has F1 to F6 only: with Fn they are F7 to F12.
    static bool fn, shifted[6];
    if (code == BSP_INPUT_SCANCODE_FN) {
        fn = pressed;
        return;
    }
    if (code >= BSP_INPUT_SCANCODE_F1 && code <= BSP_INPUT_SCANCODE_F6) {
        const uint32_t i = code - BSP_INPUT_SCANCODE_F1;
        if (pressed) {
            shifted[i] = fn;
        }
        push(pressed ? WCP_KEY_DOWN : WCP_KEY_UP, 58 + i + (shifted[i] ? 6 : 0), 0, 0);
        return;
    }
    for (size_t i = 0; i < sizeof(key_map) / sizeof(key_map[0]); i++) {
        if (key_map[i].pc == code) {
            push(pressed ? WCP_KEY_DOWN : WCP_KEY_UP, key_map[i].key, 0, 0);
            return;
        }
    }
}

// The gamepad. A task samples it every 10 ms: the game looks once in a frame
// (50 ms), and a quick tap must not be lost.

static atomic_uint pad_now;   // the buttons down at the last sample
static atomic_uint pad_seen;  // and every button down since the game looked
static atomic_int  pad_axes[6];  // lx, ly, rx, ry, lt, rt
static atomic_bool pad_there;

static void sample_pad(void) {
    badge_hid_state_t st;
    badge_hid_get_state(&st);
    // Not device_connected: any device that leaves clears it, so a mouse
    // pulled out would stop a gamepad that is still there.
    if (!st.gamepad_seen) {
        atomic_store(&pad_there, false);
        atomic_store(&pad_now, 0);
        for (int i = 0; i < 6; i++) {
            atomic_store(&pad_axes[i], 0);
        }
        return;
    }
    const gamepad_report_t* g = &st.gamepad;
    if (!g->valid) {
        return;
    }
    uint32_t b = 0;
    b |= g->buttons.a ? WCP_PAD_A : 0;
    b |= g->buttons.b ? WCP_PAD_B : 0;
    b |= g->buttons.x ? WCP_PAD_X : 0;
    b |= g->buttons.y ? WCP_PAD_Y : 0;
    b |= g->buttons.start ? WCP_PAD_START : 0;
    b |= g->buttons.select ? WCP_PAD_BACK : 0;
    b |= g->buttons.l1 ? WCP_PAD_LB : 0;
    b |= g->buttons.r1 ? WCP_PAD_RB : 0;
    b |= g->buttons.l3 ? WCP_PAD_LS : 0;
    b |= g->buttons.r3 ? WCP_PAD_RS : 0;
    b |= g->dpad_up ? WCP_PAD_UP : 0;
    b |= g->dpad_down ? WCP_PAD_DOWN : 0;
    b |= g->dpad_left ? WCP_PAD_LEFT : 0;
    b |= g->dpad_right ? WCP_PAD_RIGHT : 0;
    atomic_store(&pad_now, b);
    atomic_fetch_or(&pad_seen, b);
    // Some pads have triggers that are buttons only.
    const int axes[6] = {
        (g->lx - 128) * 258,
        (g->ly - 128) * 258,
        (g->rx - 128) * 258,
        (g->ry - 128) * 258,
        g->buttons.l2 && g->lt == 0 ? 32767 : g->lt * 128,
        g->buttons.r2 && g->rt == 0 ? 32767 : g->rt * 128,
    };
    for (int i = 0; i < 6; i++) {
        atomic_store(&pad_axes[i], axes[i] < -32767 ? -32767 : axes[i] > 32767 ? 32767 : axes[i]);
    }
    atomic_store(&pad_there, true);
}

void wc_input_pad(wcp_pad_t* out) {
    out->connected = atomic_load(&pad_there);
    out->buttons   = atomic_exchange(&pad_seen, 0) | atomic_load(&pad_now);
    out->lx        = (int16_t)atomic_load(&pad_axes[0]);
    out->ly        = (int16_t)atomic_load(&pad_axes[1]);
    out->rx        = (int16_t)atomic_load(&pad_axes[2]);
    out->ry        = (int16_t)atomic_load(&pad_axes[3]);
    out->lt        = (int16_t)atomic_load(&pad_axes[4]);
    out->rt        = (int16_t)atomic_load(&pad_axes[5]);
}

// The BSP's input queue has 32 places, and what does not fit is lost. A
// task takes the events from it at once into a queue with more room.
static QueueHandle_t bsp_queue, game_queue;
static TaskHandle_t  drain_handle;

static void drain_task(void* arg) {
    (void)arg;
    bsp_input_event_t event;
    for (;;) {
        if (xQueueReceive(bsp_queue, &event, pdMS_TO_TICKS(10)) == pdTRUE) {
            // The power button here and not in wc_input_poll(): a game that
            // loads or hangs does not get there.
            if (event.type == INPUT_EVENT_TYPE_ACTION) {
                if (event.args_action.type == BSP_INPUT_ACTION_TYPE_POWER_BUTTON && event.args_action.state) {
                    wc_tanmatsu_leave();
                }
            } else if (event.type == INPUT_EVENT_TYPE_SCANCODE) {
                xQueueSend(game_queue, &event, 0);
            } else if (event.type == INPUT_EVENT_TYPE_NAVIGATION && event.args_navigation.state) {
                const int step = event.args_navigation.key == BSP_INPUT_NAVIGATION_KEY_VOLUME_UP     ? 5
                                 : event.args_navigation.key == BSP_INPUT_NAVIGATION_KEY_VOLUME_DOWN ? -5
                                                                                                     : 0;
                if (step != 0) {
                    tpk_audio_set_volume(tpk_audio_get_volume() + step);
                }
            }
        }
        sample_pad();
    }
}

void wc_input_start(void) {
    if (bsp_input_get_queue(&bsp_queue) != ESP_OK || bsp_queue == NULL) {
        return;
    }
    game_queue = xQueueCreate(128, sizeof(bsp_input_event_t));
    if (game_queue == NULL ||
        xTaskCreatePinnedToCore(drain_task, "wc-input", 4096, NULL, 6, &drain_handle, 1) != pdPASS) {
        ESP_LOGE("wc-input", "Could not start the input task");
    }
}

void wc_input_stop(void) {
    if (drain_handle != NULL && drain_handle != xTaskGetCurrentTaskHandle()) {
        vTaskDelete(drain_handle);
        drain_handle = NULL;
    }
}

bool wc_input_poll(wcp_event_t* ev) {
    if (queue_count == 0) {
        bsp_input_event_t event;
        while (game_queue != NULL && queue_count < QUEUE_SIZE - 16 && xQueueReceive(game_queue, &event, 0) == pdTRUE) {
            handle_scancode(event.args_scancode.scancode);
        }
        poll_mouse();
    }
    if (queue_count == 0) {
        return false;
    }
    *ev        = queue[queue_head];
    queue_head = (queue_head + 1) % QUEUE_SIZE;
    queue_count--;
    return true;
}
