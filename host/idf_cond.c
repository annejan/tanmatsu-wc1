// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// Condition variables with the rules of ESP-IDF v6.0.2
// (components/pthread/pthread_cond_var.c): pthread_cond_init ignores the
// attributes, pthread_condattr_setclock changes nothing, and a timed wait
// measures against the wall clock in milliseconds. The linker sends the
// calls of the port here (--wrap). A thread that asks for more than 2000
// waits in one second that are over before they start never sleeps: on the
// badge it takes its core for itself. That ends the run.

#include <errno.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

int __real_pthread_cond_init(pthread_cond_t* cond, const pthread_condattr_t* attr);
int __real_pthread_cond_timedwait(pthread_cond_t* cond, pthread_mutex_t* mutex, const struct timespec* to);

int __wrap_pthread_condattr_setclock(pthread_condattr_t* attr, clockid_t clock) {
    (void)attr, (void)clock;
    return 0;
}

int __wrap_pthread_cond_init(pthread_cond_t* cond, const pthread_condattr_t* attr) {
    (void)attr;
    return __real_pthread_cond_init(cond, NULL);
}

int __wrap_pthread_cond_timedwait(pthread_cond_t* cond, pthread_mutex_t* mutex, const struct timespec* to) {
    static _Thread_local time_t second;
    static _Thread_local int    late;
    struct timespec             now;
    clock_gettime(CLOCK_REALTIME, &now);
    if (to->tv_sec < now.tv_sec || (to->tv_sec == now.tv_sec && to->tv_nsec <= now.tv_nsec)) {
        if (now.tv_sec != second) {
            second = now.tv_sec;
            late   = 0;
        }
        if (++late > 2000) {
            fprintf(stderr, "host: a thread never sleeps: its timed waits are over before they start\n");
            _Exit(3);
        }
        return ETIMEDOUT;
    }
    return __real_pthread_cond_timedwait(cond, mutex, to);
}
