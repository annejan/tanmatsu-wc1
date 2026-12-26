// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// In the place of the engine's port/platform/compat.c: the names of the
// original's C library, and the files.
//
// The badge has no working folder, so one is kept here and every path is
// made whole before it is opened. The saved games of a data folder are
// copied to the save folder the first time they are opened; the game's own
// files are never written.

#include <ctype.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#include "wc1sdl.h"
#include "wc_platform.h"
#ifndef ESP_PLATFORM
#include <dirent.h>
#endif

#undef chdir
#undef getcwd
#undef unlink

static char folder[PATH_MAX];  // no "/" at the end

static const char* working_folder(void) {
    if (folder[0] == '\0') {
        snprintf(folder, sizeof(folder), "%s", wcp_game_dir());
    }
    return folder;
}

// Adds "/name" to path. FAT does not tell upper case from lower case; a PC
// does, and there the name is looked up.
static bool append(char* path, size_t size, const char* name, size_t length) {
    size_t at = strlen(path);
    if (at + 1 + length + 1 > size) {
        return false;
    }
    path[at] = '/';
    memcpy(path + at + 1, name, length);
    path[at + 1 + length] = '\0';
#ifndef ESP_PLATFORM
    if (access(path, F_OK) != 0) {
        path[at]                = '\0';
        DIR*                 dir = opendir(at ? path : "/");
        const struct dirent* e;
        path[at] = '/';
        while (dir != NULL && (e = readdir(dir)) != NULL) {
            if (strcasecmp(e->d_name, path + at + 1) == 0) {
                strcpy(path + at + 1, e->d_name);
                break;
            }
        }
        if (dir != NULL) {
            closedir(dir);
        }
    }
#endif
    return true;
}

int SdlResolvePath(const char* path, char* resolved, unsigned long size) {
    char out[PATH_MAX];
    if (path == NULL || resolved == NULL || size == 0) {
        return 0;
    }
    snprintf(out, sizeof(out), "%s", path[0] == '/' || path[0] == '\\' ? "" : working_folder());
    while (*path != '\0') {
        const size_t length = strcspn(path, "/\\");
        if (length == 2 && path[0] == '.' && path[1] == '.') {
            char* last = strrchr(out, '/');
            if (last != NULL) {
                *last = '\0';
            }
        } else if (length > 0 && !(length == 1 && path[0] == '.')) {
            if (!append(out, sizeof(out), path, length)) {
                return 0;
            }
        }
        path += length;
        path += strspn(path, "/\\");
    }
    if (strlen(out) + 1 > size) {
        return 0;
    }
    strcpy(resolved, out);
    return 1;
}

int SdlChangeDirectory(const char* path) {
    char        resolved[PATH_MAX];
    struct stat st;
    if (!SdlResolvePath(path, resolved, sizeof(resolved)) || stat(resolved, &st) != 0 || !S_ISDIR(st.st_mode)) {
        return -1;
    }
    strcpy(folder, resolved);
    return 0;
}

char* wc_getcwd(char* path, size_t size) {
    if (strlen(working_folder()) + 1 > size) {
        return NULL;
    }
    return strcpy(path, folder);
}

// SAVEGAME.WLD, CRUSADE.WLD, COVERT.WLD and the joystick's j.cal.
static bool is_save(const char* path) {
    const size_t length = strlen(path);
    return (length > 4 && strcasecmp(path + length - 4, ".WLD") == 0) ||
           (length > 6 && strcasecmp(path + length - 6, "/j.cal") == 0);
}

static void save_path(const char* path, char* out, size_t size) {
    snprintf(out, size, "%s%s", wcp_save_dir(), strrchr(path, '/'));
}

static void copy_file(const char* from, const char* to) {
    FILE* in  = fopen(from, "rb");
    FILE* out = in != NULL ? fopen(to, "wb") : NULL;
    if (out != NULL) {
        char   block[512];
        size_t n;
        while ((n = fread(block, 1, sizeof(block), in)) > 0) {
            fwrite(block, 1, n, out);
        }
        fclose(out);
        wcp_log("copied %s to the save folder", strrchr(from, '/') + 1);
    }
    if (in != NULL) {
        fclose(in);
    }
}

// The flags are those of the original's C library.
int SdlOpen(const char* path, int flags, ...) {
    char resolved[PATH_MAX], saved[PATH_MAX];
    if (!SdlResolvePath(path, resolved, sizeof(resolved))) {
        return -1;
    }
    int host = (flags & 3) == 0 ? O_RDONLY : (flags & 3) == 1 ? O_WRONLY : O_RDWR;
    host |= (flags & 0x0008) != 0 ? O_APPEND : 0;
    host |= (flags & 0x0100) != 0 ? O_CREAT : 0;
    host |= (flags & 0x0200) != 0 ? O_TRUNC : 0;
    host |= (flags & 0x0400) != 0 ? O_EXCL : 0;

    if (is_save(resolved)) {
        save_path(resolved, saved, sizeof(saved));
        if ((host & (O_CREAT | O_TRUNC)) == 0 && access(saved, F_OK) != 0 && access(resolved, F_OK) == 0) {
            copy_file(resolved, saved);
        }
        return open(saved, host, 0644);
    }
    if ((host & O_CREAT) != 0) {
        wcp_log("the game wants to write %s", resolved);
        return -1;
    }
    // The game opens everything for reading and writing.
    return open(resolved, O_RDONLY);
}

int wc_unlink(const char* path) {
    char resolved[PATH_MAX], saved[PATH_MAX];
    if (!SdlResolvePath(path, resolved, sizeof(resolved)) || !is_save(resolved)) {
        return -1;
    }
    save_path(resolved, saved, sizeof(saved));
    return unlink(saved);
}

long SdlFileLength(int file) {
    struct stat st;
    return fstat(file, &st) == 0 ? (long)st.st_size : -1;
}

// SDL's own files: a relative path starts in the folder above.
SDL_RWops* wc_real_RWFromFile(const char* file, const char* mode);
SDL_RWops* SDL_RWFromFile(const char* file, const char* mode) {
    char resolved[PATH_MAX];
    if (file == NULL || !SdlResolvePath(file, resolved, sizeof(resolved))) {
        return NULL;
    }
    return wc_real_RWFromFile(resolved, mode);
}

// itoa() and its family: 10 and 16 are the only bases in use.

char* SdlUltoa(unsigned long value, char* text, int radix) {
    sprintf(text, radix == 10 ? "%lu" : radix == 16 ? "%lx" : "", value);
    return text;
}

char* SdlLtoa(long value, char* text, int radix) {
    if (radix != 10) {
        return SdlUltoa((unsigned long)value, text, radix);
    }
    sprintf(text, "%ld", value);
    return text;
}

char* SdlItoa(int value, char* text, int radix) {
    return SdlLtoa(value, text, radix);
}

char* SdlStrupr(char* text) {
    for (char* c = text; *c != '\0'; c++) {
        *c = (char)toupper((unsigned char)*c);
    }
    return text;
}
