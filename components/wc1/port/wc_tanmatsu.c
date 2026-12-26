// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The badge below wc_platform.h, and the game's start and end. After
// tanmatsu-tyrian's ty_tanmatsu.c.

#include "wc_tanmatsu.h"

#include <pthread.h>
#include <stdarg.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "badge_hid_host.h"
#include "bsp/device.h"
#include "bsp/power.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_pm.h"
#include "esp_pthread.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/idf_additions.h"
#include "freertos/task.h"
#include "sdkconfig.h"
#include "tpk_audio.h"
#include "tpk_crashlog.h"
#include "tpk_display.h"
#include "tpk_heartbeat.h"
#include "tpk_profiler.h"
#include "tpk_sdlog.h"
#include "wc_input.h"
#include "wc_platform.h"
#include "wc_script.h"
#include "usb_mouse.h"

_Static_assert(TPK_AUDIO_SAMPLE_RATE == WCP_AUDIO_RATE, "set CONFIG_TPK_AUDIO_SAMPLE_RATE");

static const char TAG[] = "wc1";

#define GAME_STACK       (160 * 1024)  // the launcher options alone are 45 KB, on the stack
#define START_VOLUME     100   // the scale is in decibels: 60 is hardly heard
#define LEAVE_TIMEOUT_MS 3000  // how long the game gets to stop after the power button

static wc_fatal_fn  show_error;
static TaskHandle_t game_handle, leave_handle;
static atomic_bool  quit_asked;
static bool         display_ready, scripted;
static uint16_t*    pictures[3];  // one on its way to the panel, one waiting, one to draw into
static int          picture_number, shots;

static void __attribute__((noreturn)) quit_to_launcher(void) {
    // The game that ends and the power button can both get here.
    static atomic_flag quitting = ATOMIC_FLAG_INIT;
    if (atomic_flag_test_and_set(&quitting)) {
        for (;;) {
            vTaskDelay(portMAX_DELAY);
        }
    }
    tpk_crashlog_pause(true);
    ESP_LOGI(TAG, "Quitting to the launcher");
    if (scripted) {
        wc_game_finish_record();
    }
    tpk_heartbeat_quit();
#ifndef WC_RELEASE
    tpk_profiler_stop(WC_GAME_DIR "/profile.bin");
#endif
    // Nothing may keep running that could hold the badge on a blank screen:
    // the sound, the last picture, USB.
    tpk_audio_stop();
    if (display_ready) {
        tpk_display_present_wait_ms(500);
    }
    wc_input_stop();
    if (badge_hid_deinit() == ESP_OK) {
        bsp_power_set_usb_host_boost_enabled(false);
    }
    tpk_sdlog_flush();
    tpk_sdlog_stop();
    bsp_device_restart_to_launcher();
    for (;;) {
        vTaskDelay(portMAX_DELAY);
    }
}

// The engine's exit(). An error goes on the screen.
void wcp_exit(int status) {
    ESP_LOGI(TAG, "The engine ended (%d)", status);
    if (status != 0) {
        static const char text[] =
            "The game stopped with an error.\n\n"
            "Are all files of GAMEDAT in " WC_FOLDER "/GAMEDAT\non the SD card, and whole?";
        tpk_heartbeat_note("the engine ended with an error, %d", status);
        tpk_crashlog_pause(true);
        tpk_audio_stop();
        if (display_ready) {
            tpk_display_present_wait_ms(500);
        }
        wc_input_stop();
        if (!scripted && show_error != NULL) {
            show_error(text);  // waits for a key and starts the launcher
        }
    }
    quit_to_launcher();
}

// A failed allocation is logged at once, at most 5 lines a second.
static void alloc_failed(size_t size, uint32_t caps, const char* function) {
    static int64_t window_us;
    static int     lines;
    const int64_t  now = esp_timer_get_time();
    if (now - window_us > 1000000) {
        window_us = now;
        lines     = 0;
    }
    if (++lines <= 5) {
        ESP_LOGW(TAG, "Allocation of %u bytes (caps 0x%x) failed in %s; internal %u free, PSRAM %u free", (unsigned)size,
                 (unsigned)caps, function ? function : "?", (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                 (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    }
}

#define MAX_ARGS 15
// "custom": every button of a gamepad does something, not only two of them.
static char* argv[MAX_ARGS + 1] = {"wc1", "--joystick-mode=custom"};
static int   argc               = 2;

void wc_tanmatsu_option(const char* option) {
    if (argc < MAX_ARGS) {
        argv[argc++] = (char*)option;
    }
}

// args.txt: one option of the engine on each line, for tests.
static void game_task(void* arg) {
    (void)arg;

    for (int i = 0; i < 3; i++) {
        pictures[i] = tpk_display_alloc_buffer(WCP_W, WCP_H);
    }
    if (pictures[0] == NULL || pictures[1] == NULL || pictures[2] == NULL ||
        tpk_display_init(WCP_W, WCP_H) != ESP_OK) {
        ESP_LOGE(TAG, "Could not start the display");
        wcp_exit(1);
    }
    // The game was drawn for a 4:3 monitor.
    tpk_display_set_pixel_aspect(1.2f);
    display_ready = true;

    FILE* f = fopen(WC_GAME_DIR "/args.txt", "r");
    if (f != NULL) {
        char line[80];
        while (fgets(line, sizeof(line), f) != NULL) {
            line[strcspn(line, "\r\n")] = '\0';
            if (line[0] != '\0' && line[0] != '#') {
                wc_tanmatsu_option(strdup(line));
                ESP_LOGI(TAG, "argument: %s", line);
            }
        }
        fclose(f);
    }
    wcp_exit(wc1_main(argc, argv));
}

// The port's part of the heartbeat line: where the time goes.
static void extra(char* text, size_t size) {
    static int64_t  last_us;
    static uint32_t last_idle[2], last_total;
    wcp_stats_t     s;
    wcp_take_stats(&s);
    const int64_t  now = esp_timer_get_time();
    const uint32_t ms  = (uint32_t)((now - last_us) / 1000);
    last_us            = now;
    int idle[2]           = {-1, -1};
#if CONFIG_FREERTOS_GENERATE_RUN_TIME_STATS
    const uint32_t total = (uint32_t)portGET_RUN_TIME_COUNTER_VALUE();
    for (int c = 0; c < 2; c++) {
        const uint32_t v = (uint32_t)ulTaskGetIdleRunTimeCounterForCore(c);
        if (total != last_total) {
            idle[c] = (int)(100ull * (v - last_idle[c]) / (total - last_total));
        }
        last_idle[c] = v;
    }
    last_total = total;
#endif
    const uint32_t flights = s.flight_frames > 0 ? s.flight_frames : 1;
    snprintf(text, size,
             "flight: %u frames, work %u us, worst %u, %u.%u ships; pictures %u, convert %u us; "
             "sound %u ms/s, worst block %u us, late %u; idle %d%% %d%%",
             (unsigned)s.flight_frames, (unsigned)(s.flight_us / flights), (unsigned)s.flight_worst_us,
             (unsigned)(s.ships / flights), (unsigned)(s.ships * 10 / flights % 10), (unsigned)s.pictures,
             (unsigned)(s.pictures ? s.convert_us / s.pictures : 0), (unsigned)(ms ? s.mix_us / ms : 0),
             (unsigned)s.mix_worst_us, (unsigned)s.late_blocks, idle[0], idle[1]);
}

// The power button. The game gets a quit request and ends. A game that loads
// or hangs does not: a second press, or some seconds, and this task ends it.
static void leave_task(void* arg) {
    (void)arg;
    ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(LEAVE_TIMEOUT_MS));
    ESP_LOGW(TAG, "The game did not stop by itself");
    quit_to_launcher();
}

void wc_tanmatsu_leave(void) {
    if (leave_handle != NULL) {
        xTaskNotifyGive(leave_handle);
        return;
    }
    ESP_LOGI(TAG, "Power button: leaving");
    atomic_store(&quit_asked, true);
    // 8 KB: the quit flushes files and stops USB on this stack.
    if (xTaskCreatePinnedToCore(leave_task, "wc-leave", 8192, NULL, 7, &leave_handle, 1) != pdPASS) {
        leave_handle = NULL;
    }
}

void wc_tanmatsu_start(wc_fatal_fn fatal) {
    show_error = fatal;
#if CONFIG_PM_ENABLE
    // The sdkconfig turns on frequency scaling. The game wants full speed.
    static esp_pm_lock_handle_t pm_lock;
    if (esp_pm_lock_create(ESP_PM_CPU_FREQ_MAX, 0, "wc1", &pm_lock) == ESP_OK) {
        esp_pm_lock_acquire(pm_lock);
    }
#endif
    heap_caps_register_failed_alloc_callback(alloc_failed);

    // script.txt is input for a run with nobody there. In every build, so
    // that the release build can be tested as it is. Such a run keeps a
    // record on the card: the release build has no log.
    scripted = wc_script_load(WC_GAME_DIR "/script.txt");
    tpk_heartbeat_set_extra(extra);
    if (scripted) {
        ESP_LOGW(TAG, "Input from " WC_GAME_DIR "/script.txt");
        tpk_heartbeat_record(WC_RECORD);
        wc_game_record_flight(WC_GAME_DIR "/flight.csv");
    }
    usb_mouse_start();
    wc_input_start();

    if (xTaskCreatePinnedToCoreWithCaps(game_task, "wc-game", GAME_STACK, NULL, 5, &game_handle, 0,
                                        MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) != pdPASS) {
        ESP_LOGE(TAG, "Not enough memory to start the game");
        wcp_exit(1);
    }
    tpk_heartbeat_watch_stack(game_handle);
#ifndef WC_RELEASE
    tpk_heartbeat_start(5);
    // The last minute before the quit, for port-kit/tools/profile_report.py.
    tpk_profiler_start(game_handle, 0);
#endif
    tpk_crashlog_watch();
}

// wc_platform.h

uint16_t* wcp_picture(void) {
    // Of three pictures one is always free: a picture that still waits for
    // the panel is replaced by a newer one.
    for (;;) {
        for (int i = 1; i <= 3; i++) {
            const int next = (picture_number + i) % 3;
            if (!tpk_display_picture_busy(pictures[next])) {
                picture_number = next;
                return pictures[next];
            }
        }
        vTaskDelay(1);
    }
}

void wcp_present(const uint16_t* picture) {
    tpk_display_present_async(picture);
    tpk_heartbeat_frame();
    tpk_crashlog_progress();
    if (scripted && wc_script_take_shot()) {
        char name[80];
        snprintf(name, sizeof(name), WC_GAME_DIR "/shot%03d.raw", shots++);
        // Not inside the log call: a release build compiles that out.
        const esp_err_t err = tpk_display_dump_picture(name, picture, WCP_W, WCP_H, WCP_W, false);
        ESP_LOGI(TAG, "script: %s %s", name, esp_err_to_name(err));
        tpk_heartbeat_note("%s %s", name, err == ESP_OK ? "written" : "NOT written");
    }
}

uint32_t wcp_ticks_ms(void) {
    return (uint32_t)(esp_timer_get_time() / 1000);
}

uint64_t wcp_micros(void) {
    return (uint64_t)esp_timer_get_time();
}

uint64_t wcp_cost(void) {
    return wcp_micros();
}

void wcp_delay_ms(uint32_t ms) {
    vTaskDelay(pdMS_TO_TICKS(ms));
}

bool wcp_poll(wcp_event_t* ev) {
    tpk_crashlog_progress();
    if (atomic_exchange(&quit_asked, false)) {
        *ev = (wcp_event_t){WCP_QUIT, 0, 0, 0};
        return true;
    }
    if (scripted) {
        if (wc_script_poll(wcp_ticks_ms(), ev)) {
            return true;
        }
        if (wc_script_ended()) {
            tpk_heartbeat_note("the script's end");
            quit_to_launcher();
        }
    }
    return wc_input_poll(ev);
}

void wcp_pad(wcp_pad_t* out) {
    wc_input_pad(out);
    if (scripted) {
        out->buttons |= wc_script_pad();
        out->connected |= out->buttons != 0;
    }
}

bool wcp_audio_start(wcp_audio_fill_t fill) {
    tpk_audio_set_volume(START_VOLUME);
    return tpk_audio_start(fill) == ESP_OK;
}

void wcp_audio_stop(void) {
    tpk_audio_stop();
}

// The engine's threads and the timer of wc_sdl.c. The game has core 0 for
// itself: the sound is made on core 1, below the task that feeds the codec
// (tpk_audio, priority 10).
void wcp_thread_config(const char* name) {
    const bool        mixer  = strcmp(name, "WC1 mixer") == 0;
    esp_pthread_cfg_t config = esp_pthread_get_default_config();
    config.thread_name       = mixer ? "wc-mixer" : "wc-timer";
    config.stack_size        = mixer ? 8192 : 4096;
    config.prio              = mixer ? 9 : 11;
    config.pin_to_core       = 1;
    config.inherit_cfg       = false;
    esp_pthread_set_cfg(&config);
}

void wcp_log(const char* format, ...) {
    char    line[200];
    va_list args;
    va_start(args, format);
    vsnprintf(line, sizeof(line), format, args);
    va_end(args);
    ESP_LOGI("engine", "%s", line);
    tpk_heartbeat_note("%s", line);
}

const char* wcp_game_dir(void) {
    return WC_GAME_DIR;
}

const char* wcp_save_dir(void) {
    return WC_SAVE_DIR;
}
