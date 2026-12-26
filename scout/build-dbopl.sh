#!/bin/sh
# After build-host.sh 32: the same program with DBOPL in place of ymfm. usage: SCRATCH=dir DBOPL=dir build-dbopl.sh
set -e; cd "$(dirname "$0")/../upstream"; S=$SCRATCH; D=$DBOPL; M="-m32 -msse2 -mfpmath=sse -O2"; O=../build32db; mkdir -p $O
g++ $M -c "$D/dosbox/dbopl.cpp" -I"$D" -o $O/dbopl.o
g++ $M -std=c++14 -w -DSDL_PORT=1 -DSDL_MAIN_HANDLED -Iinclude -Isrc/port -Isdl2-re/include $("$S/sdl-config-32" --cflags) -I../scout/dbopl-shim -I"$D" -c src/port/audio/originfx.cpp -o $O/originfx.o
W=; for f in malloc calloc realloc free IsFrameTickElapsed WaitForFrameTick SetFrameTimerAndWait ReadPerformanceCounter SdlPresentIndexedFrame SdlStartAudio; do W="$W -Wl,--wrap=$f"; done
g++ $M $(find ../build32/obj -name '*.o' | grep -vE 'originfx.o|ymfm|launcher_gui') $O/originfx.o $O/dbopl.o ../build32/hook.o $("$S/sdl-config-32" --libs) "$S/lzo32/lib/liblzo2.a" $W -Wl,--gc-sections -o $O/wc1-modern
