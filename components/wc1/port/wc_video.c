// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-only
//
// In the place of the engine's port/graphics/video.c: the game's 320x200
// picture of 8 bit pixels straight to RGB565. The badge's PPA makes it large
// (wc_tanmatsu.c).

#include <stdint.h>
#include <string.h>

#include "wc1.h"
#include "graphics/interpolation.h"
#include "graphics/video.h"
#include "graphics/video_internal.h"
#include "wc_platform.h"

#define REFRESH_US 16667  // of the monitor that the game waits for

static const unsigned char* presented_pixels;
static const unsigned char* presented_palette;
static uint64_t             next_refresh;

// The game counts on a monitor: some loops run at its pace alone.
static void wait_refresh(void) {
    const uint64_t now = wcp_micros();
    if (now >= next_refresh) {
        next_refresh = now + REFRESH_US;
        return;
    }
    wcp_delay_ms((uint32_t)((next_refresh - now + 999) / 1000));
    next_refresh += REFRESH_US;
}

int SdlInitializeVideo(SDL_Window* window) {
    return window != NULL;
}

void SdlShutdownVideo(void) {
    presented_pixels  = NULL;
    presented_palette = NULL;
}

// The palette is blue, green, red and an empty byte for each colour.
int SdlPresentIndexedFrame(const unsigned char* pixels, const unsigned char* palette) {
    if (pixels == NULL || palette == NULL) {
        return 0;
    }
    presented_pixels  = pixels;
    presented_palette = palette;

    uint16_t*      picture = wcp_picture();
    const uint64_t start   = wcp_micros();
    uint32_t       table[256];
    for (int i = 0; i < 256; i++) {
        const unsigned char* c = &palette[i * 4];
        table[i]               = (uint32_t)(c[2] >> 3) << 11 | (uint32_t)(c[1] >> 2) << 5 | (uint32_t)(c[0] >> 3);
    }
    // Two pixels to a word: the picture is in PSRAM.
    uint32_t* out = (uint32_t*)(void*)picture;
    for (int i = 0; i < WCP_W * WCP_H; i += 4) {
        const uint32_t a = table[pixels[i]] | table[pixels[i + 1]] << 16;
        const uint32_t b = table[pixels[i + 2]] | table[pixels[i + 3]] << 16;
        *out++           = a;
        *out++           = b;
    }
    wcp_stats.pictures++;
    wcp_stats.convert_us += (uint32_t)(wcp_micros() - start);
    wcp_present(picture);
    // In flight the game waits for its own clock. With Smooth flight it
    // fills that wait with pictures, as many as the monitor shows.
    if (!SdlSpaceflightInputActive() || SdlFrameInterpolationEnabled()) {
        wait_refresh();
    }
    return 1;
}

int SdlPresentCurrentFrame(const unsigned char* pixels) {
    return presented_palette != NULL && SdlPresentIndexedFrame(pixels, presented_palette);
}

void SdlWaitForVerticalBlank(void) {
    wait_refresh();
}

// The enhanced renderer's hooks: not built.

void SdlBeginSpaceFrame(const struct ScreenViewportGeometry* geometry, int viewportMode, int fullViewportCopy,
                        unsigned char clearColour) {
}

void SdlCompleteSpaceFrame(void) {
}

void SdlCancelSpaceFrame(void) {
    SdlEndJoystickSpaceflight();  // a flight ended
}

int SdlRecordSpaceSprite(const struct Viewport* viewport, float x, float y, struct Shape* shape, short frame,
                         short angle, short scale, short flip) {
    return 0;  // the game then draws it itself
}

void SdlEnableEgaDither(void) {
}

// A damaged display. From video.c of wc1-re, with its own noise so that the
// game's random numbers stay in order.
void SdlDrawViewportStatic(struct Viewport* viewport, int effect, unsigned short colour) {
    static uint32_t seed = 0x57434131;
    if (viewport == NULL || viewport->pixels == NULL) {
        return;
    }
    const unsigned bright = effect >= 3 ? 1 : 2;
    for (short y = viewport->top; y <= viewport->bottom; y++) {
        for (short x = viewport->left; x <= viewport->right; x++) {
            seed ^= seed << 13;
            seed ^= seed >> 17;
            seed ^= seed << 5;
            const uint32_t noise = seed >> 16;
            if ((noise & 3) <= bright) {
                DrawViewportPixel(viewport, x, y, (noise & 4) != 0 ? colour : cBlackColour);
            }
        }
    }
}
