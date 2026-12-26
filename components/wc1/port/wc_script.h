// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// Input from a file, for a run with nobody at the keys: on a PC (host/) and
// on the badge (/sd/wc1/script.txt, in every build). From tanmatsu-tyrian.
//
// A line is "<milliseconds since the start> <what>":
//   key <SDL scancode>   down, and up 60 ms later (41 Esc, 40 Enter, 44 space,
//                        79 right, 80 left, 81 down, 82 up)
//   down <SDL scancode>  a key goes down and stays down
//   up <SDL scancode>
//   move <dx> <dy>       the mouse, in its own counts
//   at <x> <y>           the pointer to this place of the 320x200 screen
//   mdown <button>       1 left, 2 middle, 3 right
//   mup <button>
//   pad <buttons>        the gamepad's buttons (WCP_PAD_*), until the next line
//   click <x> <y>        the pointer there, and the left button for 60 ms
//   shot                 keep the next picture
//   quit                 as the power button
//   end                  stop the program
// Lines that start with # are comments. The times must not go back.

#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "wc_platform.h"

// False when there is no such file or it has no lines.
bool wc_script_load(const char* path);
// The next event that is due. "shot", "end" and "pad" are kept for the calls
// below.
bool     wc_script_poll(uint32_t now_ms, wcp_event_t* ev);
bool     wc_script_take_shot(void);
bool     wc_script_ended(void);
uint32_t wc_script_pad(void);
