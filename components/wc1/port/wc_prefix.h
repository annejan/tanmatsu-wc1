// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// Read before every file of the engine (sources.cmake).

#pragma once

#include <limits.h>
#include <stddef.h>
#include <unistd.h>

// The engine puts several of these on the stack. The longest path here is
// /sd/wc1/ and two short names.
#undef PATH_MAX
#define PATH_MAX 512

#ifdef __cplusplus
extern "C" {
#endif

// ESP-IDF has no working folder. wc_files.c keeps one for the engine.
char* wc_getcwd(char* path, size_t size);
int   wc_unlink(const char* path);

#ifdef __cplusplus
}
#endif

#define getcwd(path, size) wc_getcwd(path, size)
#define unlink(path)       wc_unlink(path)
