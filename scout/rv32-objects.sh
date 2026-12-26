#!/bin/bash
# Scout tool: compile the port as RV32 objects and make one trial link, to
# measure code size for the ESP32-P4. SDL2's headers come from a host build
# with only the dummy drivers; nothing of SDL, ESP-IDF or LZO is linked, and
# unresolved symbols are ignored. usage: SCRATCH=... rv32-objects.sh full|cut [-Os|-O2]
set -u
ROOT=$(cd "$(dirname "$0")/.." && pwd); S=${SCRATCH:?}; WHAT=$1; O=${2:--Os}
TC=$HOME/.espressif/tools/riscv32-esp-elf/esp-15.2.0_20251204/riscv32-esp-elf/bin/riscv32-esp-elf
OUT=$ROOT/build-rv32/$WHAT$O; rm -rf "$OUT"; mkdir -p "$OUT/inc"
cp -r $S/sdl32/include/SDL2 "$OUT/inc/"; cp -r $S/lzo/include/lzo "$OUT/inc/"
cd $ROOT/upstream
F="-march=rv32imafc_zicsr_zifencei -mabi=ilp32f $O -ffunction-sections -fdata-sections -w -D_GNU_SOURCE
 -DSDL_PORT=1 -DSDL_MAIN_HANDLED -DSDL_DISABLE_IMMINTRIN_H -Iinclude -Isrc/port -Isdl2-re/include -Isrc/ix -Ithird_party/ymfm -Ithird_party/munt
 -I$OUT/inc/SDL2 -I$OUT/inc/lzo -I$OUT/inc -DMT32EMU_WITH_INTERNAL_RESAMPLER -DMT32EMU_WITH_SNPRINTF -DMT32EMU_WITH_EXP2F -DPATH_MAX=1024"
cp "$ROOT/scout/files.txt" "$OUT/files.txt"
printf '%s\n' ../build32/towns_font.c ../build32/hires_cockpit_font.c ../build32/swc_hud_truetype.c >> "$OUT/files.txt"
sort -u -o "$OUT/files.txt" "$OUT/files.txt"
if [ $WHAT = cut ]; then # what a badge port does not need: Super Wing Commander, MT-32, GL, hi-res text, HOTAS
    grep -vE 'port/swc/|swc_hud|third_party/munt|audio/mt32|gl_renderer|gl_functions|hires_|towns_font|screenshot|png\.c|hotas' "$OUT/files.txt" > "$OUT/f2" && mv "$OUT/f2" "$OUT/files.txt"
fi
: > "$OUT/fail.log"
while read -r f; do
    o=$OUT/$(echo "${f#../}" | tr / _).o
    case $f in *sound.c) [ $f = src/sound.c ] && C="g++ -x c++ -std=gnu++14 -Dix_system_new_sound=SdlNewWaveSound" || C="gcc -std=gnu11";; *.cpp) C="g++ -std=gnu++14 -fno-exceptions -fno-rtti";; *) C="gcc -std=gnu11";; esac
    $TC-$C -Wno-implicit-function-declaration -Wno-incompatible-pointer-types -Wno-return-mismatch $F -c $f -o $o 2> $o.err && rm $o.err || echo $f >> "$OUT/fail.log"
done < "$OUT/files.txt"
echo "$WHAT $O: files $(wc -l < $OUT/files.txt), failed $(wc -l < $OUT/fail.log)"; cat "$OUT/fail.log"
$TC-g++ -march=rv32imafc_zicsr_zifencei -mabi=ilp32f -nostartfiles -Wl,--gc-sections,-e,main,--unresolved-symbols=ignore-all,-Map=$OUT/trial.map $OUT/*.o -o $OUT/trial.elf 2> $OUT/link.err
$TC-size -A $OUT/trial.elf | grep -E '^\.(text|rodata|data|sdata|bss|sbss|eh_frame|gcc_except_table|init_array|srodata)'
$TC-nm -u $OUT/trial.elf 2>/dev/null | wc -l
