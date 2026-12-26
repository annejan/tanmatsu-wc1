// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT

#pragma once

#include "wc_platform.h"

void wc_input_start(void);
void wc_input_stop(void);
bool wc_input_poll(wcp_event_t* ev);
void wc_input_pad(wcp_pad_t* out);

// The power button (wc_tanmatsu.c).
void wc_tanmatsu_leave(void);
