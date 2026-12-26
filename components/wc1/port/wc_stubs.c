// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// What the engine calls of its parts that are not built: the MT-32, OpenGL
// and its text at twice the resolution, screenshots, flight sticks with
// their own profiles, Super Wing Commander, the FM Towns font and the packed
// sound streams of the Kilrathi Saga. Each answers "not there".

#include "wc1.h"
#include "audio/mt32.h"
#include "graphics/hires_hud.h"
#include "graphics/screenshot.h"
#include "graphics/video_internal.h"
#include "input/hotas.h"
#include "platform/hotas_config.h"
#include "swc/swc_cockpit.h"
#include "swc/swc_flight.h"
#include "swc/swc_mission.h"
#include "swc/swc_music.h"
#include "swc/swc_options.h"
#include "swc/swc_raster.h"
#include "swc/swc_save.h"
#include "swc/swc_sound.h"
#include "wc_platform.h"

// Super Wing Commander

int                          nSwcCinemaResult;
const unsigned char          aSwcInitialWeaponAmmo[22][10];
unsigned char                aSwcWeaponAmmo[10][10];
int                          anSwcWeaponNoticeTicks[2];
int                          nSwcSpaceGlareTicks;
int                          bSwcExplosionGlare;
struct CockpitScannerGeometry stSwcCockpitScanner;
char                         szObjectiveStatusMessage[28];

void SdlSetSwcHiResText(int enabled) {
}
int SdlSwcFlightActive(void) {
    return 0;
}
int SdlRunSwcMission(const char* missionPath, int cockpitless, int fullscreen, int credits) {
    return -1;
}
void SdlUpdateSwcFlightCamera(void) {
}
void SdlUpdateSwcFlightMusic(void) {
}
int SdlSwcVisitCinema(int view, int obj, short frames) {
    return 0;
}
int SdlFindSwcMissionData(char* path, unsigned long capacity) {
    return 0;
}
int SdlFindSwcResources(const char* directory, char* path, unsigned long capacity) {
    return 0;
}
int SdlHandleSwcOptionKey(SDL_Window* window, const SDL_KeyboardEvent* key) {
    return 0;
}
int SdlSwcCos(int angle) {
    return 0;
}
int SdlSwcSoundEffect(int sound, int object) {
    return 0;
}
short SdlSwcMessageShowing(void) {
    return 0;
}
void SdlSwcTransmit(short object, short message) {
}
short SdlSwcAutopilotValid(short showReason) {
    return 0;
}
void SdlSwcFlagReached(short objective, short reached) {
}
short SdlSwcComponentMalfunction(char component) {
    return 0;
}
void SdlSwcCockpitDamage(short region) {
}
void SdlDrawSwcCockpitReadout(signed char slot, const char* text) {
}
int SdlReadSwcSaveGame(short slot, struct SaveGameDiskRecord* record) {
    return 0;
}
int SdlWriteSwcSaveGame(short slot, const struct SaveGameDiskRecord* record) {
    return 0;
}
int SdlSaveSwcGame(short slot) {
    return 0;
}

// The MT-32

void SdlSetMt32Roms(const char* directory, const char* machine) {
}
const char* SdlGetMt32RomDirectory(void) {
    return "";
}
const char* SdlGetMt32Machine(void) {
    return "";
}
int SdlDescribeMt32Roms(const char* directory, const char* machine, char* text, size_t textSize) {
    if (textSize > 0) {
        text[0] = '\0';
    }
    return 0;
}
SdlMt32Synth* SdlCreateMt32Synth(unsigned int sampleRate, const unsigned char* timbres, size_t timbreSize) {
    return NULL;
}
void SdlDestroyMt32Synth(SdlMt32Synth* synth) {
}
void SdlMt32MusicEvent(SdlMt32Synth* synth, unsigned int status, unsigned int data1, unsigned int data2) {
}
void SdlMt32Controller(SdlMt32Synth* synth, unsigned int channel, unsigned int controller, unsigned int value) {
}
void SdlMt32RewindSong(SdlMt32Synth* synth) {
}
void SdlMt32StopSong(SdlMt32Synth* synth) {
}
void SdlSetMt32Volumes(SdlMt32Synth* synth, int musicVolume, int effectsVolume) {
}
int SdlStartMt32Effect(SdlMt32Synth* synth, unsigned int soundNumber, int volume, int pan, int id, int priority) {
    return 0;
}
void SdlStopMt32Effects(SdlMt32Synth* synth) {
}
void SdlMixMt32(SdlMt32Synth* synth, short* samples, unsigned int frameCount, int addToOutput,
                void (*stepMusic)(void* context), void* context) {
}

// Text at twice the resolution, OpenGL

void SdlBeginHiResHudFlight(void) {
}
void SdlEndHiResHudFlight(void) {
}
void SdlResetHiResHudFont(void) {
}
void SdlSetHiResHudFonts(int enabled) {
}
int SdlBeginHiResGlyph(const struct Viewport* view, int cursorX, int y, int width, int height,
                       unsigned char character, unsigned char colour, unsigned char background, int centered) {
    return 0;
}
void SdlEndHiResGlyph(void) {
}
void SdlCopyHiResGlyphs(const struct Viewport* source, const struct Viewport* destination) {
}
void SdlNoteHiResFlightPointer(void) {
}
void SdlCopyHiResGlyphRuns(const struct Viewport* source, const struct Viewport* destination, int originX,
                           int originY) {
}

// Screenshots

void SdlRequestScreenshot(void) {
}
int SdlScreenshotMessageChanged(void) {
    return 0;
}

// Flight sticks with a profile (hotas.cpp)

int SdlRefreshHotasDevices(void) {
    return 0;
}
void SdlCloseHotasDevices(void) {
}
SDL_JoystickID SdlHotasInstance(const SdlHotasBinding* binding) {
    return -1;
}
int SdlReadHotasAxis(const SdlHotasBinding* binding, Sint16* value) {
    return 0;
}
int SdlHotasButtonHeld(const SdlHotasBinding* binding) {
    return 0;
}
void SdlLoadSavedHotasProfile(struct SdlHotasProfile* profile) {
}

// geom.c names it in a branch for Super Wing Commander.
const ShortVector aSwcChildOffsets[63];

// The font and character table of the Japanese FM Towns version.
const unsigned char  abTownsFont[8];
const unsigned short awTownsUnicode[256 + 94 * 94] = {0};

// Only the Kilrathi Saga's sound streams are packed.
void ix_lzo1x_decompress(unsigned char* source, unsigned char* destination, unsigned int destinationBytes,
                         unsigned int sourceBytes) {
    memset(destination, 0, destinationBytes);
}
