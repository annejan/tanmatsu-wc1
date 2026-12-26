#!/bin/sh
# Build the port with the scout harness. usage: build-host.sh 32|64
# SCRATCH holds static SDL2 builds (sdl32, sdl64: dummy drivers only), their
# sdl-config-32/64 scripts and a 32-bit lzo decoder (lzo32/lib/liblzo2.a).
set -e
B=$1; S=${SCRATCH:?}; HERE=$(cd "$(dirname "$0")/.." && pwd)
[ "$B" = 32 ] && M="-m32 -msse2 -mfpmath=sse" LZO=$S/lzo32/lib/liblzo2.a || { M=; LZO=-llzo2; }
cd "$HERE/upstream"
mkdir -p ../build$B
gcc $M -O2 -g -std=gnu11 -w -DSDL_PORT=1 -DSDL_MAIN_HANDLED -Iinclude -Isrc/port -Isdl2-re/include \
    $($S/sdl-config-$B --cflags) -c ../scout/hook.c -o ../build$B/hook.o
W=; for f in malloc calloc realloc free IsFrameTickElapsed WaitForFrameTick SetFrameTimerAndWait \
    ReadPerformanceCounter SdlPresentIndexedFrame SdlStartAudio; do W="$W -Wl,--wrap=$f"; done
rm -f ../build$B/wc1-modern
exec taskset -c 12 make -j1 modern MODERN_RELEASE=1 MODERN_OUT_DIR=../build$B MODERN_SDL2_CONFIG=$S/sdl-config-$B \
    MODERN_CC="gcc $M" MODERN_CXX="g++ $M" MODERN_LZO_LIBS="$LZO ../build$B/hook.o $W" \
    MODERN_CFLAGS="-O2 -g -std=c11 -Wno-return-type -Wno-return-mismatch -Wno-error=incompatible-pointer-types" \
    MODERN_CXXFLAGS="-O2 -g -std=c++11"
