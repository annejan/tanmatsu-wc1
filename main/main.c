// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Wing Commander (wc1-re) for the Tanmatsu: brings up the badge, reports a
// crash of the previous run, finds the game data on the SD card and hands
// over to the game (components/wc1). From tanmatsu-tyrian's main.c.
//
// The order is the port kit's (examples/minimal/main/main.c): the crash
// record first, then the SD log, the build stamp and the report. A run after
// a crash only reports it and goes back to the launcher. A message closes on
// a key press only.

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "bsp/device.h"
#include "bsp/display.h"
#include "bsp/input.h"
#include "bsp/rtc.h"
#include "bsp/storage.h"
#include "esp_app_desc.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "wc_tanmatsu.h"
#include "nvs_flash.h"
#include "pax_fonts.h"
#include "pax_gfx.h"
#include "pax_text.h"
#include "tpk_audio.h"
#include "tpk_crashlog.h"
#include "tpk_heartbeat.h"
#include "tpk_sdlog.h"

static const char TAG[] = "main";

// A picture as large as the panel, turned the way the panel is, with the
// title on it. Only before the game owns the display.
static bool screen_begin(pax_buf_t* fb, size_t* h_res, size_t* v_res) {
    bsp_display_color_format_t format = 0;
    bsp_display_endianness_t   endian = 0;
    if (bsp_display_get_parameters(h_res, v_res, &format, &endian) != ESP_OK) {
        return false;
    }
    pax_buf_init(fb, NULL, *h_res, *v_res, PAX_BUF_16_565RGB);
    pax_buf_reversed(fb, endian == BSP_DISPLAY_ENDIAN_BIG);
    switch (bsp_display_get_default_rotation()) {
        case BSP_DISPLAY_ROTATION_90:
            pax_buf_set_orientation(fb, PAX_O_ROT_CCW);
            break;
        case BSP_DISPLAY_ROTATION_180:
            pax_buf_set_orientation(fb, PAX_O_ROT_HALF);
            break;
        case BSP_DISPLAY_ROTATION_270:
            pax_buf_set_orientation(fb, PAX_O_ROT_CW);
            break;
        default:
            break;
    }
    pax_background(fb, 0xFF000000);
    pax_draw_text(fb, 0xFFD0A040, pax_font_sky_mono, 24, 48, 40, "Wing Commander");
    return true;
}

static void screen_end(pax_buf_t* fb, size_t h_res, size_t v_res, const char* footer) {
    pax_draw_text(fb, 0xFFA0A0A0, pax_font_sky_mono, 16, 48, pax_buf_get_height(fb) - 56, footer);
    bsp_display_blit(0, 0, h_res, v_res, pax_buf_get_pixels(fb));
    bsp_display_wait(UINT32_MAX);
    pax_buf_destroy(fb);
}

static void show_screen(const char* message, const char* footer) {
    pax_buf_t fb    = {0};
    size_t    h_res = 0, v_res = 0;
    if (screen_begin(&fb, &h_res, &v_res)) {
        pax_draw_text(&fb, 0xFFFFFFFF, pax_font_sky_mono, 16, 48, 80, message);
        screen_end(&fb, h_res, v_res, footer);
    }
}

// Shows a message until a key goes down, then returns to the launcher.
static void fatal_message(const char* message) {
    ESP_LOGE(TAG, "%s", message);
    tpk_sdlog_flush();
    show_screen(message, "Press any key to return to the launcher");
    QueueHandle_t queue = NULL;
    if (bsp_input_get_queue(&queue) == ESP_OK) {
        // A key that was down when the game stopped is released about now:
        // that is not an answer. A mouse sends no scancodes.
        vTaskDelay(pdMS_TO_TICKS(500));
        xQueueReset(queue);
        bsp_input_event_t event;
        while (xQueueReceive(queue, &event, portMAX_DELAY) == pdTRUE) {
            if (event.type == INPUT_EVENT_TYPE_SCANCODE &&
                (event.args_scancode.scancode & BSP_INPUT_SCANCODE_RELEASE_MODIFIER) == 0) {
                break;
            }
        }
    }
    tpk_sdlog_stop();
    bsp_device_restart_to_launcher();
}

// The BSP owns the SD card. A card that was busy in the launcher a moment ago
// can need a second try.
static esp_err_t mount_sd_card(void) {
    esp_err_t err = ESP_FAIL;
    for (int attempt = 0; attempt < 3; attempt++) {
        err = bsp_storage_mount(BSP_STORAGE_TYPE_SDCARD, WC_SD_MOUNT);
        if (err == ESP_OK) {
            return ESP_OK;
        }
        ESP_LOGW(TAG, "SD mount attempt %d failed: %s", attempt + 1, esp_err_to_name(err));
        vTaskDelay(pdMS_TO_TICKS(300));
    }
    return err;
}

static bool exists(const char* path) {
    struct stat st;
    return stat(path, &st) == 0;
}

#define DATA_HELP                                                 \
    "Copy the folder GAMEDAT of the DOS version to the folder\n"   \
    WC_FOLDER " on the SD card, with WC.EXE and WINGCMDR.CFG next\n" \
    "to it. The GOG release has them: see the README."

// What is missing, or NULL. FAT does not tell upper case from lower case.
// The engine ends without a picture when one of these is not there.
static const char* missing_file(void) {
    static const char* const names[] = {
        "GAMEDAT/MODULE.000", "GAMEDAT/CAMP.000",   "GAMEDAT/BRIEFING.000", "GAMEDAT/FONTS.FNT",
        "GAMEDAT/TITLE.VGA",  "GAMEDAT/COCKPIT.VGA", "GAMEDAT/INSTALL.DAT",  "GAMEDAT/SAVEGAME.WLD",
    };
    static char path[64];
    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
        snprintf(path, sizeof(path), WC_GAME_DIR "/%s", names[i]);
        if (!exists(path)) {
            return names[i];
        }
    }
    return NULL;
}

// The start menu: which campaign, and two options of the engine. What was
// chosen last is in saves/menu.txt.

static struct {
    int campaign, autosave, smooth;
} choice = {0, 1, 0};

static const struct {
    const char* title;
    const char* file;  // only when this is on the card
    const char* option;
} campaigns[] = {
    {"The Vega Campaign", "GAMEDAT/CAMP.000", "--campaign=wc1"},
    {"The Secret Missions", "GAMEDAT/CAMP.001", "--campaign=sm1"},
    {"The Secret Missions 2: Crusade", "GAMEDAT/CAMP.002", "--campaign=sm2"},
};
#define CAMPAIGNS (int)(sizeof(campaigns) / sizeof(campaigns[0]))

#define MENU_FILE WC_SAVE_DIR "/menu.txt"

static bool have_campaign(int i) {
    char path[64];
    snprintf(path, sizeof(path), WC_GAME_DIR "/%s", campaigns[i].file);
    return exists(path);
}

static void draw_menu(const int* lines, int count, int selected) {
    pax_buf_t fb    = {0};
    size_t    h_res = 0, v_res = 0;
    if (!screen_begin(&fb, &h_res, &v_res)) {
        return;
    }
    for (int i = 0; i < count; i++) {
        char text[64];
        int  y = 110 + 40 * i;
        if (lines[i] < CAMPAIGNS) {
            snprintf(text, sizeof(text), "%s", campaigns[lines[i]].title);
        } else {
            y += 30;
            const bool autosave = lines[i] == CAMPAIGNS;
            snprintf(text, sizeof(text), "%s: %s", autosave ? "Autosave" : "Smooth flight",
                     (autosave ? choice.autosave : choice.smooth) ? "on" : "off");
        }
        pax_draw_text(&fb, i == selected ? 0xFFFFFFFF : 0xFF909090, pax_font_sky_mono, 24, 48, y,
                      i == selected ? ">" : " ");
        pax_draw_text(&fb, i == selected ? 0xFFFFFFFF : 0xFF909090, pax_font_sky_mono, 24, 80, y, text);
    }
    screen_end(&fb, h_res, v_res, "Up and down to choose, Enter to start or change, Esc to leave");
}

// Returns false when the player wants to leave.
static bool start_menu(void) {
    QueueHandle_t queue = NULL;
    if (bsp_input_get_queue(&queue) != ESP_OK) {
        return true;
    }
    int   lines[CAMPAIGNS + 2], count = 0, selected = 0;
    FILE* f = fopen(MENU_FILE, "r");
    if (f != NULL) {
        if (fscanf(f, "%d %d %d", &choice.campaign, &choice.autosave, &choice.smooth) != 3) {
            ESP_LOGW(TAG, "%s is damaged", MENU_FILE);
        }
        fclose(f);
    }
    for (int i = 0; i < CAMPAIGNS; i++) {
        if (have_campaign(i)) {
            selected       = i == choice.campaign ? count : selected;
            lines[count++] = i;
        }
    }
    lines[count++] = CAMPAIGNS;
    lines[count++] = CAMPAIGNS + 1;

    draw_menu(lines, count, selected);
    // The key that started the app in the launcher is not an answer.
    vTaskDelay(pdMS_TO_TICKS(300));
    xQueueReset(queue);
    for (;;) {
        bsp_input_event_t event;
        if (xQueueReceive(queue, &event, portMAX_DELAY) != pdTRUE) {
            continue;
        }
        if (event.type == INPUT_EVENT_TYPE_ACTION && event.args_action.type == BSP_INPUT_ACTION_TYPE_POWER_BUTTON &&
            event.args_action.state) {
            return false;
        }
        // One key is several events. Only the navigation events count here.
        if (event.type != INPUT_EVENT_TYPE_NAVIGATION || !event.args_navigation.state) {
            continue;
        }
        const int line = lines[selected];
        switch (event.args_navigation.key) {
            case BSP_INPUT_NAVIGATION_KEY_UP:
                selected = (selected + count - 1) % count;
                break;
            case BSP_INPUT_NAVIGATION_KEY_DOWN:
                selected = (selected + 1) % count;
                break;
            case BSP_INPUT_NAVIGATION_KEY_ESC:
                return false;
            case BSP_INPUT_NAVIGATION_KEY_LEFT:
            case BSP_INPUT_NAVIGATION_KEY_RIGHT:
            case BSP_INPUT_NAVIGATION_KEY_RETURN:
            case BSP_INPUT_NAVIGATION_KEY_SPACE_L:
            case BSP_INPUT_NAVIGATION_KEY_SPACE_M:
            case BSP_INPUT_NAVIGATION_KEY_SPACE_R:
                if (line == CAMPAIGNS) {
                    choice.autosave = !choice.autosave;
                } else if (line > CAMPAIGNS) {
                    choice.smooth = !choice.smooth;
                } else if (event.args_navigation.key != BSP_INPUT_NAVIGATION_KEY_LEFT &&
                           event.args_navigation.key != BSP_INPUT_NAVIGATION_KEY_RIGHT) {
                    choice.campaign = line;
                    f               = fopen(MENU_FILE, "w");
                    if (f != NULL) {
                        fprintf(f, "%d %d %d\n", choice.campaign, choice.autosave, choice.smooth);
                        fclose(f);
                    }
                    return true;
                }
                break;
            default:
                continue;
        }
        draw_menu(lines, count, selected);
    }
}

void app_main(void) {
    const bool crashed = tpk_crashlog_pending();

    // Never erase NVS here: the launcher's settings (WiFi) live in it.
    nvs_flash_init();

    const bsp_configuration_t bsp_configuration = {
        .display =
            {
                .requested_color_format = BSP_DISPLAY_COLOR_FORMAT_16_565RGB,
                .num_fbs                = 2,  // the PPA draws into one while the other is on screen
            },
    };
    esp_err_t res = bsp_device_initialize(&bsp_configuration);
    if (res != ESP_OK) {
        ESP_LOGE(TAG, "Failed to initialize the BSP: %s", esp_err_to_name(res));
        bsp_device_restart_to_launcher();
        return;
    }

    if (mount_sd_card() != ESP_OK) {
        if (crashed) {
            bsp_device_restart_to_launcher();
        }
        fatal_message("No SD card found.\n\n" DATA_HELP);
        return;
    }

    mkdir(WC_GAME_DIR, 0777);
    mkdir(WC_SAVE_DIR, 0777);
#ifndef WC_RELEASE
    // No serial console on the Tanmatsu: the log goes to the card.
    tpk_sdlog_start(WC_GAME_DIR "/log.txt", WC_GAME_DIR "/log.old.txt");
#endif
    esp_log_level_set("BADGE_HID_HOST", ESP_LOG_WARN);

    // The build stamp changes at every link: it names the build of this log.
    const esp_app_desc_t* app = esp_app_get_description();
    char                  elf[17];
    esp_app_get_elf_sha256(elf, sizeof(elf));
    ESP_LOGI(TAG, "Wing Commander for Tanmatsu %s, ELF %s", app->version, elf);

    // A crash early in start-up must not take its own report with it.
    tpk_crashlog_report();
    tpk_crashlog_report_stall();
    tpk_sdlog_flush();
    if (crashed) {
        // For a test with nobody there: does nothing without a record.
        tpk_heartbeat_note_crash(WC_RECORD);
        // This run only reports the crash of the previous one.
        tpk_sdlog_stop();
        bsp_device_restart_to_launcher();
        return;
    }

    const char* missing = missing_file();
    if (missing != NULL) {
        char text[400];
        snprintf(text, sizeof(text), "Game data not found: %s\n\n%s", missing, DATA_HELP);
        fatal_message(text);
        return;
    }

    // A test with nobody there has its options in args.txt.
    if (!exists(WC_GAME_DIR "/script.txt")) {
        if (!start_menu()) {
            tpk_sdlog_stop();
            bsp_device_restart_to_launcher();
            return;
        }
        wc_tanmatsu_option(campaigns[choice.campaign].option);
        wc_tanmatsu_option(choice.autosave ? "--autosave" : "--no-autosave");
        if (choice.smooth) {
            wc_tanmatsu_option("--interpolate");
        }
    }

    // The game seeds its random numbers from the clock.
    bsp_rtc_update_time();

    show_screen("Loading...", "Power button: leave the game");
    tpk_sdlog_flush();
    // The volume that the player set in the launcher: the game saves none of
    // its own. Here and not in the game's task, because it reads the flash
    // chip, which a task with its stack in PSRAM must not do.
    tpk_audio_set_volume(tpk_audio_launcher_volume());
    wc_tanmatsu_start(fatal_message);
}
