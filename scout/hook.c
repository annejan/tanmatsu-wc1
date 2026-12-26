/* Scout harness, linked into the unmodified SDL2 port with -Wl,--wrap.
 * Counts user instructions of the main thread per flight phase and per
 * presented picture, writes pictures as PPM, sends keys from a script,
 * counts the heap, and makes the game's busy waits sleep.
 *
 *   SCOUT_KEYS   "ms:key[:holdms],..."  key is an SDL key name; mouse is
 *                "ms:@x/y" (move, in 320x200) or "ms:!" (click)
 *   SCOUT_SHOTS  "ms,ms,..."   write shot_<ms>.ppm into SCOUT_OUT
 *   SCOUT_SEC    stop after this many seconds
 *   SCOUT_OUT    folder for flight.csv, present.csv, audio.csv, pictures */
#define _GNU_SOURCE
#include "wc1.h"
#include "graphics/video_internal.h"
#include <linux/perf_event.h>
#include <malloc.h>
#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

static __thread int perfFd = -2;
static uint64_t Instr(void)
{
    uint64_t n = 0;
    if (perfFd == -2) {
        struct perf_event_attr a;
        memset(&a, 0, sizeof a);
        a.type = PERF_TYPE_HARDWARE; a.size = sizeof a;
        a.config = PERF_COUNT_HW_INSTRUCTIONS;
        a.exclude_kernel = 1; a.exclude_hv = 1;
        perfFd = (int)syscall(SYS_perf_event_open, &a, 0, -1, -1, 0);
        if (perfFd < 0) perror("perf_event_open");
    }
    if (perfFd >= 0 && read(perfFd, &n, sizeof n) != sizeof n) n = 0;
    return n;
}

static FILE *Out(const char *name)
{
    char p[4096];
    const char *d = getenv("SCOUT_OUT");
    snprintf(p, sizeof p, "%s/%s", d ? d : ".", name);
    return fopen(p, "w");
}
static uint32_t Now(void)
{
    static struct timespec s;
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    if (!s.tv_sec) s = t;
    return (uint32_t)((t.tv_sec - s.tv_sec) * 1000 + (t.tv_nsec - s.tv_nsec) / 1000000);
}

/* ---- heap: bytes asked for, everything linked in ---- */
static long heapNow, heapPeak, heapWindow;
static void Add(long n)
{
    long v = __atomic_add_fetch(&heapNow, n, __ATOMIC_RELAXED);
    if (v > heapPeak) heapPeak = v;
    if (v > heapWindow) heapWindow = v;
}
void *__real_malloc(size_t); void *__real_calloc(size_t, size_t);
void *__real_realloc(void *, size_t); void __real_free(void *);
void *__wrap_malloc(size_t n) { void *p = __real_malloc(n); if (p) Add(malloc_usable_size(p)); return p; }
void *__wrap_calloc(size_t a, size_t b) { void *p = __real_calloc(a, b); if (p) Add(malloc_usable_size(p)); return p; }
void *__wrap_realloc(void *o, size_t n)
{
    long before = o ? (long)malloc_usable_size(o) : 0;
    void *p = __real_realloc(o, n);
    if (p) Add((long)malloc_usable_size(p) - before);
    return p;
}
void __wrap_free(void *p) { if (p) Add(-(long)malloc_usable_size(p)); __real_free(p); }

/* ---- waits: sleep, as a port has to ---- */
int __real_IsFrameTickElapsed(void);
int __wrap_IsFrameTickElapsed(void)
{
    int r = __real_IsFrameTickElapsed();
    if (!r) usleep(1000);
    return r;
}
void __wrap_WaitForFrameTick(void) { while (bFrameTickPendingFlag) usleep(1000); }
void __stdcall __wrap_SetFrameTimerAndWait(short period)
{
    SetFrameTimerPeriod(period);
    __wrap_WaitForFrameTick();
}

/* ---- flight phases: the game's own counter calls, in their order ---- */
static FILE *flightCsv, *presentCsv, *audioCsv;
static uint64_t phase[6];
void __real_ReadPerformanceCounter(LARGE_INTEGER *);
void __wrap_ReadPerformanceCounter(LARGE_INTEGER *p)
{
    static int frame;
    uint64_t n = Instr();
    /* RunSpaceFlight's six calls, known by their return address. */
    static void *site[6];
    void *from = __builtin_return_address(0);
    int i = 0;
    __real_ReadPerformanceCounter(p);
    while (i < 6 && site[i] && site[i] != from) i++;
    if (i == 6) return;
    site[i] = from;
    bKeyEventQueueEnabled = 1; /* as GameFlow sets it; the "l" start does not */
    phase[i] = n;
    if (i == 5) {
        int k, ships = 0, objects = 0;
        for (k = 0; k < SPACE_OBJECT_COUNT; k++) {
            objects += aeObjectClass[k] != OBJECT_CLASS_NULL;
            ships += aeObjectClass[k] >= OBJECT_CLASS_SHIP;
        }
        if (!flightCsv) {
            flightCsv = Out("flight.csv");
            fprintf(flightCsv, "frame,ms,input,sim,render,cockpit,present,view,cockpitless,ships,objects,heap\n");
        }
        fprintf(flightCsv, "%d,%u,%llu,%llu,%llu,%llu,%llu,%d,%d,%d,%d,%ld\n", frame++, Now(),
                (unsigned long long)(phase[1] - phase[0]), (unsigned long long)(phase[2] - phase[1]),
                (unsigned long long)(phase[3] - phase[2]), (unsigned long long)(phase[4] - phase[3]),
                (unsigned long long)(phase[5] - phase[4]), cScreenViewMode, bCockpitlessView,
                ships, objects, heapNow);
    }
}

/* ---- pictures ---- */
static uint32_t shots[256];
static int shotCount, shotNext;
int __wrap_SdlPresentIndexedFrame(const unsigned char *px, const unsigned char *pal)
{
    static uint64_t last;
    static int n;
    uint64_t now = Instr();
    uint32_t ms = Now();
    if (!presentCsv) {
        presentCsv = Out("present.csv");
        fprintf(presentCsv, "n,ms,instr,heap,peak_since_last\n");
    }
    fprintf(presentCsv, "%d,%u,%llu,%ld,%ld\n", n++, ms, (unsigned long long)(now - last), heapNow, heapWindow);
    heapWindow = heapNow;
    if (px && shotNext < shotCount && ms >= shots[shotNext]) {
        char name[64];
        FILE *f;
        int i;
        snprintf(name, sizeof name, "shot_%06u.ppm", shots[shotNext]);
        while (shotNext < shotCount && ms >= shots[shotNext]) shotNext++;
        f = Out(name);
        fprintf(f, "P6 320 200 255\n");
        for (i = 0; i < 64000; i++) {
            fputc(pal[px[i] * 4 + 2], f); fputc(pal[px[i] * 4 + 1], f); fputc(pal[px[i] * 4], f);
        }
        fclose(f);
    }
    last = Instr();
    return 1;
}

/* ---- sound: instructions per block on the mixing thread ---- */
static SdlAudioMixer realMixer;
int __real_SdlStartAudio(SdlAudioMixer, CRITICAL_SECTION *, unsigned int *, int);
static void CountMixer(void *stream, unsigned int bytes)
{
    static uint64_t sum; static unsigned frames, blocks; static uint64_t worst;
    uint64_t a = Instr(), d;
    realMixer(stream, bytes);
    d = Instr() - a;
    sum += d; frames += bytes / 4; blocks++;
    if (d * 256 / (bytes / 4) > worst) worst = d * 256 / (bytes / 4);
    if (frames >= 22050) {
        if (!audioCsv) { audioCsv = Out("audio.csv"); fprintf(audioCsv, "ms,instr_per_s,worst_256\n"); }
        fprintf(audioCsv, "%u,%llu,%llu\n", Now(), (unsigned long long)(sum * 22050 / frames), (unsigned long long)worst);
        fflush(audioCsv);
        sum = 0; frames = blocks = 0; worst = 0;
    }
    if (getenv("SCOUT_PCM")) {
        static FILE *f; if (!f) f = Out("audio.pcm");
        fwrite(stream, 1, bytes, f);
    }
}
int __wrap_SdlStartAudio(SdlAudioMixer m, CRITICAL_SECTION *c, unsigned int *t, int ahead)
{
    realMixer = m;
    return __real_SdlStartAudio(CountMixer, c, t, ahead);
}

/* ---- script ---- */
/* SDL's own entry points (static SDL2), so that SDL_GetKeyboardState and
 * SDL_GetMouseState follow the script too. */
extern int SDL_SendKeyboardKey(Uint8 state, SDL_Scancode scancode);
extern int SDL_SendMouseMotion(SDL_Window *, Uint32 id, int relative, int x, int y);
extern int SDL_SendMouseButton(SDL_Window *, Uint32 id, Uint8 state, Uint8 button);
static void Key(const char *name, int down)
{
    SDL_SendKeyboardKey(down ? SDL_PRESSED : SDL_RELEASED, SDL_GetScancodeFromName(name));
}
static void Click(int x, int y, int button)
{
    int wx = 0, wy = 0;
    SDL_Window *w = SDL_GetWindowFromID(1);
    if (!w) return;
    SdlMapLogicalToWindow(w, x, y, &wx, &wy);
    SDL_SendMouseMotion(w, 0, 0, wx, wy);
    if (button) SDL_SendMouseButton(w, 0, button > 0 ? SDL_PRESSED : SDL_RELEASED, SDL_BUTTON_LEFT);
}
static void Finish(void)
{
    if (flightCsv) fflush(flightCsv);
    if (presentCsv) fflush(presentCsv);
    fprintf(stderr, "SCOUT heap now %ld peak %ld\n", heapNow, heapPeak);
}
static void *Script(void *unused)
{
    char *keys = getenv("SCOUT_KEYS") ? strdup(getenv("SCOUT_KEYS")) : NULL, *save, *t;
    const char *sec = getenv("SCOUT_SEC");
    uint32_t end = (sec ? atoi(sec) : 30) * 1000;
    int x = 160, y = 100;
    (void)unused;
    for (t = keys ? strtok_r(keys, ",", &save) : NULL; t; t = strtok_r(NULL, ",", &save)) {
        char *name = strchr(t, ':'), *hold;
        uint32_t at = atoi(t);
        if (!name) continue;
        *name++ = 0;
        while (Now() < at) usleep(2000);
        if (at >= end) break;
        if (*name == '@') { sscanf(name, "@%d/%d", &x, &y); Click(x, y, 0); continue; }
        if (*name == '!') { Click(x, y, 1); usleep(120000); Click(x, y, -1); continue; }
        hold = strchr(name, ':');
        if (hold) *hold++ = 0;
        Key(name, 1);
        usleep((hold ? atoi(hold) : 80) * 1000);
        Key(name, 0);
    }
    while (Now() < end) usleep(5000);
    Finish();
    _exit(0);
}
__attribute__((constructor)) static void Start(void)
{
    pthread_t t;
    char *s = getenv("SCOUT_SHOTS") ? strdup(getenv("SCOUT_SHOTS")) : NULL, *p;
    Now();
    for (p = s ? strtok(s, ",") : NULL; p && shotCount < 256; p = strtok(NULL, ",")) shots[shotCount++] = atoi(p);
    pthread_create(&t, NULL, Script, NULL);
}
