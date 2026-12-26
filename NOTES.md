# Notes: Wing Commander 1 on the Tanmatsu

State on 2026-12-26: scouted on the PC, verdict in `SCOUT.md`. No port code. Nothing ran on the badge.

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
