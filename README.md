# MELEE64

A port of **SuperMelee**, the ship-versus-ship battle mode of
[The Ur-Quan Masters](https://sourceforge.net/projects/sc2/) (the open
source release of Star Control II), to the **Commodore 64** (PAL).

Made by **Henri Koskela**, based on The Ur-Quan Masters (UQM) by Toys for
Bob, Inc. and the UQM team: the battle physics, the ships' rules, weapons
and specials, the computer player's ideas, the graphics, sounds and
music all come from UQM's code and content, rewritten and converted for
the C64.

## Play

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

## Build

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

    c64/game/        the game (C89 for cc65, speed-critical parts in
                     6502 assembler), races in c64/game/races/
    c64/data/        generated data (graphics, music, sounds, pictures)
    c64/tools/       converters, packer, disk and check scripts
    c64/dittys/,     UQM's music modules (victory ditties, battle music)
    c64/rawmusic/
    c64/melee64.d64  the ready disk image
    melee64port.md   design and status document

## Licence

MELEE64 uses the same licences as The Ur-Quan Masters (see
[`COPYING`](COPYING), which includes UQM's own `COPYING` in full):

- **Code**: GNU General Public License, version 2 or (at your option)
  any later version.  This covers MELEE64's own code and the code ported
  from UQM.
- **Content** taken and converted from UQM (graphics, sounds, music,
  ditties): copyright (C) 1992, 1993, 2002 Toys for Bob, Inc. or their
  respective creators, under **Creative Commons
  Attribution-NonCommercial-ShareAlike 2.5**: it may not be used
  commercially.
- **Documentation**: Creative Commons Attribution 2.0.

Copyright (C) 2026 Henri Koskela, for MELEE64.  The Ur-Quan Masters:
Copyright (C) 1992, 2002 Toys for Bob, Inc.  Star Control is a trademark
of its respective owner; MELEE64 is a non-commercial fan port and is not
affiliated with or endorsed by its owners.

`c64/rawmusic/maru.sid` is a C64 conversion of "SC2 Maru Combat 1" by
Maruku (Megawatts), kept as a listening reference; it is not used by the
game.
