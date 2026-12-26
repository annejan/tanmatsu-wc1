# Notes: Wing Commander 1 on the Tanmatsu

`SCOUT.md` has the scout of 2026-12-26 and its numbers. This file has the port.

## How it is built

- The engine is wc1-re at 0534cfb, unchanged (`components/wc1/wc1-re`). `components/wc1/sources.cmake` lists what is built and changes a copy of `mathfp.c`: the 8.8 product in integers, the quotient in single precision. `build-host/mathfp_test` compares both with the original sums.
- No SDL is built. `port/wc_sdl.c` has the SDL calls that the engine makes; nine files of SDL (hints, rwops, strings) and its headers come from the SDL submodule.
- `port/wc_video.c` stands in for upstream's `video.c`: 320x200 with a palette to RGB565, then the PPA with a pixel aspect of 1.2. Outside flight a picture waits for the next 60 Hz tick, because many of the game's loops have no other pace.
- `port/wc_files.c` stands in for `compat.c`. The game's folder is read only; `*.WLD` and `j.cal` go to `saves/`, with a copy of the game's own file the first time.
- Sound: DOSBox's DBOPL behind the small class that upstream expects of ymfm (`port/opl/ymfm_opl.h`), 22050 Hz, on core 1.
- `port/wc_game.c` wraps five engine functions with the linker: waits that spin, `exit`, the clock reads of a frame (for the measurement), and the audio start.
- Core 0 has the game, core 1 the mixer, input and the panel.

## Tests

- `args.txt` in `/sd/wc1`: one option of the engine on each line. `Origin`, `s5`, `m1`, `l`, `-k` starts a mission directly.
- `script.txt`: input with nobody there (`port/wc_script.c`). Such a run writes `flight.csv` (each frame of flight) and `test-record.txt`, takes `shotNNN.raw` and leaves at `end`. It skips the start menu.
- `tools/flight_report.py flight.csv` sums it up. On a PC, `WC_COUNT=1` puts thousands of instructions in it in place of microseconds. The engine's random numbers are the same in each run, so a run on the PC and one on the badge fly the same fight.
- A PC build with `-DSANITIZE=ON` flew three missions, a new campaign up to the first mission and the start of Secret Missions 2 with no report.

## Input

The engine itself turns held arrows into a stick: 0 to 8 or 9 of 9 in 0.3 s, both axes at once, and back to 0 when the key goes up (measured with the steering columns of `flight.csv`). The port adds nothing in flight. Outside flight the arrows move the pointer.

## Lessons for the skill

- The sound chip can cost more than the game: ymfm's YM3812 took 226 to 332 million host instructions a second of sound (two stereo chips, 22050 Hz output), the flight itself about 4 to 36. Measure the audio thread on its own in a scout. Source: `SCOUT.md` 3 and 5. Badge: no. Belongs: choosing.md, audio.md.
- DOSBox's DBOPL in place of ymfm behind the same small class (`write`, `generate`, `reset`, `sample_rate`) cut one game's sound from 309 to 58 million host instructions a second. It took 20 lines, and upstream stayed unchanged. Source: `scout/dbopl-shim/ymfm_opl.h`. Badge: no. Belongs: audio.md.
- The DBOPL copy in tanmatsu-rr writes two values a sample from `GenerateBlock2` also in OPL2 mode, and needs `DBOPL::InitTables()` first. A mono-sized buffer overwrites the chip and ends in a division by zero in `ForwardLFO`. Source: `tanmatsu-rr/components/dbopl/dosbox/dbopl.cpp:1260`. Badge: no. Belongs: audio.md.
- An 8.8 fixed-point multiply written through `double` equals `(int64_t)a*b/256`: 71 million random cases, no difference. The divide equals a single-precision one. Test such helpers this way before replacing them. Source: `SCOUT.md` 3. Badge: no. Belongs: symptoms/6-slow.md.
- An engine that times itself gives a scout its frame split for free: wrap its performance-counter call with `-Wl,--wrap` and count instructions with `perf_event_open` there. Source: `scout/hook.c`. Badge: no. Belongs: choosing.md.
- A static SDL2 with only the dummy drivers makes a 32-bit PC build possible on a machine without 32-bit desktop libraries, so heap sizes need no pointer correction. Source: `scout/build-host.sh`. Badge: no. Belongs: choosing.md.
- Run a PC engine with the dummy video driver and count presents a second: about 950 in a menu means that the engine relies on the monitor's refresh, and the port's present must block. Look for spinning key waits too. Source: `SCOUT.md` 3. Badge: no. Belongs: display.md.
- A developer option that starts a mission directly can skip set-up of the input: here the first key was lost until the harness set `bKeyEventQueueEnabled`. Check a normal start as well. Source: `scout/hook.c`. Badge: no. Belongs: diagnostics.md.
- `make -n -B` gives the full list of compiled sources; a log of a partial build does not. Source: `scout/files.txt`. Badge: no. Belongs: choosing.md.
- ESP-IDF's `pthread_cond_timedwait` measures against `gettimeofday` and ignores `pthread_condattr_setclock(CLOCK_MONOTONIC)`: each wait ends at once. A timer thread at priority 11 then took core 1 for itself: "Loading..." stayed on the panel, no sound, no log lines, while the game flew on core 0. Signs: every other task of core 1 is "ready" in the stall report, and pictures saved by the game's own thread are right. Use CLOCK_REALTIME there, or FreeRTOS calls. Source: `esp-idf/components/pthread/pthread_cond_var.c:116`, first badge run. Badge: yes. Belongs: symptoms/1-starts.md, threads.
- After a card session, list the folder on the badge and compare it with the source: one of 85 files was missing although the copy had been compared on the laptop. `tools/compare_tree.py` does it by name and size (the launcher has no CRC for files on the card). Badge: yes. Belongs: sdcard.md.
- A script and a fixed seed make a PC run and a badge run the same flight: count instructions a frame on the PC (`WC_COUNT=1`), milliseconds on the badge, and compare frame by frame. Source: `tools/flight_report.py`. Badge: planned. Belongs: diagnostics.md.
