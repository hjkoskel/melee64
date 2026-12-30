# MELEE64 and UQM64

Ports of [The Ur-Quan Masters](https://sourceforge.net/projects/sc2/)
(the open source release of Star Control II) to the **Commodore 64**
(PAL):

- **UQM64**: the whole adventure (hyperspace, solar systems, planets
  and the lander, the starbase, conversations, campaign battles, the
  intro and the ending, saved games) and SuperMelee, on two 1581 disk
  images, plus a save disk. Work in progress: see [`C64FULLUQMPORT.md`](C64FULLUQMPORT.md).
- **MELEE64**: SuperMelee alone, on one 1541 disk image (below).

Made by **Henri Koskela**, based on The Ur-Quan Masters (UQM) by Toys for
Bob, Inc. and the UQM team: the game's rules, the battle physics, the
ships, the computer player's ideas, the dialogue, the graphics, sounds
and music all come from UQM's code and content, rewritten and converted
for the C64.

## UQM64: compile and run in VICE

### What you need

- [cc65](https://cc65.github.io/) 2.18 (`cl65`, `ld65`, `ca65`)
- GNU make, a host C compiler (gcc or clang: the build compiles host
  tools and runs UQM's dialogue scripts on the host to extract the
  texts), Python 3, git
- [VICE](https://vice-emu.sourceforge.io/) 3.x: `c1541` writes the disk
  images, `x64sc` runs the game (tested with VICE 3.10)
- The UQM source tree, cloned into `uqm/` next to `c64/` (git ignores
  it). The dialogue scripts, texts and music are read from it at build
  time:

      git clone https://github.com/davidben/uqm uqm

  (tested with its commit `26c96cd`, UQM 0.7.0).

The converted graphics, portraits, pictures and sounds in `c64/data/` are
committed, so the build needs neither Pillow nor the picture converter.

### Build

From `c64/`:

    make uqm64.d81 uqm64s.d81 uqm64sv.d81

This builds every program and writes the disk images:

| Image | Disk | What is on it |
|---|---|---|
| `uqm64.d81` | disk 1, the game disk | the boot file, all the game's programs, the dialogue, the ships |
| `uqm64s.d81` | disk 2, the story disk | the intro and ending pictures, the credits, SuperMelee with its ships |
| `uqm64sv.d81` | the save disk | your saved games (6 slots); made blank once, never rebuilt |

A first build from a fresh clone takes about 3–4 minutes. `make test`
runs the host tests (the game's rules, saving and loading, the menus,
the lander and more).

### Run

    make run-uqm64

which is the same as

    x64sc -pal -drive8type 1581 -autostart uqm64.d81

- **PAL only**, and the drive must be a **1581** (D81 images). Keep
  VICE's true drive emulation on (the default): the game's fast loader
  runs in the drive. **Alt+W** toggles warp mode, handy while loading
  (VICE is silent in warp).
- **No sound?** Check VICE's sound output driver (in its settings,
  under Audio): "dummy" plays nothing. Choose a real one (on Linux
  `pulse` or `alsa`), or start VICE with, say,
  `x64sc -sound -sounddev pulse ...`.
- **Disk 2.** The game asks for it before the intro of a new game,
  before the ending, before the credits, and for Super Melee on the
  title ("Insert disk 2
  (the story disk)"). Press **Alt+8**, choose `uqm64s.d81`, then press
  fire. When it asks for disk 1 again, attach `uqm64.d81` the same way.
  (RUN/STOP skips the intro if you would rather not swap.)
- **Saved games** go on a disk of their own. Save Game and Load Game ask
  for it ("Insert the save disk"): attach `uqm64sv.d81` with **Alt+8**
  and press fire; afterwards the game asks for disk 1 again. Any blank
  D81 works too (VICE can create one in its attach dialog); the game
  disk is refused. Rebuilding the game disks leaves the save disk alone,
  so saved games survive a new build (a newer build may refuse a save
  from an older version). A save remembers the nodes the lander took
  on every world; between saves the game remembers the newest worlds
  only (about 8 to 17), so save now and then on a long trip.
- **The save disk editor** (`c64/savedit/index.html`, open it in a
  browser) reads and writes save disks: every value of a saved game,
  the story flags as checkboxes, with short explanations. It is a
  testing and demonstration tool: see [`c64/savedit/README.md`](c64/savedit/README.md).
- On a real C64 it would need a 1581 drive (the fast loader runs in
  the drive): `LOAD"*",8` and `RUN`. So far it is tested in VICE only.

### Controls

The **[user manual](c64/usermanual/README.md)** covers loading (SD2IEC,
Kung Fu Flash, a 1581, VICE) and every screen of the game with its keys
and a screenshot.

A joystick in **port 2** and the keyboard. In VICE, pick the host
joystick or a keyset for port 2 in the settings' input devices
(**Alt+J** swaps ports 1 and 2, **Alt+Shift+J** turns the keyset
joystick on and off). VICE maps the C64's **RUN/STOP** to **Esc** on a
PC keyboard.

| Where | Controls |
|---|---|
| Menus | up / down (or cursor keys), fire (or RETURN) chooses, RUN/STOP goes back |
| Hyperspace | left / right turn, up thrusts, **fire** opens the star map, **M** the ship's menu |
| Star map | the stick moves the cursor, fire sets (or clears) the autopilot's target, Z / X zoom, RUN/STOP goes back |
| Solar system | left / right turn, up thrusts; fly into a planet to orbit it; **fire** opens the ship's menu |
| Orbit | left / right pick an item, fire chooses it, **M** the ship's menu |
| Lander | left / right turn, up thrusts, fire shoots, RETURN takes off |
| Conversations | up / down pick a reply, fire says it |
| Battles | left / right turn, up thrusts, fire uses the weapon, down the special |

The ship's menu has Devices, Cargo, Roster, Save Game, Load Game,
Settings (the captain's and the ship's names) and Quit Game.

In hyperspace and in a solar system, the panel on the right shows where
you are, the fuel, the flagship's crew and how many escorts fly with it.

### Checks in VICE

Besides `make test`, targets such as `make vice-slice` (a new game to
the starbase and hyperspace), `vice-trip`, `vice-camp`, `vice-save`,
`vice-melee`, `vice-slides` and `vice-gev` run the C64 programs headless in VICE
(warp, a remote monitor on port 6512), many of them against the host
build.
They take from 15 s to a few minutes each.

## MELEE64: SuperMelee alone

A port of **SuperMelee**, the ship-versus-ship battle mode, on one 1541
disk image.

### Play

Download [`c64/melee64.d64`](c64/melee64.d64) and start it in a C64
emulator, for example [VICE](https://vice-emu.sourceforge.io/):

    x64sc -pal c64/melee64.d64

or on a real PAL C64 with a 1541 (or a drive emulator) and a joystick:

    LOAD"*",8
    RUN

The boot file loads the menu, and the menu loads the battle program for
each battle (a fast loader with a 1541: the menu after about 6 s, a
battle after about 10 s; with other drives the KERNAL's slower loading).  **PAL only**: the game is timed for a PAL C64.  It is tested in
VICE as a stock PAL C64, not yet on real hardware.

### The game

- **Modes**: human vs human (joysticks in ports 1 and 2), human vs
  computer, computer vs computer.  Left / right on the mode screen turns
  the music on or off.  In computer vs computer any fire press goes back
  to the menu.
- **Fleets**: each human side picks up to 7 ships for at most 100 points
  (UQM's ship costs), or **RAND** for a random fleet.  The computer's
  rating (STANDARD, GOOD, AWESOME) is chosen with up / down on the READY
  screen.
- **Loading**: when a human plays, each loading screen ends with
  "READY - PRESS FIRE", so a battle never starts or goes on while
  nobody is watching the slow disk.
- **Battle**: ships fight one at a time, as in UQM, until one fleet is
  gone; a planet with gravity in the middle, asteroids, a status panel
  with crew, energy and ships left.
- **Controls**: left / right turn, up thrusts, **fire** uses the weapon,
  **down** the ship's special.  **RUN/STOP** leaves a battle (or its
  READY prompt) and goes back to the menu.  The menus also work from the
  keyboard (cursor keys, RETURN or SPACE).
- **All 25 SuperMelee races**: Earthling, Spathi, Arilou, Yehat,
  Shofixti, Ilwrath, Mycon, Ur-Quan, Androsynth, Chenjesu, Chmmr,
  Druuge, Kohr-Ah, Melnorme, Mmrnmhrm, Orz, Pkunk, Slylandro, Supox,
  Syreen, Thraddash, Umgah, Utwig, VUX and Zoq-Fot-Pik, each with its own
  weapon and special.  A ship's code, sprites and sounds load from disk
  when it enters a battle; meanwhile its loading screen shows a picture
  of it and what its weapon and special do.
- **Sound**: SID effects, a digitized sound per race (6581 and 8580),
  UQM's battle music and each race's victory ditty.

### Build

Needs [cc65](https://cc65.github.io/) (2.18), Python 3, a C compiler for
the host tests, and VICE (its `c1541` writes the disk image; `x64sc` runs
the checks).  From `c64/`:

    make test     # host tests: physics, menu, random battles, ...
    make d64      # the C64 programs and the disk image melee64.d64
    make run      # run it in VICE

The data in `c64/data/` (sprites, sounds, music, pictures) is generated
from UQM's content and is committed, so building needs no UQM tree.  To
generate it again, clone UQM into `uqm/` (it is ignored by git) and use
`make gfx`, `make digi`, `make pics`, `make music` (some need Pillow).

`make vice-bench`, `vice-rchk`, `vice-race` and others run the C64
program in VICE and compare its battle simulation and rendering, byte
for byte, with the host build; `make sanitize`, `make fuzz` and
`make chkasm` look for bugs.  [`melee64port.md`](melee64port.md) is the
full design and status document: memory map, architecture, the races,
speed work, verification and open work.

## Layout

    c64/game/          the game (C89 for cc65, speed-critical parts in
                       6502 assembler), races in c64/game/races/; one
                       main_*.c per UQM64 program (HYPER, SOLARSYS,
                       ORBIT, LANDER, COMM, STARMAP, SLIDES, ...)
    c64/data/          generated data (graphics, music, sounds,
                       pictures, portraits, the intro's slides)
    c64/tools/         converters, packer, disk and check scripts
    c64/savedit/       the save disk editor (a web page: HTML, JS, CSS)
    c64/usermanual/    the user manual (Markdown), its screenshots and
                       the script that takes them again
    c64/dittys/,       UQM's music modules (victory ditties, battle music)
    c64/rawmusic/
    c64/melee64.d64    MELEE64's ready disk image
    uqm/               UQM's source tree (cloned by you; ignored by git)
    C64FULLUQMPORT.md  UQM64's plan, design and status document
    melee64port.md     MELEE64's design and status document

## Licence

MELEE64 and UQM64 use the same licences as The Ur-Quan Masters (see
[`COPYING`](COPYING), which includes UQM's own `COPYING` in full):

- **Code**: GNU General Public License, version 2 or (at your option)
  any later version.  This covers MELEE64's and UQM64's own code and
  the code ported from UQM.
- **Content** taken and converted from UQM (graphics, sounds, music,
  ditties, portraits, pictures, the dialogue's text): copyright (C) 1992, 1993, 2002 Toys for Bob, Inc. or their
  respective creators, under **Creative Commons
  Attribution-NonCommercial-ShareAlike 2.5**: it may not be used
  commercially.
- **Documentation**: Creative Commons Attribution 2.0.

Copyright (C) 2026 Henri Koskela, for MELEE64 and UQM64.  The Ur-Quan
Masters: Copyright (C) 1992, 2002 Toys for Bob, Inc.  Star Control is a
trademark of its respective owner; MELEE64 and UQM64 are non-commercial
fan ports and are not affiliated with or endorsed by its owners.

`c64/rawmusic/maru.sid` is a C64 conversion of "SC2 Maru Combat 1" by
Maruku (Megawatts), kept as a listening reference; it is not used by the
game.
