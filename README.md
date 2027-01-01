# Wing Commander for Tanmatsu

The space combat game Wing Commander (Origin Systems, 1990), with The Secret
Missions 1 and 2, on the [Tanmatsu](https://tanmatsu.cloud) badge (ESP32-P4,
800x480, no GPU). The engine is
[wc1-re](https://github.com/neuromancer/wc1-re).

**Status:** 0.1.1. Played by hand on the badge: missions flown, a campaign
saved and loaded. It flies at the game's own 20 pictures a second, with sound.

You need your own copy of the game. The app and this repository contain no
game data.

## Game data

The app reads the DOS version. Copy these into the folder `/wc1` on the SD
card:

- the folder `GAMEDAT`
- `WC.EXE` and `WINGCMDR.CFG`

*Wing Commander I: 35th Anniversary Edition* from GOG has the DOS version with
both Secret Missions. Install it on a PC, or unpack the installer with
`innoextract setup_wing_commander*.exe`, and take the DOS version's folder.
The Kilrathi Saga version in the same package does not work with this app.

When a file is missing, the app says which one and goes back to the
launcher.

Saved games and settings go into `/wc1/saves`. To keep them, copy that
folder. Your copy of the game stays as it is.

## Start

A menu asks which campaign to fly: Vega, The Secret Missions, or The Secret
Missions 2. It shows those that are on the card. It has two options:

- **Autosave** (on): the game saves in place 8 when a campaign starts and
  after each mission.
- **Smooth flight** (off): draws pictures between the game's own 20 a second.
  The badge showed 54 to 59 a second in the cockpit view.

## Keys

On the *Tiger's Claw* and in menus:

| Key | Does |
|---|---|
| Arrows | move the pointer; hold one to go faster |
| Enter or Space | choose |
| Esc | skip a scene, go back |

In flight:

| Key | Does |
|---|---|
| Arrows | steer; hold to turn harder |
| Shift | full turn rate |
| `,` `.` | roll |
| `=` `-` | faster, slower |
| `\` Backspace | full speed, stop |
| Tab | afterburner |
| Space, Enter | fire guns, fire missile |
| G, W | next gun, next missile |
| T, L | next target, lock target |
| A | autopilot |
| N | navigation map |
| C | radio |
| B, H | order: break and attack, form on wing |
| D | damage display |
| F1 to F4 | view front, left, right, rear |
| F5, F6 | chase view, battle view |
| Fn + F1, F2, F3 | F7 to F9: tactical view, missile camera, other ships |
| `[` `]` | game speed |
| P or Esc | pause |
| Ctrl + M, Ctrl + S | music, sound effects on or off |
| Ctrl + E | eject |
| Volume keys | volume; the game starts at the launcher's |
| Power button | leave the game |

A mission ends when you land on the *Tiger's Claw*, eject or die. The power
button leaves at any time, but does not save a mission.

| USB gamepad | Does in flight |
|---|---|
| Left stick | steer |
| Right stick | roll, speed |
| A or right trigger | fire guns |
| B or left trigger | fire missile |
| X, Y | afterburner, next target |
| LB, RB | next gun, next missile |
| D-pad up, down, left, right | full speed, stop, radio, lock target |
| Stick buttons | navigation map, autopilot |
| Back, Start | change the view, pause |

A USB keyboard and a USB mouse work too.

## Build

```
git clone https://github.com/annejan/tanmatsu-wc1
cd tanmatsu-wc1
make submodules                # not --recursive: wc1-re has large ones
make badgelink                 # once: the upload tool
make build DEVICE=tanmatsu
make install DEVICE=tanmatsu   # over badgelink, with the launcher running
```

ESP-IDF v6.0.2. `RELEASE=1` builds without log and console. The engine is an
unchanged submodule; `components/wc1/sources.cmake` says what is built of it
and which lines the build changes in a copy. `components/wc1/port` stands in
for SDL 2.

`host/` builds the same engine and port for a PC without a window: input comes
from a script, pictures and sound go to files. `NOTES.md` has the decisions
and the measurements.

## Origin

wc1-re describes itself as a source reconstruction of the program of *Wing
Commander: The Kilrathi Saga* (1996), with a port to SDL 2. Its README says
that the rebuilt program matches the original byte for byte, that it includes
no original game data, and that OpenAI Codex and Anthropic Claude were used
during the reconstruction. It is published under the GPL, version 3.

This port was made with Anthropic Claude.

## Licence

GPL-3.0-only as a whole. `LICENSE` lists the parts.

Wing Commander is a trademark of its owner. This port is not made, endorsed
or supported by the owners of the game or by the wc1-re developers.
