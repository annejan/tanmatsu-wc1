// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT

#pragma once

#define WC_SD_MOUNT "/sd"
#define WC_FOLDER   "/wc1"                  // as the player sees it on the card
#define WC_GAME_DIR WC_SD_MOUNT WC_FOLDER  // GAMEDAT, WC.EXE, the log
#define WC_SAVE_DIR WC_GAME_DIR "/saves"   // saved games and settings
#define WC_RECORD   WC_GAME_DIR "/test-record.txt"

// Shows a text until a key goes down, then starts the launcher.
typedef void (*wc_fatal_fn)(const char* text);

// Gives the engine one of its command line options (a constant string).
// Before the start.
void wc_tanmatsu_option(const char* option);

// Starts the game on a task of its own and returns.
void wc_tanmatsu_start(wc_fatal_fn fatal);
