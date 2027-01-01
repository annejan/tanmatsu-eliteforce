# Elite Force for the Tanmatsu

The single-player campaign of Star Trek: Voyager - Elite Force (Raven Software, 2000) on the
[Tanmatsu](https://tanmatsu.cloud) badge (ESP32-P4, 32 MB PSRAM, 800x480, no graphics chip). The engine is that of
[AwayTeamEF](https://github.com/marinohardin/AwayTeamEF), which comes from ioquake3. The badge draws every picture in
software, at 400x240 shown twice as large.

**You need your own copy of the full game**, for example from [GOG](https://www.gog.com/en/game/star_trek_voyager_elite_force).
No file of the game is in this repository or in the app, and the app does not start without the full game.

**Two licences.** The app is free software under the GPL. The game code in `efgame.plg` and `efui.plg` is Raven Software's and
is **not** free software: it is under Raven's own agreement. See [Licence](#licence).

## What works

- All missions of the campaign, the holodeck and the tour of the ship from the expansion pack, in English, with speech, music and sound.
- Saving and loading, by the menu and by a key.
- The badge's own keys, a USB mouse and a USB gamepad. Every menu works with the keys alone and with a gamepad alone.
- Not there: the films between the missions (the game goes on without them), multiplayer ("Holomatch"), German and French.

Measured on the badge on 30 December 2026, by script, with a test build that differs from 0.1.0 in the check for the full game, in
a display for speedrunners that was taken out, and in the texts of two messages:

| Mission | Load | Pictures a second, median | In the slowest tenth | Lowest free memory |
|---|---|---|---|---|
| `borg1`, the first | 10.8 s | 15.3 | 10.1 | 4.8 MB |
| `stasis2`, the one that needs the most memory | 8.7 s | 13.9 | 8.8 | 2.4 MB |
| `borg3` | 9.0 s | 20.5 | 11.9 | 3.8 MB |
| `voy16` | 8.6 s | 14.7 | 8.8 | 4.6 MB |

A saved game loads in about 10 seconds, as its mission is loaded again.

On a PC the same engine, with the badge's limits for memory, loaded all 66 maps and made every change of level that the maps
name. **On the badge most missions were not played**, and nobody has played the campaign to its end there.

When the picture is slow, the game takes one step of a tenth of a second in place of two of a twentieth. In a fight, an enemy may
react up to a twentieth of a second later or earlier than on a PC.

## Files of the game

The badge has no room to unpack the game's textures, sounds and the movements of the crew. So its paks are converted once on a PC,
from the paks of your own copy:

```
sudo apt install git patch python3 gcc-multilib g++-multilib     # Debian, Ubuntu, or WSL on Windows
git clone --recurse-submodules https://github.com/annejan/tanmatsu-eliteforce
cd tanmatsu-eliteforce
tools/make-data.sh "/path/to/Elite Force/BaseEF" out
```

- It needs Linux on an x86 processor, about 2 GB on the disk, and about 5 minutes. It fetches the source of the engine, builds it for the
  PC, loads every mission once without a window, and writes the paks. The game's own files are only read.
- `BaseEF` is the folder with `pak0.pk3`, `pak1.pk3` and `pak2.pk3` of the installed game. `pak3.pk3` is of the expansion pack:
  GOG's edition has it. Without it the tour of the ship and some rooms of the holodeck are missing (made that way
  once, not played).
- Tested with GOG's edition on openSUSE. Not tested: other editions, WSL.

Then copy the folder `out/BaseEF` to the folder `eliteforce` on the SD card, best with a card reader:

```
/sd/eliteforce/BaseEF/pak0.pk3       five missions, 113 MB
/sd/eliteforce/BaseEF/pak1.pk3       the menus, 11 MB
/sd/eliteforce/BaseEF/pak2.pk3       all other missions, speech and music, 540 MB
/sd/eliteforce/BaseEF/save/          made by the app: your saved games
```

The app names what is missing. These files are made from the game, so they are for you alone: do not pass them on.

## Install

The app is three files that belong together. The two `.plg` files are linked against one build of the app, and the app refuses
those of another build.

- `eliteforce.bin`: the app
- `efgame.plg`: the game itself
- `efui.plg`: the menus
- `efgame-efui-LICENSE.txt`: Raven's agreement, which has to stay with the two

Installed from the app repository, they are in the app's own folder, and there is nothing to copy but the paks. By hand: put the
two `.plg` files and the text in `/sd/eliteforce/`.

## Controls

A new game begins with the story in rolling text (65 seconds) and a scene on the Borg ship (37 seconds). F, down on the
gamepad's cross, or two clicks of the left mouse button skip both.

| | Badge or USB keyboard | USB gamepad | USB mouse |
|---|---|---|---|
| Walk | W A S D | left stick | |
| Look, turn | arrows | right stick | move |
| Fire, second way to fire | Ctrl or Enter, Alt | right trigger, left trigger | left, right |
| Jump, crouch | Space, C (hold) | A, B | |
| Use: doors, terminals, people | E | X | |
| Weapon | Q and R, or 1 to 9 | L1, R1, or left and right on the cross | |
| Zoom, again to stop | Z | up on the cross | middle |
| Look straight ahead, walk slowly | X, Shift | press the right stick, the left stick | |
| What the mission asks of you | Tab | Y or Back | |
| Skip a scene | F | down on the cross | two clicks |
| Quick save, quick load | F5 (blue cloud), F6 (purple diamond) | in the menu | |
| Menu | Esc | Start | |
| Volume | the volume keys | | |
| In the menus: choose, press, back | arrows, Enter, Esc | cross, A, B | move, left |

Keys and speeds can be changed under **Configure**; "Default settings" there brings these keys back. In the list of saved games,
press the chosen line a second time to load it. The sound starts at the launcher's volume each time; a change in the game holds
until you leave it. The power button goes back to the launcher at once, without a save.
Saves of the PC game do not fit.

## Build

You need ESP-IDF 6.1.1.

```
git clone --recurse-submodules https://github.com/annejan/tanmatsu-eliteforce
cd tanmatsu-eliteforce
tools/getengine.sh               # the sources of the engine and of the game code, with the changes of patches/ and raven/
make release DEVICE=tanmatsu     # dist/: the app, the two .plg files and Raven's agreement
```

`make build DEVICE=tanmatsu` makes the build for tests, with a log in `/sd/eliteforce/log.txt` and runs by script
(`tools/tour.txt`). `NOTES.md` has the measurements, how the memory was cut from about 41 MB to what fits, and the tools.

## Licence

There are two, and they are kept apart:

- **The app** (`eliteforce.bin`) and everything in this repository that is not named below: GPL. The engine is under version 2 or
  later, some of this port under version 3 or later, and so the app as a whole.
- **The game code** (`efgame.plg`, `efui.plg`, made from Raven's source, and `raven/game.patch` with this port's changes to it):
  Raven Software's "Limited Use Software License Agreement". Its full text is in [`raven/LICENSE.txt`](raven/LICENSE.txt), and it
  comes with every copy of the two files. It is not an open source licence.

What that agreement says about copies, in short; only the text itself counts:

- They are free of charge and for non-commercial purposes only. No one may sell or rent them.
- They are passed on by electronic means only, with the agreement beside each copy.
- Changes to the game code are for use with the full version of the game only. So the app looks for all missions of the full game,
  and stops when one is missing.

Raven's code itself is not in this repository: `tools/getengine.sh` fetches it from AwayTeamEF. The app loads the two files from
the SD card, as the original program loaded `efgamex86.dll` and `efuix86.dll`. [`LICENSE.md`](LICENSE.md) has the table of all
parts, and `metadata/LICENSE` every text. AwayTeamEF gives out its engine and the game code in the same way, both licences named.

The icon is drawn by `tools/mkicon.py` and has no artwork of the game. Star Trek, Voyager and Elite Force are trademarks of their
owners. This project has no connection with them, and it is not made or approved by Raven Software.
