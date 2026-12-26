# Scout: Wing Commander 1 (wc1-re) on the Tanmatsu

**Verdict: go, with cuts.** The SDL2 port of wc1-re needs no assembly, draws 320x200 in 8 bits itself, and
fits in memory and in an ordinary app with much room to spare. A typical flight frame costs 0.2 to 1.8 million
host instructions: 1 to 7 ms of the 50 ms that the game's 20 frames a second allow (estimate from a
measured count). One part does not fit as it is: the AdLib emulation (ymfm) needs 0.9 to 1.6 seconds of
processor time for each second of sound (estimate). With DOSBox's DBOPL core in its place, tried here on the PC,
that falls to 0.15 to 0.37 seconds.

The cuts are parts nobody misses on the badge: ymfm, the MT-32, Super Wing Commander, the OpenGL renderer,
FM Towns, the launcher, network play and flight-stick panels. No part of the original game has to go.

Scouted 2026-12-26 on a PC only. Nothing ran on the badge. No port code exists.
Engine: `neuromancer/wc1-re` at `0534cfb3430fbc65cdc66d709b8efce4c76d52b7` (2026-12-24), a git-ignored clone in
`upstream/` without changes. Game: the owner's GOG 35th anniversary edition, unpacked as an archive into
`gamedata/` (git-ignored). No program in it was run.

Words used: **measured** = counted in a run or by a tool here; **read** = read in code or text; **estimate** =
worked out from the other two.

**Rate used for time: 4.0 ms a million host instructions**, measured on the badge for PicoDrive, an emulator
core in plain C. All times below are therefore estimates. The counts are from a 32-bit x86 build (SSE2), which
needs somewhat more instructions than the 64-bit build (a quiet frame: 0.15 against 0.12 million). Code that
waits for PSRAM can be slower than this rate.

## 1. Assembly and other PC dependencies

- The SDL2 port (`make modern`) uses **no assembly**. `src/screens_portable.inc` has C versions of the drawing
  routines the game calls, `src/globals.c` their tables, and `ix_dspv_mix` in `src/ix/dspv.cpp` replaces
  `src/ix/dspmix.asm` (read). It links and runs as x86-64 and as i386, and all 112 files of the cut set
  compile for RV32 (measured).
- About 34 routines of `raster.asm` have no C version (picture decoders, encoding, dissolve, scroll). Nothing
  in the port calls them (read; the link confirms it).
- For the byte-exact rebuild of `WC1.EXE` only: `src/*.asm`, Visual C++ 4.20, UASM and wibo. The game's C files
  are shared; port changes are under `#ifdef SDL_PORT`. The port's own code is in `src/port/`, with stand-ins
  for the Win32 types and calls in `src/port/platform/` (read).
- Every picture goes through one function, `SdlPresentIndexedFrame(pixels, palette)` in
  `src/port/graphics/video.c`: the place for the PPA.

## 2. Memory

Heap peak in the 32-bit build, with SDL's own allocations included (measured):

| Scene | DOS data | Kilrathi Saga data |
|---|---|---|
| Title, simulator, barracks | 2.94 to 3.26 MB | 2.76 to 2.81 MB |
| Briefing | 3.81 MB (highest seen) | 3.25 MB |
| Bar, conversation, medals | 3.24 to 3.67 MB | 3.01 MB (bar only) |
| Mission | 2.83 to 3.34 MB (first mission and 8 later ones) | 3.15 and 3.68 MB (2 missions) |

- Static data, RV32, cut build: 2.57 MB of `.bss` and 28 KB of `.data` (measured). Large parts:
  a 1 MB sprite buffer, 256 KB of audio blocks, 256 KB of ARGB picture (not needed with the PPA), 235 KB for
  FM Towns.
- Total about **6.5 MB** of the 21 to 25 MB (estimate).
- Each visit to the kill board leaves 66,904 bytes allocated (measured in 5 visits). Harmless here.

## 3. Processor

Million host instructions a flight frame, without the present (measured; 8 DOS missions of 110 s, up to 7
ships and 58 objects; the ranges are over the missions):

| View | Median | 99% of frames under | Highest | Time of the highest (estimate) |
|---|---|---|---|---|
| Cockpit | 0.18 to 0.59 | 0.84 to 2.0 | 4.3 | 17 ms |
| Chase (F5) | 0.68 to 1.8 | up to 6.4 | 9.2 | 37 ms |
| Battle (F6) | 0.48 to 1.4 | up to 2.1 | 5.7 | 23 ms |

A Saga mission (s5m1): median 0.62, 99% under 2.2, highest 6.1. The autopilot sequence is counted as one frame
of 58 to 77 million; it is a short film of many pictures.

Drawing is the cost: the simulation takes 0.01 to 0.05 and the cockpit 0.04 million. In a 64-bit callgrind run
two functions, `RotateRLEImage` (40%) and `DrawRLEImage` (19%), took most of the main thread.

Scenes (measured count, estimated time):

| Scene | Million a picture | Pictures a second | Share of a core |
|---|---|---|---|
| Conversation, briefing with a talking face | 6.3 | 16 | about 40% |
| Medals | 5.5 | 9 | about 20% |
| Intro | 0.7 to 2.0, peaks 9 to 14 | | peaks 36 to 56 ms |
| Room loads | 20.7, once | | about 0.1 s, plus the card |

**Double precision.** Fixed-point multiply, divide, sine, cosine, arc cosine and roots in `src/mathfp.c` go
through `double`. A flight frame makes about 420 multiplies, 128 divides, 8 sines, 8 cosines and 10 arc
cosines (measured, s13m3). In software on the P4 that is about 1 to 2 ms a frame (estimate): not a blocker, and
easy to remove. An integer multiply `(int64_t)a*b/256` and a single-precision divide gave the same result as
the original in 71 and about 100 million random cases, without one difference (measured on the PC).

**Waiting.** The menus lean on the monitor's refresh: with no refresh to wait for they present about 950
pictures a second. Name entry and the quit prompt spin without a pause. Both need a wait in the port.

## 4. Code size and libraries

RV32 trial link, `-march=rv32imafc`, without SDL, ESP-IDF and LZO (measured):

| Build | Code | Constants | `.bss` |
|---|---|---|---|
| Cut, `-Os` | 430 KB | 60 KB | 2.57 MB |
| Cut, `-O2` | 515 KB | 64 KB | 2.57 MB |
| Everything, `-Os` (one MT-32 file failed) | 838 KB | 447 KB | 4.17 MB |

An ordinary app is enough; no plugin.

- The cut build names about 150 SDL functions. Most are for windows, sticks and gamepads and can be stubs. Real
  ones: events, keyboard and mouse state, one audio device, threads, semaphores, mutexes, conditions, atomics,
  timers, `SDL_LoadWAV_RW` with format conversion, and `SDL_RWops`.
- From the C library: `opendir`/`readdir` for file names in any case, `chdir` and relative paths (the badge's
  VFS has no `chdir`: wrap the opens), `open`, `lseek`, `fstat`, stdio.
- LZO (GPL-2.0-or-later) is needed only for the Saga's streams.
- C++ is small: `debug.cpp`, `pilot.cpp`, `src/ix/`, the OriginFX player. There is no ImGui. The launcher is
  Slint, in Rust, and is not part of `make modern`.

## 5. Sound

| Path | Million host instructions a second of sound (measured) | Processor time a second (estimate) |
|---|---|---|
| DOS data, OriginFX player on ymfm, 22050 Hz (upstream) | median 226 to 332, highest 406 | 0.9 to 1.3 s, highest 1.6 s |
| The same player on DOSBox's DBOPL | median 37 and 58 (2 missions), highest 93 | 0.15 to 0.23 s, highest 0.37 s |
| Saga data, WAV effects and streamed music | median 1.1 to 3.3, highest 9.6 | under 0.04 s |

- The DOS game's music and effects both play on the emulated AdLib. Upstream runs a second chip for stereo and
  separate players for music and effects. One chip a player makes it cheaper again.
- With DBOPL the loudness over 60 s follows ymfm closely (measured in 5 s steps, within about 40%; the two runs
  were not the same fight). **Nobody has listened to it.**
- The Saga's music plays from `STREAMS/MISSION.STR`: 4.4 MB read in 45 s, about 100 KB/s (measured). The streams
  are 137 MB on the card, against 7 MB for the whole DOS game.
- MT-32: out of scope, and left out of the cut build.

## 6. Licence (facts only; the owner decides)

- `LICENSE` is GPL-3.0. The README calls the project a source reconstruction; the Windows build reproduces the
  1996 retail `WC1.EXE` byte for byte. `AGENTS.md` says original names come from strings in the binary and that
  `raster.asm` was extracted from the retail executable.
- The README says OpenAI Codex and Anthropic Claude were used in the reconstruction, and thanks Origin and EA.
  I found no statement that EA gave permission.
- The project contains no game data.
- Parts: ymfm BSD-3-Clause, LZO GPL-2.0-or-later, munt LGPL-2.1-or-later, WCDX and WCAT fixes MIT, hi-res fonts
  CC BY 4.0. DBOPL is GPL-2.0-or-later, which goes with GPL-3.0.

## 7. Input

**The badge's keyboard alone is enough**; no mouse or pad is needed (read, and used in scripted runs).

- Flight: arrows steer; `,` and `.` roll; Shift turns at the full rate; `=` `-` `\` Backspace set the speed; Tab
  afterburner; Space guns; Enter missile; G, W, T, L choose gun, missile, target, lock; N map; A autopilot; C and
  digits talk; B, H orders; D damage; Ctrl+E eject; P pause.
- F1 to F6 are the four cockpit views, chase and battle, and exist on the badge. **F7 to F9** (tactical, missile
  camera, other ships) need other keys. Upstream has a key map (`keymap_actions.h`).
- Diagonals are on Home, End, Page Up and Page Down. The badge has none; whether two arrows together steer
  diagonally was not tested.
- Rooms and menus: the arrows move the pointer, Enter or Space clicks (`MoveMenuPointerFromKeyboard`,
  `src/disk.c:551`).
- A mouse steers and works in the rooms, but communication, the map and the autopilot are on keys. A pad has its
  own mode upstream; whether it alone is enough was not tested.

## Did it run?

Yes. Scripts flew 8 DOS missions and 2 Saga missions, and went through title, simulator, bar, a conversation,
kill board, barracks, medals and the briefing. I looked at the pictures of both editions: cockpit, side, rear,
chase and battle views, messages, asteroids and scenes were drawn correctly.

## Plan for a port

**Nearest sibling: `~/Projects/tanmatsu-tyrian`** for the frame: a C engine, 320x200 in 8 bits, SDL shim,
tanmatsu-port-kit, OPL sound. **`~/Projects/tanmatsu-fodder`** (GPL-3.0, released) for the package and licence
files. DBOPL from `~/Projects/tanmatsu-rr/components/dbopl` or `~/Projects/tanmatsu-openttd/components/dbopl`.

1. Scaffold from Tyrian; wc1-re as a pinned submodule, unchanged; the cut file list from `scout/rv32-objects.sh`.
2. The SDL shim: events, keys, threads, timer, and `SdlPresentIndexedFrame` through a colour table to
   `tpk_display`. The present waits for the refresh; the spinning waits get a pause.
3. DOS data first (7 MB). A screen that names the missing file. Sound off until the first mission flies.
4. Swap `ymfm_opl.h` for a DBOPL shim, as `scout/dbopl-shim/` does. The mixer on the second core. Compare the
   sound with ymfm on the PC, and let the owner listen, before any tuning.
5. Replace the `double` helpers in `mathfp.c`, checked against the originals on the PC. Profile before touching
   `RotateRLEImage`.
6. Keys for F7 to F9, saves, then Secret Missions 1 and 2. The Saga data after that, if wanted.

## Risks

1. **AdLib sound.** The DBOPL cost is a PC count and its sound is unheard. Fallback: one chip in mono, or
   the Saga data.
2. **PSRAM.** The rate comes from an emulator core that runs largely from internal RAM. Sprite drawing reads PSRAM.
   Even three times slower, a median chase frame fits in 50 ms; its rare peaks would not.
3. **Licence.** The source is reconstructed from the retail program. Decide about publishing before the release
   work, not after.
4. **A young upstream**: more than 1000 commits, still moving. Pin it.
5. **Waits.** There may be more loops that spin than the ones found; on the badge they starve other tasks.

## Not verified

Anything on the badge; the sound by ear; a whole mission from launch to landing; Secret Missions data; saving
and loading; pad only; card reading times.

## How to repeat

`scout/build-host.sh 32` builds the measuring program, `scout/build-dbopl.sh` the one with DBOPL,
`scout/missions.sh` flies missions, `scout/stats.py` and `scout/presents.py` make the tables,
`scout/rv32-objects.sh cut -Os` the sizes. `scout/hook.c` has the counting and the scripted keys. The build
scripts need a folder `SCRATCH` with a static 32-bit SDL 2.32.10 (dummy drivers only) and LZO 2.10.
