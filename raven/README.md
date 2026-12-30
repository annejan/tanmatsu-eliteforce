# The part under Raven's licence

`game.patch` has the port's changes to the single-player game code of Star Trek: Voyager - Elite Force, by Raven Software. It is **not** under
the GPL and not open source. It is under Raven's "Limited Use Software License Agreement": `LICENSE.txt` here, word for word. In short, and only
the text itself counts: free of charge, not for any commercial purpose, by electronic means only, only for use with the full version of the game,
with the agreement beside each copy, and all notices left in place.

The same holds for the two files that are made from that code:

- `efgame.plg`: the game itself, what the player sees of it, and the scripts
- `efui.plg`: the menus

They lie on the SD card as files of their own, as the original had `efgamex86.dll` and `efuix86.dll`. `LICENSE.txt` goes with every copy of them;
the build puts it beside them as `efgame-efui-LICENSE.txt`. The app itself is under the GPL and has none of the functions
of this code. To talk to the two files, its bridge (AwayTeamEF's `sp_bridge.cpp` and `sp_ui_bridge.cpp`, GPL) is compiled with ten headers of the
game code, which have types and numbers.

You need the full game. The app does not start without its data, which you make from your own copy (`tools/make-data.sh`), and it stops when a mission
of the full game is not in it.

## Making the source tree

Raven's code is not in this repository. It comes from [AwayTeamEF](https://github.com/marinohardin/AwayTeamEF), commit
575608033a03684f91718339219429f04f8825b3, folder `efgame`, which has it from
[Elite-Reinforce](https://github.com/kugelrund/Elite-Reinforce) and Raven's own release. `tools/getengine.sh` fetches it:

    tools/getengine.sh

It puts the sources as they are in `upstream/efgame`, and with `game.patch` in `upstream/cut_efgame`. `tools/patches.sh` writes
`game.patch` again after a change. It has no context lines, so it holds no more of Raven's lines than those that change.

## Which text

The agreement comes with the sources as a Word file. AwayTeamEF's is dated January 11, 2000, and Elite-Reinforce's November 21, 2002. The words are
the same but for that date. `LICENSE.txt` is the one of 2002, as plain text.

## What is in the modules besides Raven's code

- Changes by the authors of Elite-Reinforce, VoyagerSP-Android and AwayTeamEF, who give them out under Raven's agreement. This is so for the small
  headers in `efgame/android` too, which stand in for those of Windows.
- `src/speedrun/strafe_helper`: Mozilla Public License 2.0. Its source is in the trees named above; this port does not change it.
- Not in them: `src/speedrun/overbounce_prediction` of Elite-Reinforce, which has no licence of its own. This port does not fetch it, and `game.patch` takes out its use.
- `components/modules/module_head.c`, `module_head.h` and `ef_math.hpp` of this repository: MIT.
- Pieces of the compiler's C++ library that are made in place (templates): GPL 3 with the GCC Runtime Library Exception.
