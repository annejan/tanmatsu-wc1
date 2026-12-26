// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT

#include "wc_script.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    uint32_t ms;
    char     what[8];
    int      a, b;
} line_t;

static line_t*  lines;
static size_t   count, next;
static bool     shot, ended, click;
static uint32_t pad;
static uint32_t release_key, release_at;
static uint32_t release_button;

bool wc_script_load(const char* path) {
    FILE* f = fopen(path, "r");
    if (f == NULL) {
        return false;
    }
    char   text[160];
    size_t room = 0;
    while (fgets(text, sizeof(text), f) != NULL) {
        line_t   l  = {0};
        unsigned ms = 0;
        if (text[0] == '#' || sscanf(text, "%u %7s %d %d", &ms, l.what, &l.a, &l.b) < 2) {
            continue;
        }
        l.ms = ms;
        if (count == room) {
            room         = room ? room * 2 : 64;
            line_t* more = realloc(lines, room * sizeof(*lines));
            if (more == NULL) {
                break;
            }
            lines = more;
        }
        lines[count++] = l;
    }
    fclose(f);
    return count > 0;
}

bool wc_script_poll(uint32_t now_ms, wcp_event_t* ev) {
    if (release_key != 0 && (int32_t)(now_ms - release_at) >= 0) {
        *ev         = (wcp_event_t){WCP_KEY_UP, release_key, 0, 0};
        release_key = 0;
        return true;
    }
    if (release_button != 0 && (int32_t)(now_ms - release_at) >= 0) {
        *ev = (wcp_event_t){WCP_BUTTON_UP, 1, 0, 0};
        release_button = 0;
        return true;
    }
    if (click) {
        click          = false;
        release_button = 1;
        release_at     = now_ms + 60;
        *ev            = (wcp_event_t){WCP_BUTTON_DOWN, 1, 0, 0};
        return true;
    }
    while (release_key == 0 && release_button == 0 && next < count && lines[next].ms <= now_ms) {
        const line_t* l = &lines[next++];
        if (strcmp(l->what, "key") == 0) {
            *ev         = (wcp_event_t){WCP_KEY_DOWN, (uint32_t)l->a, 0, 0};
            release_key = (uint32_t)l->a;
            release_at  = now_ms + 60;
            return true;
        } else if (strcmp(l->what, "down") == 0) {
            *ev = (wcp_event_t){WCP_KEY_DOWN, (uint32_t)l->a, 0, 0};
            return true;
        } else if (strcmp(l->what, "up") == 0) {
            *ev = (wcp_event_t){WCP_KEY_UP, (uint32_t)l->a, 0, 0};
            return true;
        } else if (strcmp(l->what, "move") == 0) {
            *ev = (wcp_event_t){WCP_MOVE, 0, l->a, l->b};
            return true;
        } else if (strcmp(l->what, "at") == 0 || strcmp(l->what, "click") == 0) {
            *ev   = (wcp_event_t){WCP_AT, 0, l->a, l->b};
            click = l->what[0] == 'c';
            return true;
        } else if (strcmp(l->what, "mdown") == 0) {
            *ev = (wcp_event_t){WCP_BUTTON_DOWN, (uint32_t)l->a, 0, 0};
            return true;
        } else if (strcmp(l->what, "mup") == 0) {
            *ev = (wcp_event_t){WCP_BUTTON_UP, (uint32_t)l->a, 0, 0};
            return true;
        } else if (strcmp(l->what, "quit") == 0) {
            *ev = (wcp_event_t){WCP_QUIT, 0, 0, 0};
            return true;
        } else if (strcmp(l->what, "pad") == 0) {
            pad = (uint32_t)l->a;
        } else if (strcmp(l->what, "shot") == 0) {
            shot = true;
        } else if (strcmp(l->what, "end") == 0) {
            ended = true;
        }
    }
    return false;
}

bool wc_script_take_shot(void) {
    const bool s = shot;
    shot         = false;
    return s;
}

bool wc_script_ended(void) {
    return ended;
}

uint32_t wc_script_pad(void) {
    return pad;
}
