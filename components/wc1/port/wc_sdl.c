// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The part of SDL 2 that touches the machine, as far as the engine calls it,
// on wc_platform.h and POSIX threads. The rest is SDL's own code
// (sources.cmake).
//
// The keyboard and the mouse become one pointer here: outside a flight the
// arrow keys move the pointer, slow at first and then faster, and in a
// flight they are the arrow keys.

#include <errno.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "SDL.h"
#include "wc_platform.h"

// Errors

static char error_text[160];

int SDL_SetError(const char* format, ...) {
    va_list args;
    va_start(args, format);
    vsnprintf(error_text, sizeof(error_text), format, args);
    va_end(args);
    return -1;
}

const char* SDL_GetError(void) {
    return error_text;
}

void SDL_ClearError(void) {
    error_text[0] = '\0';
}

int SDL_Error(SDL_errorcode code) {
    return SDL_SetError(code == SDL_ENOMEM ? "Out of memory" : "SDL error %d", (int)code);
}

void SDL_LogWarn(int category, const char* format, ...) {
    (void)category, (void)format;
}

// General

int SDL_Init(Uint32 flags) {
    (void)flags;
    return 0;
}

int SDL_InitSubSystem(Uint32 flags) {
    (void)flags;
    return 0;
}

void SDL_QuitSubSystem(Uint32 flags) {
    (void)flags;
}

void SDL_Quit(void) {
}

void SDL_SetMainReady(void) {
}

Uint32 SDL_GetTicks(void) {
    return wcp_ticks_ms();
}

Uint64 SDL_GetTicks64(void) {
    return wcp_micros() / 1000;
}

Uint64 SDL_GetPerformanceCounter(void) {
    return wcp_micros();
}

Uint64 SDL_GetPerformanceFrequency(void) {
    return 1000000;
}

void SDL_Delay(Uint32 ms) {
    wcp_delay_ms(ms);
}

char* SDL_GetBasePath(void) {
    char path[128];
    snprintf(path, sizeof(path), "%s/", wcp_game_dir());
    return SDL_strdup(path);
}

char* SDL_GetPrefPath(const char* org, const char* app) {
    char path[128];
    (void)org, (void)app;
    snprintf(path, sizeof(path), "%s/", wcp_save_dir());
    return SDL_strdup(path);
}

int SDL_ShowSimpleMessageBox(Uint32 flags, const char* title, const char* message, SDL_Window* window) {
    (void)flags, (void)window;
    wcp_log("%s: %s", title, message);
    return 0;
}

int SDL_ShowMessageBox(const SDL_MessageBoxData* data, int* button) {
    wcp_log("%s: %s", data->title, data->message);
    if (button != NULL) {
        *button = -1;
        for (int i = 0; i < data->numbuttons; i++) {
            if (data->buttons[i].flags & SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT) {
                *button = data->buttons[i].buttonid;
            }
        }
    }
    return 0;
}

// Threads, locks and timers

struct SDL_mutex {
    pthread_mutex_t m;
};
struct SDL_cond {
    pthread_cond_t c;
};
struct SDL_semaphore {
    pthread_mutex_t m;
    pthread_cond_t  c;
    Uint32          value;
};
struct SDL_Thread {
    pthread_t          thread;
    SDL_ThreadFunction function;
    void*              data;
    int                result;
};

// ESP-IDF's pthread_cond_timedwait measures against the wall clock, whatever
// pthread_condattr_setclock was told. With another clock each wait ends at
// once, and the timer's thread takes core 1 for itself. main.c sets the wall
// clock before the game starts.
#ifdef ESP_PLATFORM
#define WAIT_CLOCK CLOCK_REALTIME
#else
#define WAIT_CLOCK CLOCK_MONOTONIC
#endif

static void init_cond(pthread_cond_t* cond) {
    pthread_condattr_t attr;
    pthread_condattr_init(&attr);
    pthread_condattr_setclock(&attr, WAIT_CLOCK);
    pthread_cond_init(cond, &attr);
    pthread_condattr_destroy(&attr);
}

static int wait_for(pthread_cond_t* cond, pthread_mutex_t* mutex, Uint32 ms) {
    struct timespec t;
    clock_gettime(WAIT_CLOCK, &t);
    t.tv_sec += ms / 1000;
    t.tv_nsec += (long)(ms % 1000) * 1000000;
    if (t.tv_nsec >= 1000000000) {
        t.tv_nsec -= 1000000000;
        t.tv_sec++;
    }
    return pthread_cond_timedwait(cond, mutex, &t);
}

SDL_mutex* SDL_CreateMutex(void) {
    SDL_mutex*          mutex = SDL_calloc(1, sizeof(*mutex));
    pthread_mutexattr_t attr;
    if (mutex != NULL) {
        pthread_mutexattr_init(&attr);
        pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_RECURSIVE);
        pthread_mutex_init(&mutex->m, &attr);
        pthread_mutexattr_destroy(&attr);
    }
    return mutex;
}

void SDL_DestroyMutex(SDL_mutex* mutex) {
    if (mutex != NULL) {
        pthread_mutex_destroy(&mutex->m);
        SDL_free(mutex);
    }
}

int SDL_LockMutex(SDL_mutex* mutex) {
    return mutex != NULL ? pthread_mutex_lock(&mutex->m) : 0;
}

int SDL_UnlockMutex(SDL_mutex* mutex) {
    return mutex != NULL ? pthread_mutex_unlock(&mutex->m) : 0;
}

SDL_cond* SDL_CreateCond(void) {
    SDL_cond* cond = SDL_calloc(1, sizeof(*cond));
    if (cond != NULL) {
        init_cond(&cond->c);
    }
    return cond;
}

void SDL_DestroyCond(SDL_cond* cond) {
    if (cond != NULL) {
        pthread_cond_destroy(&cond->c);
        SDL_free(cond);
    }
}

int SDL_CondSignal(SDL_cond* cond) {
    return pthread_cond_signal(&cond->c);
}

int SDL_CondBroadcast(SDL_cond* cond) {
    return pthread_cond_broadcast(&cond->c);
}

int SDL_CondWait(SDL_cond* cond, SDL_mutex* mutex) {
    return pthread_cond_wait(&cond->c, &mutex->m);
}

int SDL_CondWaitTimeout(SDL_cond* cond, SDL_mutex* mutex, Uint32 ms) {
    const int result = wait_for(&cond->c, &mutex->m, ms);
    return result == ETIMEDOUT ? SDL_MUTEX_TIMEDOUT : result;
}

SDL_sem* SDL_CreateSemaphore(Uint32 value) {
    SDL_sem* sem = SDL_calloc(1, sizeof(*sem));
    if (sem != NULL) {
        pthread_mutex_init(&sem->m, NULL);
        init_cond(&sem->c);
        sem->value = value;
    }
    return sem;
}

void SDL_DestroySemaphore(SDL_sem* sem) {
    if (sem != NULL) {
        pthread_cond_destroy(&sem->c);
        pthread_mutex_destroy(&sem->m);
        SDL_free(sem);
    }
}

int SDL_SemWait(SDL_sem* sem) {
    pthread_mutex_lock(&sem->m);
    while (sem->value == 0) {
        pthread_cond_wait(&sem->c, &sem->m);
    }
    sem->value--;
    pthread_mutex_unlock(&sem->m);
    return 0;
}

int SDL_SemTryWait(SDL_sem* sem) {
    int result = SDL_MUTEX_TIMEDOUT;
    pthread_mutex_lock(&sem->m);
    if (sem->value > 0) {
        sem->value--;
        result = 0;
    } else {
        wcp_stats.late_blocks++;  // only the sound output asks like this
    }
    pthread_mutex_unlock(&sem->m);
    return result;
}

int SDL_SemPost(SDL_sem* sem) {
    pthread_mutex_lock(&sem->m);
    sem->value++;
    pthread_cond_signal(&sem->c);
    pthread_mutex_unlock(&sem->m);
    return 0;
}

static void* thread_main(void* arg) {
    SDL_Thread* thread = arg;
    thread->result     = thread->function(thread->data);
    return NULL;
}

SDL_Thread* SDL_CreateThread(SDL_ThreadFunction function, const char* name, void* data) {
    SDL_Thread* thread = SDL_calloc(1, sizeof(*thread));
    if (thread == NULL) {
        return NULL;
    }
    thread->function = function;
    thread->data     = data;
    wcp_thread_config(name);
    if (pthread_create(&thread->thread, NULL, thread_main, thread) != 0) {
        wcp_log("no memory for the thread %s", name);
        SDL_free(thread);
        return NULL;
    }
    return thread;
}

void SDL_WaitThread(SDL_Thread* thread, int* status) {
    if (thread != NULL) {
        pthread_join(thread->thread, NULL);
        if (status != NULL) {
            *status = thread->result;
        }
        SDL_free(thread);
    }
}

SDL_threadID SDL_GetThreadID(SDL_Thread* thread) {
    return (SDL_threadID)(uintptr_t)thread;
}

int SDL_SetThreadPriority(SDL_ThreadPriority priority) {
    (void)priority;  // wcp_thread_config() did it
    return 0;
}

// The game has one timer, for its frames.
#define TIMERS 4
typedef struct {
    SDL_TimerCallback callback;
    void*             data;
    Uint32            interval, due;
    SDL_TimerID       id;
} sdl_timer_t;

static sdl_timer_t     timers[TIMERS];
static pthread_mutex_t timer_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t  timer_cond;
static SDL_Thread*     timer_thread;

static int timer_main(void* arg) {
    (void)arg;
    pthread_mutex_lock(&timer_mutex);
    for (;;) {
        Uint32 wait = 1000;
        for (int i = 0; i < TIMERS; i++) {
            sdl_timer_t* t = &timers[i];
            if (t->id == 0) {
                continue;
            }
            Sint32 left = (Sint32)(t->due - SDL_GetTicks());
            if (left <= 0) {
                const sdl_timer_t now = *t;
                pthread_mutex_unlock(&timer_mutex);
                const Uint32 next = now.callback(now.interval, now.data);
                pthread_mutex_lock(&timer_mutex);
                if (t->id != now.id) {
                    wait = 0;  // removed, or another one in its place
                    continue;
                }
                if (next == 0) {
                    t->id = 0;
                    continue;
                }
                t->interval = next;
                t->due += next;
                left = (Sint32)(t->due - SDL_GetTicks());
                if (left < -200) {
                    t->due = SDL_GetTicks();
                }
                left = left < 0 ? 0 : left;
            }
            wait = SDL_min(wait, (Uint32)left);
        }
        if (wait > 0) {
            wait_for(&timer_cond, &timer_mutex, wait);
        }
    }
    return 0;
}

SDL_TimerID SDL_AddTimer(Uint32 interval, SDL_TimerCallback callback, void* data) {
    static SDL_TimerID last;
    SDL_TimerID        id = 0;
    if (timer_thread == NULL) {
        init_cond(&timer_cond);
        timer_thread = SDL_CreateThread(timer_main, "wc-timer", NULL);
        if (timer_thread == NULL) {
            return 0;
        }
    }
    pthread_mutex_lock(&timer_mutex);
    for (int i = 0; i < TIMERS && id == 0; i++) {
        if (timers[i].id == 0) {
            id        = ++last;
            timers[i] = (sdl_timer_t){callback, data, interval, SDL_GetTicks() + interval, id};
        }
    }
    pthread_cond_signal(&timer_cond);
    pthread_mutex_unlock(&timer_mutex);
    return id;
}

SDL_bool SDL_RemoveTimer(SDL_TimerID id) {
    SDL_bool found = SDL_FALSE;
    pthread_mutex_lock(&timer_mutex);
    for (int i = 0; i < TIMERS; i++) {
        if (id != 0 && timers[i].id == id) {
            timers[i].id = 0;
            found        = SDL_TRUE;
        }
    }
    pthread_mutex_unlock(&timer_mutex);
    return found;
}

// Sound: one device at 22050 Hz, heard at 44100 Hz. Between two samples goes
// their mean.

static SDL_AudioCallback audio_callback;
static void*             audio_data;
static pthread_mutex_t   audio_mutex;

static void audio_fill(int16_t* out, int frames) {
    static int16_t last[2];
    int16_t        half[256 * 2];
    while (frames > 0) {
        const int n = SDL_min(frames / 2, 256);
        if (n == 0) {
            memset(out, 0, (size_t)frames * 4);
            return;
        }
        pthread_mutex_lock(&audio_mutex);
        if (audio_callback != NULL) {
            audio_callback(audio_data, (Uint8*)half, n * 4);
        } else {
            memset(half, 0, sizeof(half));
        }
        pthread_mutex_unlock(&audio_mutex);
        for (int i = 0; i < n; i++) {
            const int l = half[i * 2], r = half[i * 2 + 1];
            out[0]  = (int16_t)((last[0] + l) >> 1);
            out[1]  = (int16_t)((last[1] + r) >> 1);
            out[2]  = (int16_t)l;
            out[3]  = (int16_t)r;
            last[0] = (int16_t)l;
            last[1] = (int16_t)r;
            out += 4;
        }
        frames -= n * 2;
    }
}

SDL_AudioDeviceID SDL_OpenAudioDevice(const char* name, int capture, const SDL_AudioSpec* want, SDL_AudioSpec* got,
                                      int changes) {
    static bool         ready;
    pthread_mutexattr_t attr;
    (void)name, (void)changes;
    if (capture || want->freq != WCP_AUDIO_RATE / 2 || want->format != AUDIO_S16SYS || want->channels != 2) {
        SDL_SetError("no such sound format");
        return 0;
    }
    if (got != NULL) {
        *got = *want;
    }
    if (!ready) {
        pthread_mutexattr_init(&attr);
        pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_RECURSIVE);
        pthread_mutex_init(&audio_mutex, &attr);
        pthread_mutexattr_destroy(&attr);
        ready = true;
    }
    audio_data     = want->userdata;
    audio_callback = want->callback;
    if (!wcp_audio_start(audio_fill)) {
        SDL_SetError("no sound output");
        return 0;
    }
    return 2;
}

void SDL_CloseAudioDevice(SDL_AudioDeviceID device) {
    if (device != 0) {
        SDL_LockAudioDevice(device);
        audio_callback = NULL;
        SDL_UnlockAudioDevice(device);
        wcp_audio_stop();
    }
}

void SDL_PauseAudioDevice(SDL_AudioDeviceID device, int pause) {
    (void)device, (void)pause;
}

void SDL_LockAudioDevice(SDL_AudioDeviceID device) {
    (void)device;
    pthread_mutex_lock(&audio_mutex);
}

void SDL_UnlockAudioDevice(SDL_AudioDeviceID device) {
    (void)device;
    pthread_mutex_unlock(&audio_mutex);
}

// Recorded speech from other versions of the game: not supported.

SDL_AudioSpec* SDL_LoadWAV_RW(SDL_RWops* file, int close, SDL_AudioSpec* spec, Uint8** data, Uint32* length) {
    (void)spec, (void)data, (void)length;
    if (close && file != NULL) {
        SDL_RWclose(file);
    }
    return NULL;
}

void SDL_FreeWAV(Uint8* data) {
    SDL_free(data);
}

int SDL_BuildAudioCVT(SDL_AudioCVT* cvt, SDL_AudioFormat from, Uint8 from_channels, int from_rate, SDL_AudioFormat to,
                      Uint8 to_channels, int to_rate) {
    (void)cvt, (void)from, (void)from_channels, (void)from_rate, (void)to, (void)to_channels, (void)to_rate;
    return -1;
}

int SDL_ConvertAudio(SDL_AudioCVT* cvt) {
    (void)cvt;
    return -1;
}

void SDL_MixAudioFormat(Uint8* to, const Uint8* from, SDL_AudioFormat format, Uint32 length, int volume) {
    (void)to, (void)from, (void)format, (void)length, (void)volume;
}

// The window. It has 4 x 4.8 of its pixels for one of the game's: the
// engine turns places in it into places on its own screen.

#define WINDOW_W 1280
#define WINDOW_H 960

struct SDL_Window {
    int grabbed;
};
static SDL_Window the_window;
static bool       window_open;

SDL_Window* SDL_CreateWindow(const char* title, int x, int y, int w, int h, Uint32 flags) {
    (void)title, (void)x, (void)y, (void)w, (void)h, (void)flags;
    window_open = true;
    return &the_window;
}

void SDL_DestroyWindow(SDL_Window* window) {
    (void)window;
    window_open = false;
}

int SDL_GetDisplayUsableBounds(int display, SDL_Rect* rect) {
    (void)display;
    *rect = (SDL_Rect){0, 0, WINDOW_W, WINDOW_H};
    return 0;
}

void SDL_GetWindowSize(SDL_Window* window, int* w, int* h) {
    (void)window;
    if (w != NULL) {
        *w = WINDOW_W;
    }
    if (h != NULL) {
        *h = WINDOW_H;
    }
}

void SDL_SetWindowSize(SDL_Window* window, int w, int h) {
    (void)window, (void)w, (void)h;
}

void SDL_ShowWindow(SDL_Window* window) {
    (void)window;
}

void SDL_RaiseWindow(SDL_Window* window) {
    (void)window;
}

Uint32 SDL_GetWindowFlags(SDL_Window* window) {
    (void)window;
    return SDL_WINDOW_SHOWN | SDL_WINDOW_INPUT_FOCUS | SDL_WINDOW_MOUSE_FOCUS;
}

SDL_Window* SDL_GetWindowFromID(Uint32 id) {
    return id == 1 && window_open ? &the_window : NULL;
}

Uint32 SDL_GetWindowID(SDL_Window* window) {
    return window != NULL ? 1 : 0;
}

int SDL_SetWindowFullscreen(SDL_Window* window, Uint32 flags) {
    (void)window, (void)flags;
    return 0;
}

void SDL_SetWindowMouseGrab(SDL_Window* window, SDL_bool grabbed) {
    window->grabbed = grabbed;
}

SDL_bool SDL_GetWindowMouseGrab(SDL_Window* window) {
    return window->grabbed ? SDL_TRUE : SDL_FALSE;
}

SDL_Window* SDL_GetKeyboardFocus(void) {
    return window_open ? &the_window : NULL;
}

SDL_Window* SDL_GetMouseFocus(void) {
    return window_open ? &the_window : NULL;
}

SDL_Renderer* SDL_GetRenderer(SDL_Window* window) {
    (void)window;
    return NULL;
}

void SDL_RenderGetLogicalSize(SDL_Renderer* renderer, int* w, int* h) {
    (void)renderer;
    *w = *h = 0;
}

void SDL_RenderLogicalToWindow(SDL_Renderer* renderer, float x, float y, int* window_x, int* window_y) {
    (void)renderer, (void)x, (void)y;
    *window_x = *window_y = 0;
}

int SDL_GL_SetAttribute(SDL_GLattr attribute, int value) {
    (void)attribute, (void)value;
    return -1;
}

int SDL_ShowCursor(int toggle) {
    return toggle;
}

// Text fields of the Japanese version

void SDL_StartTextInput(void) {
}

void SDL_StopTextInput(void) {
}

SDL_bool SDL_IsTextInputActive(void) {
    return SDL_FALSE;
}

void SDL_SetTextInputRect(const SDL_Rect* rect) {
    (void)rect;
}

char* SDL_GetClipboardText(void) {
    return SDL_strdup("");
}

char* SDL_iconv_string(const char* to, const char* from, const char* text, size_t size) {
    (void)to, (void)from, (void)text, (void)size;
    return NULL;
}

// Events

#define QUEUE 128
static SDL_Event queue[QUEUE];
static int       queue_head, queue_count;

static Uint8  key_state[SDL_NUM_SCANCODES];
static float  mouse_x = WINDOW_W / 2, mouse_y = WINDOW_H / 2;
static Uint32 mouse_buttons;

static void push(const SDL_Event* event) {
    if (queue_count < QUEUE) {
        queue[(queue_head + queue_count++) % QUEUE] = *event;
    }
}

static const struct {
    Uint8 scancode;
    char  key;
} punctuation[] = {
    {SDL_SCANCODE_RETURN, '\r'},     {SDL_SCANCODE_ESCAPE, 27},        {SDL_SCANCODE_BACKSPACE, '\b'},
    {SDL_SCANCODE_TAB, '\t'},        {SDL_SCANCODE_SPACE, ' '},        {SDL_SCANCODE_MINUS, '-'},
    {SDL_SCANCODE_EQUALS, '='},      {SDL_SCANCODE_LEFTBRACKET, '['},  {SDL_SCANCODE_RIGHTBRACKET, ']'},
    {SDL_SCANCODE_BACKSLASH, '\\'},  {SDL_SCANCODE_SEMICOLON, ';'},    {SDL_SCANCODE_APOSTROPHE, '\''},
    {SDL_SCANCODE_GRAVE, '`'},       {SDL_SCANCODE_COMMA, ','},        {SDL_SCANCODE_PERIOD, '.'},
    {SDL_SCANCODE_SLASH, '/'},       {SDL_SCANCODE_DELETE, 127},
};

SDL_Keycode SDL_GetKeyFromScancode(SDL_Scancode scancode) {
    if (scancode >= SDL_SCANCODE_A && scancode <= SDL_SCANCODE_Z) {
        return 'a' + (int)scancode - SDL_SCANCODE_A;
    }
    if (scancode >= SDL_SCANCODE_1 && scancode <= SDL_SCANCODE_9) {
        return '1' + (int)scancode - SDL_SCANCODE_1;
    }
    if (scancode == SDL_SCANCODE_0) {
        return '0';
    }
    for (size_t i = 0; i < SDL_arraysize(punctuation); i++) {
        if (punctuation[i].scancode == (int)scancode) {
            return punctuation[i].key;
        }
    }
    return scancode == SDL_SCANCODE_UNKNOWN ? SDLK_UNKNOWN : (SDL_Keycode)SDL_SCANCODE_TO_KEYCODE(scancode);
}

SDL_Scancode SDL_GetScancodeFromKey(SDL_Keycode key) {
    if ((key & SDLK_SCANCODE_MASK) != 0) {
        return (SDL_Scancode)(key & ~SDLK_SCANCODE_MASK);
    }
    for (int s = SDL_SCANCODE_A; s < 128 && key != SDLK_UNKNOWN; s++) {
        if (SDL_GetKeyFromScancode((SDL_Scancode)s) == key) {
            return (SDL_Scancode)s;
        }
    }
    return SDL_SCANCODE_UNKNOWN;
}

SDL_Keymod SDL_GetModState(void) {
    int mod = 0;
    mod |= key_state[SDL_SCANCODE_LSHIFT] ? KMOD_LSHIFT : 0;
    mod |= key_state[SDL_SCANCODE_RSHIFT] ? KMOD_RSHIFT : 0;
    mod |= key_state[SDL_SCANCODE_LCTRL] ? KMOD_LCTRL : 0;
    mod |= key_state[SDL_SCANCODE_RCTRL] ? KMOD_RCTRL : 0;
    mod |= key_state[SDL_SCANCODE_LALT] ? KMOD_LALT : 0;
    mod |= key_state[SDL_SCANCODE_RALT] ? KMOD_RALT : 0;
    return (SDL_Keymod)mod;
}

const Uint8* SDL_GetKeyboardState(int* count) {
    if (count != NULL) {
        *count = SDL_NUM_SCANCODES;
    }
    return key_state;
}

static void push_key(SDL_Scancode scancode, bool down, bool repeat) {
    SDL_Event event           = {.type = down ? SDL_KEYDOWN : SDL_KEYUP};
    event.key.timestamp       = SDL_GetTicks();
    event.key.windowID        = 1;
    event.key.state           = down ? SDL_PRESSED : SDL_RELEASED;
    event.key.repeat          = repeat;
    event.key.keysym.scancode = scancode;
    event.key.keysym.sym      = SDL_GetKeyFromScancode(scancode);
    event.key.keysym.mod      = (Uint16)SDL_GetModState();
    push(&event);
}

static void move_mouse(float x, float y) {
    const int was_x = (int)mouse_x, was_y = (int)mouse_y;
    mouse_x = SDL_clamp(x, 0, WINDOW_W - 1);
    mouse_y = SDL_clamp(y, 0, WINDOW_H - 1);
    if ((int)mouse_x == was_x && (int)mouse_y == was_y) {
        return;
    }
    // Only the last place counts: a busy mouse must not fill the queue.
    if (queue_count > 0) {
        SDL_Event* last = &queue[(queue_head + queue_count - 1) % QUEUE];
        if (last->type == SDL_MOUSEMOTION) {
            last->motion.x = (int)mouse_x;
            last->motion.y = (int)mouse_y;
            return;
        }
    }
    SDL_Event event        = {.type = SDL_MOUSEMOTION};
    event.motion.timestamp = SDL_GetTicks();
    event.motion.windowID  = 1;
    event.motion.state     = mouse_buttons;
    event.motion.x         = (int)mouse_x;
    event.motion.y         = (int)mouse_y;
    event.motion.xrel      = (int)mouse_x - was_x;
    event.motion.yrel      = (int)mouse_y - was_y;
    push(&event);
}

static void press_mouse(Uint32 button, bool down) {
    SDL_Event event = {.type = down ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP};
    if (down) {
        mouse_buttons |= SDL_BUTTON(button);
    } else {
        mouse_buttons &= ~SDL_BUTTON(button);
    }
    event.button.timestamp = SDL_GetTicks();
    event.button.windowID  = 1;
    event.button.button    = (Uint8)button;
    event.button.state     = down ? SDL_PRESSED : SDL_RELEASED;
    event.button.clicks    = 1;
    event.button.x         = (int)mouse_x;
    event.button.y         = (int)mouse_y;
    push(&event);
}

// The arrow keys as a pointer: 40 of the game's pixels a second at first,
// 320 after half a second.
static struct {
    bool   left, right, up, down;
    Uint32 since, last;
} arrows;

static bool pointer_key(Uint32 scancode, bool down) {
    bool* key = scancode == SDL_SCANCODE_LEFT    ? &arrows.left
                : scancode == SDL_SCANCODE_RIGHT ? &arrows.right
                : scancode == SDL_SCANCODE_UP    ? &arrows.up
                : scancode == SDL_SCANCODE_DOWN  ? &arrows.down
                                                 : NULL;
    if (key == NULL || (down ? wc_game_in_flight() : !*key)) {
        return false;
    }
    if (down && !(arrows.left || arrows.right || arrows.up || arrows.down)) {
        arrows.since = SDL_GetTicks();
        arrows.last  = arrows.since - 16;  // a tap moves the pointer too
    }
    *key = down;
    return true;
}

static void move_pointer(void) {
    const int x = arrows.right - arrows.left, y = arrows.down - arrows.up;
    if (x == 0 && y == 0) {
        return;
    }
    const Uint32 now  = SDL_GetTicks();
    const float  held = SDL_min((now - arrows.since) / 500.0f, 1.0f);
    const float  step = (40.0f + 280.0f * held * held) * SDL_min(now - arrows.last, 100u) / 1000.0f;
    arrows.last       = now;
    move_mouse(mouse_x + x * step * WINDOW_W / WCP_W, mouse_y + y * step * WINDOW_H / WCP_H);
}

Uint32 SDL_GetMouseState(int* x, int* y) {
    if (x != NULL) {
        *x = (int)mouse_x;
    }
    if (y != NULL) {
        *y = (int)mouse_y;
    }
    return mouse_buttons;
}

void SDL_WarpMouseInWindow(SDL_Window* window, int x, int y) {
    (void)window;
    move_mouse((float)x, (float)y);
}

// The gamepad: one, on a USB port.

struct _SDL_GameController {
    int open;
};
static SDL_GameController the_pad;
static wcp_pad_t          pad;

static const struct {
    uint32_t                 bit;
    SDL_GameControllerButton button;
} pad_buttons[] = {
    {WCP_PAD_A, SDL_CONTROLLER_BUTTON_A},
    {WCP_PAD_B, SDL_CONTROLLER_BUTTON_B},
    {WCP_PAD_X, SDL_CONTROLLER_BUTTON_X},
    {WCP_PAD_Y, SDL_CONTROLLER_BUTTON_Y},
    {WCP_PAD_START, SDL_CONTROLLER_BUTTON_START},
    {WCP_PAD_BACK, SDL_CONTROLLER_BUTTON_BACK},
    {WCP_PAD_LB, SDL_CONTROLLER_BUTTON_LEFTSHOULDER},
    {WCP_PAD_RB, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER},
    {WCP_PAD_UP, SDL_CONTROLLER_BUTTON_DPAD_UP},
    {WCP_PAD_DOWN, SDL_CONTROLLER_BUTTON_DPAD_DOWN},
    {WCP_PAD_LEFT, SDL_CONTROLLER_BUTTON_DPAD_LEFT},
    {WCP_PAD_RIGHT, SDL_CONTROLLER_BUTTON_DPAD_RIGHT},
    {WCP_PAD_LS, SDL_CONTROLLER_BUTTON_LEFTSTICK},
    {WCP_PAD_RS, SDL_CONTROLLER_BUTTON_RIGHTSTICK},
};

static void push_trigger(SDL_GameControllerAxis axis, int16_t was, int16_t now) {
    if (was != now) {
        SDL_Event event      = {.type = SDL_CONTROLLERAXISMOTION};
        event.caxis.timestamp = SDL_GetTicks();
        event.caxis.axis      = (Uint8)axis;
        event.caxis.value     = now;
        push(&event);
    }
}

static void read_pad(void) {
    const wcp_pad_t was = pad;
    wcp_pad(&pad);
    if (pad.connected != was.connected) {
        SDL_Event event         = {.type = pad.connected ? SDL_JOYDEVICEADDED : SDL_JOYDEVICEREMOVED};
        event.jdevice.timestamp = SDL_GetTicks();
        push(&event);  // device 0, instance 0
    }
    for (size_t i = 0; i < SDL_arraysize(pad_buttons); i++) {
        const bool before = (was.buttons & pad_buttons[i].bit) != 0, now = (pad.buttons & pad_buttons[i].bit) != 0;
        if (before != now) {
            SDL_Event event         = {.type = now ? SDL_CONTROLLERBUTTONDOWN : SDL_CONTROLLERBUTTONUP};
            event.cbutton.timestamp = SDL_GetTicks();
            event.cbutton.button    = (Uint8)pad_buttons[i].button;
            event.cbutton.state     = now ? SDL_PRESSED : SDL_RELEASED;
            push(&event);
        }
    }
    push_trigger(SDL_CONTROLLER_AXIS_TRIGGERLEFT, was.lt, pad.lt);
    push_trigger(SDL_CONTROLLER_AXIS_TRIGGERRIGHT, was.rt, pad.rt);
}

#define REPEAT_DELAY_MS 250
#define REPEAT_MS       33

void SDL_PumpEvents(void) {
    static SDL_Scancode repeat_key;
    static Uint32       repeat_at;
    wcp_event_t         ev;
    while (queue_count < QUEUE - 24 && wcp_poll(&ev)) {
        switch (ev.type) {
            case WCP_KEY_DOWN:
            case WCP_KEY_UP: {
                const bool down = ev.type == WCP_KEY_DOWN;
                if (ev.code >= SDL_NUM_SCANCODES || pointer_key(ev.code, down) || key_state[ev.code] == down) {
                    break;
                }
                key_state[ev.code] = down;
                push_key((SDL_Scancode)ev.code, down, false);
                if (down && ev.code < SDL_SCANCODE_LCTRL) {
                    repeat_key = (SDL_Scancode)ev.code;
                    repeat_at  = SDL_GetTicks() + REPEAT_DELAY_MS;
                } else if (repeat_key == (SDL_Scancode)ev.code) {
                    repeat_key = SDL_SCANCODE_UNKNOWN;
                }
                break;
            }
            case WCP_MOVE:
                move_mouse(mouse_x + ev.dx * 2, mouse_y + ev.dy * 2);
                break;
            case WCP_AT:
                move_mouse((ev.dx + 0.5f) * WINDOW_W / WCP_W, (ev.dy + 0.5f) * WINDOW_H / WCP_H);
                break;
            case WCP_BUTTON_DOWN:
            case WCP_BUTTON_UP:
                press_mouse(ev.code, ev.type == WCP_BUTTON_DOWN);
                break;
            case WCP_QUIT:
                push(&(SDL_Event){.type = SDL_QUIT});
                break;
            default:
                break;
        }
    }
    if (repeat_key != SDL_SCANCODE_UNKNOWN && (Sint32)(SDL_GetTicks() - repeat_at) >= 0) {
        push_key(repeat_key, true, true);
        repeat_at = SDL_GetTicks() + REPEAT_MS;
    }
    move_pointer();
    read_pad();
}

// Many screens ask for events in a loop with nothing else in it. The second
// question in the same millisecond waits for the next one.
int SDL_PollEvent(SDL_Event* event) {
    static Uint32 empty_at;
    if (queue_count == 0) {
        SDL_PumpEvents();
    }
    if (queue_count == 0) {
        if (empty_at == SDL_GetTicks()) {
            SDL_Delay(1);
        }
        empty_at = SDL_GetTicks();
        return 0;
    }
    if (event != NULL) {
        *event     = queue[queue_head];
        queue_head = (queue_head + 1) % QUEUE;
        queue_count--;
    }
    return 1;
}

void SDL_FlushEvents(Uint32 first, Uint32 last) {
    int kept = 0;
    for (int i = 0; i < queue_count; i++) {
        const SDL_Event event = queue[(queue_head + i) % QUEUE];
        if (event.type < first || event.type > last) {
            queue[(queue_head + kept++) % QUEUE] = event;
        }
    }
    queue_count = kept;
}

// The joystick calls: the gamepad is the only device, number 0.

void SDL_LockJoysticks(void) {
}

void SDL_UnlockJoysticks(void) {
}

void SDL_JoystickUpdate(void) {
}

int SDL_NumJoysticks(void) {
    return pad.connected ? 1 : 0;
}

SDL_bool SDL_IsGameController(int index) {
    return index == 0 ? SDL_TRUE : SDL_FALSE;
}

SDL_GameController* SDL_GameControllerOpen(int index) {
    return index == 0 && pad.connected ? &the_pad : NULL;
}

void SDL_GameControllerClose(SDL_GameController* controller) {
    (void)controller;
}

SDL_Joystick* SDL_GameControllerGetJoystick(SDL_GameController* controller) {
    return (SDL_Joystick*)controller;
}

Sint16 SDL_GameControllerGetAxis(SDL_GameController* controller, SDL_GameControllerAxis axis) {
    (void)controller;
    switch (axis) {
        case SDL_CONTROLLER_AXIS_LEFTX:
            return pad.lx;
        case SDL_CONTROLLER_AXIS_LEFTY:
            return pad.ly;
        case SDL_CONTROLLER_AXIS_RIGHTX:
            return pad.rx;
        case SDL_CONTROLLER_AXIS_RIGHTY:
            return pad.ry;
        case SDL_CONTROLLER_AXIS_TRIGGERLEFT:
            return pad.lt;
        case SDL_CONTROLLER_AXIS_TRIGGERRIGHT:
            return pad.rt;
        default:
            return 0;
    }
}

Uint8 SDL_GameControllerGetButton(SDL_GameController* controller, SDL_GameControllerButton button) {
    (void)controller;
    for (size_t i = 0; i < SDL_arraysize(pad_buttons); i++) {
        if (pad_buttons[i].button == button) {
            return (pad.buttons & pad_buttons[i].bit) != 0;
        }
    }
    return 0;
}

SDL_GameControllerButtonBind SDL_GameControllerGetBindForAxis(SDL_GameController* c, SDL_GameControllerAxis axis) {
    SDL_GameControllerButtonBind bind = {0};
    (void)c;
    if (axis >= 0 && axis < SDL_CONTROLLER_AXIS_MAX) {
        bind.bindType   = SDL_CONTROLLER_BINDTYPE_AXIS;
        bind.value.axis = axis;
    }
    return bind;
}

SDL_GameControllerButtonBind SDL_GameControllerGetBindForButton(SDL_GameController* c, SDL_GameControllerButton b) {
    SDL_GameControllerButtonBind bind = {0};
    (void)c;
    for (size_t i = 0; i < SDL_arraysize(pad_buttons); i++) {
        if (pad_buttons[i].button == b) {
            bind.bindType     = SDL_CONTROLLER_BINDTYPE_BUTTON;
            bind.value.button = b;
        }
    }
    return bind;
}

const char* SDL_GameControllerGetStringForAxis(SDL_GameControllerAxis axis) {
    (void)axis;
    return "axis";
}

const char* SDL_GameControllerGetStringForButton(SDL_GameControllerButton button) {
    (void)button;
    return "button";
}

SDL_bool SDL_GameControllerHasSensor(SDL_GameController* controller, SDL_SensorType type) {
    (void)controller, (void)type;
    return SDL_FALSE;
}

int SDL_GameControllerSetSensorEnabled(SDL_GameController* controller, SDL_SensorType type, SDL_bool enabled) {
    (void)controller, (void)type, (void)enabled;
    return -1;
}

SDL_Joystick* SDL_JoystickOpen(int index) {
    (void)index;
    return NULL;
}

void SDL_JoystickClose(SDL_Joystick* joystick) {
    (void)joystick;
}

SDL_bool SDL_JoystickGetAttached(SDL_Joystick* joystick) {
    (void)joystick;
    return pad.connected ? SDL_TRUE : SDL_FALSE;
}

SDL_JoystickID SDL_JoystickInstanceID(SDL_Joystick* joystick) {
    (void)joystick;
    return 0;
}

SDL_JoystickID SDL_JoystickGetDeviceInstanceID(int index) {
    return index;
}

SDL_JoystickGUID SDL_JoystickGetDeviceGUID(int index) {
    (void)index;
    return (SDL_JoystickGUID){{0}};
}

SDL_JoystickType SDL_JoystickGetDeviceType(int index) {
    (void)index;
    return SDL_JOYSTICK_TYPE_GAMECONTROLLER;
}

SDL_JoystickType SDL_JoystickGetType(SDL_Joystick* joystick) {
    (void)joystick;
    return SDL_JOYSTICK_TYPE_GAMECONTROLLER;
}

const char* SDL_JoystickPathForIndex(int index) {
    (void)index;
    return NULL;
}

const char* SDL_JoystickName(SDL_Joystick* joystick) {
    (void)joystick;
    return "USB gamepad";
}

int SDL_JoystickNumAxes(SDL_Joystick* joystick) {
    (void)joystick;
    return 6;
}

int SDL_JoystickNumButtons(SDL_Joystick* joystick) {
    (void)joystick;
    return SDL_arraysize(pad_buttons);
}

int SDL_JoystickNumHats(SDL_Joystick* joystick) {
    (void)joystick;
    return 0;
}

Uint8 SDL_JoystickGetHat(SDL_Joystick* joystick, int hat) {
    (void)joystick, (void)hat;
    return 0;
}

Sint16 SDL_JoystickGetAxis(SDL_Joystick* joystick, int axis) {
    (void)joystick;
    return SDL_GameControllerGetAxis(&the_pad, (SDL_GameControllerAxis)axis);
}

Uint8 SDL_JoystickGetButton(SDL_Joystick* joystick, int button) {
    (void)joystick;
    return SDL_GameControllerGetButton(&the_pad, (SDL_GameControllerButton)button);
}

SDL_bool SDL_JoystickHasRumble(SDL_Joystick* joystick) {
    (void)joystick;
    return SDL_FALSE;
}

int SDL_JoystickRumble(SDL_Joystick* joystick, Uint16 low, Uint16 high, Uint32 ms) {
    (void)joystick, (void)low, (void)high, (void)ms;
    return -1;
}
