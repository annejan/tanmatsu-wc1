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
- `tests/chase/` has both files for the measurement: mission s5 m1, chase view from 14 to 52 s, battle view to 72 s.
- `tests/chase/pc-instructions.csv` is that run on a PC (32 bit, counted). `tools/flight_report.py --rate tests/chase/pc-instructions.csv flight.csv` gives the badge's milliseconds for a million instructions, frame by frame.
- `tools/flight_report.py flight.csv` sums one run up. On a PC, `WC_COUNT=1` puts thousands of instructions in it in place of microseconds. A scripted run has the same random numbers each time, on the PC and on the badge (`__wrap_rand` in `wc_game.c`). The engine seeds them from the clock: without this, two runs of the same script had a median of 0.53 and 1.52 million instructions in the battle view.
- A PC build with `-DSANITIZE=ON` flew three missions, a new campaign up to the first mission and the start of Secret Missions 2 with no report.

## Measured on the badge (26 December 2026, build 4785724)

Mission s5 m1 by script, debug build, about 5 ships and an asteroid field. Milliseconds a frame without the wait; the game's frame is 50 ms:

| View | Median | 99% under | Highest | Simulation (median) | Drawing (median) |
|---|---|---|---|---|---|
| Cockpit | 4.8 | 14.1 | 83 | 2.0 | 1.4 |
| Chase | 13.1 | 20.5 | 56 | 6.4 | 6.1 |
| Battle | 13.8 | 19.4 | 25 | 5.2 | 7.5 |

- 19 to 20 frames a second. A picture takes 1.9 ms more to convert. The sound takes 145 to 237 ms of core 1 a second, worst block 10.3 ms, none late.
- Against the counts on the PC the drawing took 4.3 to 5.0 ms for a million instructions, near PicoDrive's 4.0, and the simulation 53 to 77. Frame by frame only the first 32 chase frames are the same fight (7.5 ms a million, median). After that the two runs go apart.
- The simulation is dear because of `Vector_magnitude`: `sqrt` in double precision, which the P4 does in software one bit at a time. The profile has 678 of the 1662 samples outside the wait there. An integer square root could take some 4 ms off a chase frame (estimate). Not done: nothing needs it at 20 frames a second.
- Release build, new campaign from the title through the simulator, the bar, a save, the briefing and into the first mission, with Smooth flight: right in every picture, 54 to 59 pictures a second in the cockpit view. PSRAM 25.9 MB free at the least, 73 KB of the game's stack never used.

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
- ESP-IDF v6.0.2: `pthread_cond_timedwait` measures against `gettimeofday` (`components/pthread/pthread_cond_var.c:116`, returns ETIMEDOUT at line 135 when the time is past). `pthread_condattr_setclock` only logs "not yet supported!" and returns 0 (lines 212 to 216), and `pthread_cond_init` ignores the attributes (line 218). So a wait until a CLOCK_MONOTONIC time never sleeps. A timer thread at priority 11 took core 1 for itself that way: "Loading..." stayed on the panel, with no sound and no log lines, while the game flew on core 0. Signs: every other task of core 1 is "ready" in the stall report, and pictures that the game's own thread saves are right. Use CLOCK_REALTIME, after the RTC has set the clock. Badge: yes, fault and fix. Belongs: symptoms/1-starts.md, threads.
- Give the PC build ESP-IDF's rules for condition variables with `--wrap` (`host/idf_cond.c`): the same fault then ends the PC run with a message. Badge: no. Belongs: diagnostics.md.
- The port kit's log and heartbeat tasks run on core 1 at priority 3 and 2: a busy task there silences the log just when it is needed. This port puts them on core 0 above the game (`sdkconfigs/general`). The stall record keeps 16 tasks by default, and this app has more: the game's own task was not in it. Set `CONFIG_TPK_CRASHLOG_STALL_TASKS` to 28. Badge: the fault yes, the fix not yet. Belongs: port kit, diagnostics.md.
- After a card session, list the folder on the badge and compare it with the source: one of 85 files was missing although the copy had been compared on the laptop. `tools/compare_tree.py` does it by name and size (the launcher has no CRC for files on the card). Badge: yes. Belongs: sdcard.md.
- A run that compares PC and badge needs its own random generator, not only a fixed seed: the game seeds from the clock, and glibc and picolibc have different generators. Three PC runs with equal counts proved nothing: they had started in the same second. Source: `__wrap_rand` in `components/wc1/port/wc_game.c`, `tools/flight_report.py`. Badge: no. Belongs: diagnostics.md.
- One rate from host instructions to badge time hides the maths library: in one game the drawing took 4.3 to 5.0 ms a million and the simulation 53 to 77, because the PC does a double `sqrt` in one instruction and the P4 in a software loop. Count calls of `sqrt`, `sin` and division in double on their own in a scout. Source: "Measured on the badge" in this file. Badge: yes. Belongs: choosing.md, symptoms/6-slow.md.
- Try the first `make` target of the README in a fresh clone before publishing. An `include port-kit/port-kit.mk` in the Makefile made `make submodules`, which gets that file, fail; `-include` works. Badge: no. Belongs: release checklist, scaffold.md.
