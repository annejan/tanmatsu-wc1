// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Compares the changed copy of mathfp.c (sources.cmake) with the original
// sums in double precision, for random numbers of every size.
//   build-host/mathfp_test [millions of cases]

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

long MultiplyFixed(int left, int right);
long DivideFixed(int numerator, int denominator);

static uint32_t random32(void) {
    static uint64_t x = 0x9E3779B97F4A7C15ull;
    x ^= x << 13;
    x ^= x >> 7;
    x ^= x << 17;
    return (uint32_t)(x >> 16);
}

static int random_int(void) {
    return (int32_t)random32() >> (random32() & 31);
}

int main(int argc, char** argv) {
    const long millions   = argc > 1 ? atol(argv[1]) : 20;
    long       multiplied = 0, divided = 0, wrong = 0;
    for (long i = 0; i < millions * 1000000; i++) {
        const int    a = random_int(), b = random_int();
        const double product = (a * (1.0 / 256.0)) * (b * (1.0 / 256.0)) * 256.0;
        if (fabs(product) < 2147483647.0) {
            multiplied++;
            wrong += MultiplyFixed(a, b) != (long)product;
        }
        if (b != 0) {
            const float  n = (float)(a * (1.0 / 256.0)), d = (float)(b * (1.0 / 256.0));
            const double quotient = (double)n / d * 256.0;
            if (fabs(quotient) < 2147483000.0) {
                divided++;
                const long got = DivideFixed(a, b);
                // The original divides two floats in single precision.
                wrong += got != (long)(n / d * 256.0f);
            }
        }
    }
    printf("%ld products, %ld quotients, %ld wrong\n", multiplied, divided, wrong);
    return wrong != 0;
}
