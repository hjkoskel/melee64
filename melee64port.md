# MELEE64 — Commodore 64 port of UQM "SuperMelee"

Port of the **MELEE** (SuperMelee) battle mode of
[The Ur-Quan Masters](https://sourceforge.net/projects/sc2/) to the **PAL
Commodore 64**, built with **cc65**. The code is in [`c64/`](c64/).
UQM's sources are cloned into `./uqm` but not committed (`.gitignore`):
only the data tools read them, and the data they make (`c64/data/`) is
committed, so building the game needs no UQM tree.  The ready disk
`c64/melee64.d64` is committed too, for players.

**Status (2026-12-16): playable.** Three game modes, all 25 SuperMelee
races (each loaded from disk when it enters a battle, §11),
UQM-exact battle physics, SID sound effects, battle music and the races'
victory ditties, 25 Hz battle speed. It is
tested only in VICE configured as a stock PAL C64 (`x64sc -pal -default`),
not yet on real hardware. What is still open is in §9.

| Part | State |
|---|---|
| Menu: mode, fleet selection with a point budget, RAND | done |
| Battle: physics, gravity, collisions, weapons, fighters | done, bit-exact with the C reference |
| All 25 races: race code and sprites loaded from disk (§11) | done, bit-exact with the C reference; some effects reduced |
| Computer player (3 ratings) | done |
| Display: hires characters + hardware sprites, double-buffered | done |
| Status panel (crew, energy, ships left) | done |
| Input: two joysticks; keyboard in the menus | done |
| Sound: SID effects, per race | done; race sounds to check by ear |
| Battle music and victory ditties (§10) | done |
| Real C64 hardware | open (§9) |

---

## 1. Licence and attribution

MELEE64 is made by Henri Koskela, and derived from The Ur-Quan Masters,
Copyright (C) 1992, 2002 Toys for Bob, Inc. (`uqm/COPYING`, `uqm/AUTHORS`),
under the same licences: `COPYING` (repo root) states them and holds
UQM's `COPYING` in full; `README.md` introduces the port.

- **Code** ported from UQM (physics, collision, gravity, ship rules, AI
  ideas) is under the **GNU GPL, version 2 or later**. MELEE64's own code
  is under the same licence.
- **Content** (graphics, sounds, music, text) is under **Creative Commons
  Attribution-NonCommercial-ShareAlike 2.5**. The ship, explosion and
  asteroid sprites in `c64/data/gfx64.h` and the music in
  `c64/data/music/` (converted from UQM's `battle.mod` and the race
  ditties) come from UQM's content, so they keep that licence and its
  attribution, and may not be used commercially. The menu's credit line
  says so.

Keep this section, and the source headers that name UQM, in anything
distributed.

## 2. What "MELEE" is in the UQM source

The UQM source tree separates two things that share the name "melee":

| Piece | Where | What it is |
|---|---|---|
| **SuperMelee menu** | `uqm/src/uqm/supermelee/` | Fleet set-up: pick ships for two teams, name teams, save/load fleets, netplay lobby |
| **Battle engine** | `uqm/src/uqm/battle.c`, `collide.c`, `gravity.c`, `velocity.c`, `weapon.c`, `ship.c`, `cyborg.c` (AI), `ships/*/` (races) | The real-time space battle |

Facts from the investigation that shaped the port:

- `supermelee/melee.c` drives a state machine of input callbacks. A fleet
  has 14 slots per side (2 x 7), and fleet value is the sum of the ships'
  costs. `loadmele.c` saves teams to `.mle` files. The port replaces all
  of this with a small menu (§4).
- SuperMelee offers 25 races (`supermelee/meleeship.h`).
- `battle.c` runs a fixed-step loop over a pool of elements: pre/post
  processing per element, collisions, gravity, velocity. The simulation
  is **integer/fixed-point only**, which suits a 6502.
- UQM draws through a "prim" layer into a 320x200 screen. The port
  replaces that layer with its own C64 renderer.
- The computer player is `cyborg.c` (`tactical_intelligence`, `Pursue`,
  `TurnShip`, ...). `sis.c` is the status screen, not the AI.
- Each race is a directory in `src/uqm/ships/` with its own
  `initialize_*` weapon code. Most of it reduces to a few shared
  behaviours plus data (`c64/docs/ships_weapons.md`, an inventory made
  early in the project; its memory estimates predate the rebuild).

## 3. Target hardware

- **Stock PAL C64**: 64 KB RAM, 6510 at 985 kHz, VIC-II, SID, one disk
  drive, one or two joysticks. No RAM expansion, cartridge or fast
  loader is needed.
- **PAL only.** An NTSC machine gets a message and halts: the frame
  timing (312 lines, 50 Hz) is part of the design.
- The program is one PRG loaded from $0801 with a normal `LOAD` and
  `RUN` (`make d64` puts it on a disk image). After start-up it switches
  the KERNAL and BASIC ROMs off and runs its own interrupts, so the RAM
  under them is usable. To load a ship from the disk it switches the
  KERNAL back on for the duration of the load (§11).
- The disk must stay in the drive (device 8, or the one the game was
  loaded from) while playing: each ship's sprites and code load when it
  enters a battle.

Memory map (`c64/melee64.cfg`, `c64/game/render64.h`; `make prg` prints
the free space):

| Area | Use | Free |
|---|---|---|
| $0002-$001B | cc65 zero page | |
| $001C-$00FA | (free once the KERNAL and BASIC are off) | ~220 bytes |
| $00FB-$00FE | render pointers | |
| $0200-$06FF | LOWBSS: render tables | 160 bytes |
| $0700-$07FF | C stack, 256 bytes (worst measured depth 70) | ~186 bytes |
| $0801-$BFFF | program: code, constant data, variables | **459 bytes** |
| $C000-$C7FF | screens A and B (double buffer) | |
| $C800-$CFFF | character set: font, then dynamic characters | 13 codes |
| $D000-$D7FF | the two ships in play: 16 facings each (RAM under I/O) | none |
| $D800-$DF7F | explosion and asteroid sprites | |
| $E000-$EBBF | race code slot 0: code, data and a second form's sprites (RAM under the KERNAL, §11) | per race |
| $EBC0-$F77F | race code slot 1 | per race |
| $F780-$FEFF | HIBSS: render tables | 250 bytes |

The packed sprite data (5134 bytes, inside the program) is needed only at
start-up. Afterwards it holds the quarter-square multiply tables (1 KB),
the battle state `g_battle` (within 1.5 KB) and the fighters' velocity
table (1 KB). 1550 bytes of it are still unused (`c64/game/math_c64.s`;
`render64.c` checks the sizes at compile time).

## 4. Game design (as built)

```
MODE           HUMAN vs HUMAN / HUMAN vs COMPUTER / COMPUTER vs COMPUTER
  |
FLEETS         each human side picks up to 7 ships within 100 points
  |            (UQM ship costs), or RAND for a random one; computer
  |            sides get a random fleet
  |
BATTLE         ships fight one at a time until one fleet is gone
```

- **Mode screen**: up/down picks the mode, fire selects it, left/right
  turns the battle music (and the ditties) on or off.
- **Fleet screen**: fire adds the ship under the cursor, left removes
  the last one, right switches column; DONE goes on.  RAND, beside DONE
  (down or right from it), fills the fleet at random within the points,
  as the computer's fleets are made, and puts the cursor on DONE: two
  presses from DONE start the game.  RAND again gives another fleet.
- **Keyboard in the menus** (`game/keys_c64.s`): cursor keys move
  (shift for up/left), RETURN or SPACE selects. It is read only while
  joystick 1 is idle (the two share CIA #1 port B), and not in battle.
- **Human vs human**: joystick in port 1 against joystick in port 2.
- **Human vs computer**, **computer vs computer**: the human side can use
  either joystick. Computer vs computer returns to the menu on any fire
  press.  There is no attract demo (it was removed at the user's
  request: the menu waits).
- **READY after loading**: with a human side, once the ships are loaded
  (a battle's first two, or a new ship mid-battle) the loading screen
  shows "READY - PRESS FIRE" in place of "LOADING" and waits for a fresh
  fire press on either joystick (`game64.c` `ready_wait`, C64 only: the
  host's scripted battles go on).  The disk is slow; the players may
  have walked away.
- **Controls**: left/right turn, up thrusts, fire shoots, down uses the
  race's special.  RUN/STOP, in any mode, ends the battle and goes back
  to the menu, also at a READY prompt (`keys_c64.s` `in_stop`: column
  7, row 7, the PB7 line joystick port 1 does not use; checked each
  step in `game_battle`; the START screen says so).
- **Races** (25), with UQM's stats, weapons and specials, all loaded
  from disk when they enter (§11): Earthling, Spathi, Arilou, Yehat,
  Shofixti, Ilwrath, Mycon, Ur-Quan, Androsynth, Chenjesu, Chmmr,
  Druuge, Kohr-Ah, Melnorme, Mmrnmhrm, Orz, Pkunk, Slylandro, Supox,
  Syreen, Thraddash, Umgah, Utwig, VUX, Zoq-Fot-Pik.
- **Ship colours**: each sprite gets the most common C64 colour of its
  UQM picture (too-dark ones become light grey), except two chosen by
  hand in `tools/mkgfx.py` `COLOUR`: the Umgah green, the Kohr-Ah
  darker (mid grey).
- **Cloaked Ilwrath**: drawn as a black shape (sprite colour 0), seen
  only where it covers stars, the planet or shots; it shows again when
  it fires.
- **Fleet screen**: two columns of ships (13 + 12); right switches
  column.
- **Menu drawing** (`game64.c` `draw_menu`): the screen is cleared only
  when the menu changes screen; otherwise changes are written over it
  (no blink). On the fleet screen a cursor move redraws two rows (under
  one frame), adding or removing a ship only the rows whose colour
  changes (2-6 frames).
- **Battle screen**: a 256x200 wrapping arena (UQM's 256-px space view)
  with a planet, gravity and asteroids, plus an 8-column status panel on
  the right.
- **Computer player**: simplified after `cyborg.c`. It avoids the planet,
  turns toward a lead-aimed shot, thrusts when out of weapon reach, fires
  when the shot can connect and uses each race's special in its typical
  situation.
- **CPU level**: on the READY screen up/down cycles STANDARD → GOOD
  (default) → AWESOME (UQM's rating names; shown when a side is CPU). The decision rate matters far more than the
  aim, so that is the main knob (`ai64.h`, `game64.c`):

  | Level | Aim | Decides |
  |---|---|---|
  | STANDARD | no lead, within 4 angle steps | every 4th step |
  | GOOD | no lead, within 4 | every 2nd step |
  | AWESOME | leads the target, within 2 | every 2nd step |

  Host trials, 200 CPU-vs-CPU battles per pairing: AWESOME beats GOOD
  128:67, GOOD beats STANDARD 121:72. Faster decisions (every step) made
  the AI *weaker* (turn jitter), so AWESOME stays at every 2nd step: the
  CPU budget is the benchmarked one. The benchmarks run AWESOME (the
  former GOOD, so the checksums did not change); `-DGAME_BENCH_LEVEL=0/1`
  checks the other levels' 6502 code (STANDARD 284F, GOOD B648).

## 5. Architecture

```
c64/
  display.h               display seam: the game's only access to the VIC
  display_c64.c           C64: real hardware (pokes, RAM banking)
  display_host.c, vicii.* host: a fake VIC-II (C89) that renders frames
  melee64.cfg             cc65 linker config (memory map, §3)
  ovl.cfg                 linker config of a race code overlay (§11)
  Makefile                host tests, C64 build, VICE checks (§6)
  game/
    physics64.*           UQM fixed-point math: sine, arctan, velocity
    battle64.*            battle simulation (UQM ship/collide/gravity rules)
    weapons64.*           the firing rule; shots, homing, fighters
    ships64.*             race table (stats, weapons, costs)
    race64.*              race code: slots, loading, hooks (§11)
    races/*.c             the 25 races, one file each (loaded from disk)
    disk_c64.s            KERNAL file load with the ROM switched in
    ai64.*                computer player
    menu64.*              menu and fleet logic (no I/O, unit-tested)
    game64.*              game flow: menu, battle loop, benchmark
    render64.*            battle and menu drawing, status panel
    sound64.*             SID effects; starts the battle music and ditties
    music64.*             battle music, which ditty a ship has (§10)
    music_c64.s           music player, in the raster interrupt (§10)
    input64.h, input_*.c  joysticks (CIA #1) / scripted host input
    main_c64.c, main_host.c   entry points
    *_c64.s               6502 kernels (§7)
  data/                   generated: sprites (gfx64.h), font (font64.h),
                          music (music/battle.h, music/dittyNN.h)
  tools/                  asset converters (mkgfx.py, mkfont64.py,
                          png2c64.py), prginfo.py, vicebench.sh,
                          mkovl.sh + mksyms.py (overlays), mkd64.sh,
                          mod2sid.py (music)
  docs/ships_weapons.md   UQM ship and weapon inventory
  test_*.c, viciitest.c   host tests
```

### 5.1 The display seam

The game never pokes the VIC directly; it calls `display.h`
(`disp_poke`, `disp_peek`, `disp_ram_begin/end`, raster and frame
helpers):

- **Host build**: the calls go to the fake VIC-II in `vicii.c`, whose RAM
  is laid out like the C64's address space. The whole game, including its
  display code, runs and is tested on the PC.
- **C64 build**: `disp_poke` is a plain store and the frame helpers are
  no-ops. The game sources are the same in both builds.

### 5.2 C89, integer math and the C reference

- Everything under `c64/` except the host tools is strict C89:
  `gcc -std=c89 -pedantic-errors -Wall -Wextra` clean and cc65-clean.
- **No floats anywhere.** The port keeps UQM's integer model:

| Quantity | Units |
|---|---|
| Position | world units, 4 per display pixel (`ONE_SHIFT` 2); the arena is 4096 x 3200 |
| Velocity | UQM `VELOCITY_DESC`: whole world units + 1/32 fractions with error accumulation (`VELOCITY_SHIFT` 5) |
| Angle | 64 per circle (`CIRCLE_SHIFT` 6); ships face 16 directions |
| Trig | UQM's `sinetab` and `ARCTAN` table, ported verbatim |
| Distances, collisions | display pixels, squared integers |

- cc65's optimizer does not honour `volatile`: it read a register once
  after storing to it (joystick port 2 never worked), and a loop on a
  variable the interrupt changes never ended. Hardware reads that follow
  a store are compiled without optimizing (`input_c64.c`), and waits for
  the interrupt are in assembler (`mus_wait`).
- The C code is the **reference**. Hot paths also have a 6502 assembler
  version for the C64 build (§7), and the host build always uses the C
  version. `make vice-bench` and `make vice-rchk` (§6) prove that both
  simulate and draw identically. Any change to an assembler kernel must
  keep them equal, or change the C reference the same way.

## 6. Verification (run from `c64/`)

- `make test`: host unit tests (physics, battle, menu, fake VIC), 2000
  random battles (`test_fuzz`, below), the assembler's constants
  (`chkasm`, below) and a scripted host battle.  About 7 s.
- `test_fuzz.c` (`make fuzz`, by default 20000 battles): random fleets
  of all 25 races, each side the computer (a random rating) or random
  buttons.  After every step it checks the battle state: element types,
  owners, positions inside the world, angles 0..63; each ship's element,
  its row (`d` is the battle's own copy), crew and energy within the row,
  facing; the fleets, the planet, the lines, the frame count, the
  winner.  Each battle runs twice and must repeat step for step (input
  and state), so state hidden outside `g_battle` shows; on a difference
  it names the first differing byte.  A battle depends on its seed only:
  `./test_fuzz 1 3000 <seed>` replays a failure.  It found shots and
  fighters launched at angles over 63 (the C64's fighter speed table
  has 64 rows; `spawn_weapon` now wraps the angle) and the computer's
  first move of a battle depending on the previous battle (the
  collision candidate list was not cleared).
- `make sanitize`: the host tests, the benchmarks, all races and 3000
  random battles built with AddressSanitizer and UndefinedBehaviorSanitizer
  (into `san/`, ~20 s).  It found the Orz marines writing past the end
  of `g_battle` (a hit spark took the boarding marine's element before
  its side was read).
- `make chkasm` (`tools/chkasm.py`): every constant of the 6502 files
  that copies the C (161: struct offsets and sizes, element types,
  flags, input bits, colours, `#define`s of `render64.c`) compared with
  cc65's own layout.  A constant in no list fails too, so new ones get
  classified.
- `make vice-pack`: the packed program's unpacker run on the C64 (VICE),
  its result compared with `melee64.prg` byte for byte (§11.1).
- `make chkdata` (`tools/chkdata.py`, also run by `make d64`): each
  race's sound file parsed as the player reads it, and the disk holding
  the program and every ship's sprites, code (both slots) and sounds at
  their sources' sizes.
- Assembler and linker warnings fail every C64 build (`tools/cl65.sh`,
  and `mkovl.sh` for the race code, which links once per slot): the
  warning '"jmp (abs)" across page border' was a crash.
- `make vice-test`: boots the PRG headless in VICE and saves a screenshot.
- `make vice-bench`: runs a fixed computer-vs-computer benchmark battle in
  VICE and checks that its state checksum after 500 steps equals the host
  build's, so the C64 build simulates bit for bit like the C reference.
  It also prints the cost of each phase and its worst single step. Like
  every benchmark it boots a disk of its own (`melee64_<build>.d64`,
  with overlays linked against that build in `ovl_<build>/`), since all
  ships load from disk; steps that loaded a ship are left out of the
  frame counts.
- `make vice-rchk`: the same battle, hashing everything the renderer
  leaves for the VIC after every frame (both screens, the sprite
  pointers, the character set, colour RAM, the sprite registers), compared
  with the host build. A ship loaded mid-battle makes the C64 show its
  loading screen and draw the battle screen again, which also resets the
  soft sprites' cells; the host's loader asks for the same redraw, so
  the two draw byte for byte alike. The hash covers the benchmark's
  steps (the host takes the race benchmarks' 3000 when it runs one) but
  not the frame that decides the battle, which the C64 benchmark never
  draws (it shows its results instead).
- `make vice-race-rchk`: the race benchmarks with the render check
  (about 30 minutes per battle). Render check builds trace the render
  hash every 16 steps (the host with `RCHK_TRACE=1`), so a mismatch
  names the first step whose drawing differs.
- `make vice-fps`: the same battle without the phase timers (which cost
  ~4%): the frame rate of the release build.
- `make vice-race`: two battles of the other 17 races (fleet sets 1 and
  2, which between them field all of them) until one fleet is gone. The simulation checksum at the end must equal the
  host build's (`game_main_host bench race1` / `race2`): the cc65 build
  of the race code simulates exactly like the C reference. A checksum is
  kept every 16 steps: a mismatch names the first step that differs
  (`TRACE_BASE` / `TRACE_SHIFT` in `tools/vicebench.sh` and
  `-DGAME_TRACE_BASE` / `-DGAME_TRACE_SHIFT` narrow it down to a step;
  `BENCH_STOP=<step> ./game_main_host bench race1` dumps the host's ships
  and elements at that step). It takes about 15 minutes per battle in
  warp mode; run nothing else in VICE meanwhile, or it may time out.
- `./game_main_host races [type]`: each ship against ships of the first
  eight races and against itself, twice each, on the host; it flags a battle
  that does not repeat exactly, and saves a screenshot `race_<type>.ppm`
  (`RACE_SHOT=<step>`, `RACE_MIRROR=1` for the mirror match).
- Longer runs also match bit for bit: 1500 steps of the benchmark fleets,
  and 1300 steps of a fleet set with the other races
  (`-DMELEE64_BENCH_LIGHT`), built with `-DGAME_BENCH_STEPS=N`.

## 7. Implementation notes and performance

### 7.1 History

The 2026-12-15 review of the original port found, and the rebuild fixed:
a stale PRG (`main_c64.c` did not compile); a broken linker config (a gap
before the code, the character set at $1000 where the VIC sees the
character ROM); colour RAM packed 2 cells per byte; 38-column mode; a
fake VIC with wrong sprite fetch, offsets, multicolour colours, bitmap
layout, $D021, IRQ register and NTSC/PAL timing; a scrambled palette.
The physics was not UQM's (`VELOCITY_SHIFT` 8, sin instead of -cos,
invented gravity and collisions, ship stats and mass unused). Other bugs:
16-bit overflow in collisions, wrong joystick mapping (one shared stick,
DDRA $7F), and an AI that dodged its own shots. NTSC support was dropped.

### 7.2 Display

- The battle uses hires character mode with a custom character set; the
  two screens are double-buffered.
- Ships are hardware sprites 0-1; asteroids are hardware sprites 2-6.
- Weapons, fighters, sparks and laser lines are soft sprites drawn into
  dynamic characters (codes 96-255, 80 per buffer). Each frame restores
  the cells the buffer used two frames ago.
- The raster IRQ flips buffers on a fixed 2-frame schedule. A late frame
  is shown at the next vertical blank, or at once if the raster is in the
  border, and the schedule catches up by up to 12 frames.

### 7.3 6502 kernels

Each has a C reference used by the host build.

- `render_c64.s`:
  - soft sprites, the element loop and asteroid sprites. The fixed weapon
    shapes and the line pixel are stored pre-shifted for all 8 bit
    positions (272 bytes); each character row of a sprite is drawn as one
    pass for its left cell, then one for its right cell
  - lines (one cell lookup per cell crossed), ship sprites, the status
    panel's per-step part
  - the dirty-cell restore and the flip
  - text: `r64_print`, `r64_put_text`, `r64_print_num` and the screen
    fill (menus and status panel)
- `move_c64.s`: movement, the collision candidate list and `el_scan`. It
  keeps a top bound on the element slots in use, so element scans stop
  early.
- `coll_c64.s`: collision pair scan and the AI's threat scan. A cheap
  conservative x test (|dx| <= own radius + the list's largest radius -
  1) rejects most pairs before the exact test.
- `math_c64.s`:
  - arctan, sine and the velocity helpers, square root, quarter-square
    multiply, 32/16 divide
  - distance and aim, homing, gravity, place / push-apart
  - the AI's decision (the weapon-reach cache refill stays in C)
  - UQM inertial thrust and the ship preprocess
  - the weapon preprocess for fighters (homing, fade, docking and firing
    stay in C) and the weapon postprocess counters (firing stays in C).
    A fighter's velocity comes from a table per angle, filled with
    `ph_velocity_set_angle` itself, so it stays exact.
- `b64_step` (`battle64.c`) handles the two ships with constant indices,
  so cc65 compiles their fields to absolute addresses.

### 7.4 Performance

The target is 25 simulation steps per second: 2 PAL frames per step, a
budget of 153 units of 256 cycles. UQM itself runs at 24.

- The benchmark is a worst case: computer against computer, Ur-Quan
  fighters, Earthling point defense, Ur-Quan mirror matches.
- It runs at **2.00 PAL frames per step** (`make vice-fps`), the full
  25 Hz: 1001 frames for the 500 steps. Before the assembler work it ran
  at 3.6 frames (14 Hz).
- Stretches with one ship in play run at 25 Hz. The Ur-Quan mirror match
  with fighters (steps 130-180) costs ~136 units per step and runs at
  25 Hz.
- The heaviest stretch is Ur-Quan fighters against Earthling point
  defense (steps 50-65), at ~157 units. It loses 2 frames in 25 steps,
  which the lighter steps after it catch up.
- The game slows down rather than skipping steps.
- In human vs computer games only one side's AI runs, so they are lighter
  than the benchmark.

Average cost per step, in 256-cycle units (`make vice-bench`):

| Phase | Units |
|---|---|
| Render | 23 |
| Movement | 18 |
| AI and input | 14 |
| Collisions | 12 |
| Ship pre/post | 8 |
| Gravity | 7 |
| Weapons preprocess | 4 |
| Other | 3 |

Work is 88 units (1.15 frames); even the perf build, with its phase
timers, runs at 2.00 frames per step. In the two heavy stretches:

| Phase | Ur-Quan mirror (130-180) | Fighters vs point defense (50-65) |
|---|---|---|
| Render | 40 | 46 (soft sprites 36) |
| Movement | 23 | 23 |
| Collisions | 19 | 20 |
| AI and input | 19 | 19 |
| Weapons preprocess | 10 | 21 |
| Ship pre/post | 13 | 19 |
| Gravity | 9 | 5 |
| Other | 3 | 4 |
| Total | 136 | 157 |

Rare events still cost one step up to 120 units (a collision response, a
ship's death).

What is left is spread thin; each item is a few percent at most:

- Soft sprites: ~900 cycles per sprite: ~380 to claim and clear its new
  dynamic characters, ~500 for the segment and row passes.
- Movement: ~230 cycles per element, all through `(ptr),y` on the
  42-byte element struct. Going faster needs a struct-of-arrays element
  layout (indexed absolute addressing), which touches every module.
- Collision scan, the fighters' arctan, the AI (~3700 cycles a call, no
  single big part).
- Tried without gain: a cache of `ph_velocity_set_angle` results (the
  calls in the heavy stretches are Earthling nukes, whose speed or angle
  changes every frame).

### 7.5 Race battles

`make vice-race` prints frames per step for each race in play (load
steps left out); `sh tools/raceprof.sh <type> [steps] [type2]` profiles
a mirror match of one race (or it against fleets of `type2`) in VICE
(phase timers, per-race frames). Work done:

- Chmmr ZapSats: the point-defense scan walks the collision candidate
  list with a box prefilter instead of every element, and the satellites'
  orbit uses the sine table directly: weapon preprocess 238 -> 88 units in
  the mirror match (4.74 frames per step, from 6.09).
- Slylandro: the Probe obeys its turn and thrust waits as in UQM (it
  turned and re-aimed every step): collisions 92 -> 19, 3.02 -> 2.68.
- The megawatt / twin / VUX laser (`races/laser_c64.s`) is assembler,
  linked into the three overlays that use it.
- Race overlays use static locals (`cc65 -Cl`, not for Mmrnmhrm, whose
  form code recurses through the hooks): smaller and faster code.
- Lines (`rk_line`): each pixel went through the whole soft-sprite plot,
  cell lookup included; now the cell is looked up only when the line
  enters a new one, and the pixel is one OR. Same cells claimed in the
  same order (`make vice-rchk`). Chmmr render 119 -> 77 units.
- Race element ticks: `wp_race` (math_c64.s) jumps straight to the
  race's `tick` hook (two C calls per element and step before).
- Androsynth bubbles (`races/androsynth_c64.s`) and Chmmr's
  point-defense scan (`races/chmmr_c64.s`) are assembler; `mkovl.sh`
  links a race's `races/<race>_c64.s`. Bubbles and DOGIs set their
  velocity from the fighters' table (`r_set_vel8`, race64.h: the same
  speed). Androsynth mirror 4.14 -> 3.60, Chmmr mirror 4.33 -> 3.43.

`make vice-race`, frames per step with each race in play (2.0 = 25 Hz;
before / after the line, tick and assembler work):

| Race | Set 1 | Set 2 |
|---|---|---|
| Androsynth | 4.47 -> 3.90 | 4.19 -> 3.68 |
| Chenjesu | 3.92 -> 3.38 | 2.27 -> 2.24 |
| Chmmr | 3.58 -> 2.96 | 2.86 -> 2.58 |
| the others | 2.3-3.0 | 2.1-3.0 |

Whole battles: 2.92 -> 2.67 and 2.70 -> 2.51 frames per step
(battles of the first eight races stay at 2.00). Androsynth is still the slowest:
up to ~30 bubbles, each a soft sprite (~900 cycles), an element to move
and collide; rendering is most of it. Chenjesu's set 1 figure is its
fights with Androsynth and Chmmr (its mirror match runs at 2.29).

The race visuals (§11.4) cost a little: whole battles 2.72 and 2.61
frames per step after them, Chmmr (beam rings) 3.17 and 2.83; the other
races in the table moved by under 0.1.

## 8. Changes from the original plan

| Original plan | As built | Why |
|---|---|---|
| 160x200 multicolour battle view | hires characters + hardware sprites, 256x200 arena + status panel | UQM's 256-px view at full resolution; ships stay crisp |
| 50 Hz (PAL) / 60 Hz (NTSC) | 25 Hz, PAL only | UQM runs at 24 Hz; NTSC timing was dropped |
| 14 fleet slots per side | 7 | memory, and shorter battles |
| all of SuperMelee's 25 races, later "start with ~8" | all 25, each loaded from disk when it enters | memory: only the two ships in play have their sprites and race code in RAM; one way for every race |
| joystick + keyboard in the menu | joysticks; keyboard in the menus only | the matrix is scanned only while joystick 1 is idle, so keys can't show up as phantom port-1 input in battle |
| AI ported from `sis.c` | simplified after `cyborg.c` | `sis.c` is the status screen; the AI is `cyborg.c` |
| one simple battle tune | effects only so far | planned with victory ditties, §10 |

Gameplay differences from UQM (also listed in `c64/game/battle64.h`):

- A fixed, non-zooming 256x200 arena on one screen; UQM zooms over a
  larger world. World units are UQM's, so speeds, ranges and timings are
  UQM's, but the arena is smaller.
- 25 simulation steps per second (every second PAL frame) instead of 24.
- Circle collisions instead of pixel-exact masks.
- Ships enter in fleet order instead of being picked before each fight.

The Arilou Skiff moves as in UQM (`arilou_preprocess`): full speed the
moment it thrusts, stopped the moment it stops, and never moved by the
planet. UQM zeroes its velocity before each frame's thrust, and the
planet's pull (the planet's postprocess, after the move) is wiped by the
next frame's zeroing. Here gravity comes before the move, so
`b64_inertialess` (battle64.c, C64: math_c64.s) sets the velocity after
gravity: full speed ahead while thrusting, else 0. Until 2026-12-16 the
port only had the full-speed half: the Skiff drifted and fell toward the
planet. `make test` checks all three. The step is for the Arilou alone
(by type): the Slylandro Probe has the same THRUST_INCREMENT ==
MAX_THRUST but keeps its speed through its own preprocess, and stopping
it like a Skiff left it unable to move (`make test` checks that too).
Arilou against Slylandro, 600 steps: C64 and host checksums 2FB4.

Deliberately dropped, as planned:

- Netplay (`supermelee/netplay/`): no network on the C64.
- Team save/load (`.mle` files, `melee.cfg`): fleets are picked per game,
  computer fleets at random.
- The full UQM game (star map, lander, dialogue): this port is MELEE only.
- Melee zoom and smooth scaling: one fixed view.

## 9. Open work

In the suggested order:

1. **Real hardware.** Run on a real PAL C64 and check:
   - the raster timing of the buffer flip
   - joysticks in both ports
   - the menu keys (tested only in a 6502 emulation of the scan:
     VICE can't be sent matrix keys headless)
   - the race sounds, by ear
   - the SID sound and music (6581 and 8580)
   - the digitized sounds and the SID model detection behind them, on
     both a 6581 and an 8580 (§11.5)
   - loading from a 1541: the program is packed (§11.1); in VICE with
     true drive emulation the menu appears 66 s after the start (100 s
     unpacked), 4 s of it unpacking.  Each ship entering a battle also
     loads 3-6 KB (picture, sprites, code, sounds; §11); a small fast
     loader would shorten both
   - the loading screens' pictures and descriptions (§11.6), the fleet
     screen's RAND, the cloaked Ilwrath in black
2. **Speed of race battles** (§7.5): stretches with Androsynth bubbles
   run at ~13-16 Hz, accepted for now; if needed later, cap the number
   of bubbles (rendering their soft sprites is most of the cost).
3. **The 25 Hz goal and the digitized sounds** (§11.5): the standard
   benchmark went from 1.99 to 2.07 frames per step (24.2 Hz) with the
   sounds on.  Options if it matters: a lower sample rate, or playing
   a weapon's sound only on every other shot.

## 10. Battle music and victory ditties

A battle plays UQM's battle music ("Attack!", `c64/rawmusic/battle.mod`)
in a loop. When a ship is destroyed, the winner's race plays its victory
ditty (`c64/dittys/<race>ditty.mod`, all 25 races) over the music, which
goes on where it was when the ditty ends. If both ships die in the same
step, no ditty plays. The mode screen turns music on or off (left/right).

### 10.1 Conversion: `tools/mod2sid.py`

`tools/mod2sid.py --all` turns the MODs into `c64/data/music/`
(`dittyNN.h` per ship type, `battle.h`), a compact event format: one
byte stream per SID voice of notes, rests, waits, durations, instrument
changes, end, jump, and call/return of a part. The tool's header
documents the format and the conversion:

- MOD speed gives frames per row (50 Hz). A note lasts until the next
  note on its channel, a C00, or the end of its sample (non-looping
  samples). Volume slides and other effects are not converted.
- Each sample maps to one of 8 SID instruments (pluck, brass, strings,
  bass, noise, hi-hat, lead, bell) by its name, with overrides per
  ditty. Period 428 (ProTracker C-2) is C-4, shifted per ditty or
  sample.
- Ditties: the four channels share three voices (a note takes a free
  voice, else cuts the oldest).
- Battle music: fixed channels per voice, and each pattern's part of a
  voice is stored once and called from the voice's looping main stream.

| Data | Size |
|---|---|
| Battle music, 107.5 s loop, 1427 notes | 845 bytes |
| 25 ditties, 1.9-5.5 s each | 1961 bytes (33-172 each) |

Each ditty is in its race's file (`b64_race_ops.ditty`, §11.2), loaded
with the race.

### 10.2 Player: `game/music_c64.s`

- Called from the raster interrupt every frame (50 Hz). About 450 bytes
  of code, no zero page: it reads the streams through a self-modified
  address.
- `mus_start` plays a tune, `mus_over` plays one over the current tune
  (the player's state is saved and restored when it ends), `mus_end_loop`
  stops the battle music at the end of a battle while a ditty plays on,
  and `mus_wait` waits for a ditty to end.
- **Effects and music**: an effect takes its voice for the length of its
  sound (`mus_hold`: fire on voice 0 for 9 frames, special/hit on voice 1
  for 15/6, explosion on voice 2 for 75). The music keeps its place
  meanwhile and the voice's next note restores the voice. The battle
  music has its steady bass on voice 2 and the drums on voice 1, so fire
  sounds mostly cut the second bass and the klaxon.
- **Disk loads**: before a ship's files load, `r64_load_ship` waits for a
  ditty to end (its data may be in the slot being reloaded) and pauses
  the music with all gates off, since the load stops the interrupt.
- The host build has no sound; `music64.c` has empty stand-ins.
- Cost: `make vice-fps` still measures 2.00 frames per step with the
  battle music playing.

### 10.3 Not done

- **Maru** (`rawmusic/sc2.marucombat1.mod`, the alternative battle tune)
  converts to 2.1-2.4 KB, which does not fit in the 1.2 KB left. Its
  licence is also unconfirmed (a fan remix, see its sample names).
- The provided SID conversions (`rawmusic/Battle.sid`, `maru.sid`) are
  not used: they load inside the program area and are 20-24 KB.

### 10.4 Checks

Music runs only in the interrupt and does not touch the simulation:
`make vice-bench`, `make vice-rchk` and `make vice-race` still match the
host build. Listening is in VICE (`x64sc -pal -default -sound`).

### 10.5 To tune by ear

- Instruments (`INSTR` in `mod2sid.py` and `music_c64.s`, same order),
  octaves (transposes in `DITTIES` and `BATTLE`), and which battle
  channel goes on which voice.
- 6581 versus 8580 SID: the instruments are set up without the filter.

## 11. Races loaded from disk

All 25 races are loaded per battle: only the two ships in play need to
be in memory. Every race is handled the same way: its weapon, special,
computer-player tweaks, ditty and any extra drawing are its race code
(`game/races/<race>.c`). What stays in the program is the engine and
what any race may use: physics (and the one physics flag of a ship's
table row, `DF_INERTIALESS`, for the Arilou), collisions, the firing
rule and its energy and counters, homing / accelerating / fading shots,
fighters (`EL_FIGHTER`, a fast assembler loop), the straight laser, and
the ship states the engine respects (`shield`, `cloaked`, `hyper`,
`glory`). Until 2026-12-16 the first eight races (Earthling .. Ur-Quan)
were built into the program as special cases; moving them out freed
4.2 KB (850 -> 5027 bytes free) and changed no battle (all checksums
and render hashes stayed the same).

### 11.1 Files on the disk

`make d64` (`tools/mkd64.sh`) writes `melee64.d64`:

| File | Content | Size |
|---|---|---|
| `melee64` | the boot file (`bootp.prg`): installs the resident block and the fast loader, starts `melee` | 7 blocks |
| `melee` | the SuperMelee menu program (`melee.pk`) | 25 blocks |
| `battle` | the battle program (`battle.pk`) | 81 blocks |
| `s00`..`s24` | each ship's 16-facing sprites, zero-run packed (`tools/mkgfx.py`, `data/ships/sNN.spr`) | 2-5 blocks |
| `p00`..`p24` | a ship's loading-screen picture and description (`tools/mkpic.py`, `data/pics/pNN`, §11.6) | 2-5 blocks |
| `d00`..`d24` | a race's digitized sounds (`tools/mkdigi.py`, `data/digi/dNN`, §11.5) | 3 blocks (Pkunk 6) |
| `r00a`..`r24a` | a race's code, linked for slot 0 ($E000) | 3-12 blocks |
| `r00b`..`r24b` | the same, linked for slot 1 ($EBC0) | 3-12 blocks |

When a ship enters, `race_bind` (`race64.c`) picks the slot of its side
(two ships of the same race share one) and, unless that slot holds it
already, `r64_load_ship` (`render64.c`) shows a loading screen and loads
the ship's picture (shown while the rest loads, §11.6), its sprites (unpacked into $D000 + slot x $400) and its code file
into the slot. `disk_load` (`disk_c64.s`) stops
the raster interrupt, saves the zero page and $0200-$03FF and clears
the latter (the KERNAL's variables: game data left at $02A1, its RS-232
flags, made the serial code wait forever), switches the KERNAL in, uses `LOAD`, and puts everything back. A disk error asks for
the disk and fire.

**Since the UQM64 Phase 0** (C64FULLUQMPORT.md §5), the disk holds
separate programs instead of one:
- The boot file puts the resident block at $B300-$BFFF (`game/res64.h`,
  `game/res_c64.s`): the mode switch, the loader and the unpacker, and
  the state the programs hand to each other.
- With a 1541, the boot also puts the fast loader's drive code in the
  drive (`game/drive1541.s`).
- It then starts `melee`, the menu. For each battle, `melee` switches to
  `battle`, which switches back at the end.
- Both programs are packed by `pack.py --stream`, and the switch unpacks
  them while they load.
- `battle` loads the ship files through the same loader (`disk_c64.s`
  with RESIDENT).
- On other drives (SD2IEC, ...) the KERNAL's LOAD does it all.
- Switch times on a 1541 in VICE: the menu after 5–7 s, a battle after
  10 s (the KERNAL alone: 17 s and 55 s).
- `make vice-switch` and `make vice-switch-kernal` check the switches.

The one-program `melee64.prg` (below) still builds, for the benchmarks
and checks in §6.

The one-program disk's file was `melee64p.prg`: `melee64.prg` (151 blocks)
packed by `tools/pack.py` to 89 blocks, so it loads in about 60% of the
time (VICE, true drive: the menu after 67 s instead of 100 s).  The
format is LZ77 with gamma-coded lengths and offsets (an offset's low
byte whole), parsed optimally; `pack.py` decodes its output again and
simulates unpacking in place.  `tools/unpack_c64.s` starts it with
`SYS 2061`: all RAM switched in, a 200-byte unpacker copied to $0334
(the cassette buffer, $0334-$03FB), the packed data moved up to end at
$CFFF, the program unpacked upward from $0801 (never past the data
still to be read; literal runs and matches copied in Y-indexed loops),
the ROMs switched back in and the program started at its own `SYS`
address.  Moving and unpacking take 4.2 s of the start.  `make
vice-pack` (`tools/packtest.sh`) checks the unpacker on the C64: a test
build saves what it unpacked back to its disk (BASIC's `SAVE`), which
must equal `melee64.prg` byte for byte, and reports the time (CIA #2's
timers).  The program now reaches past $A000, where BASIC's `SAVE` reads
the ROM, so the check fails from that address on (before Phase 0 too);
all below it matches.

### 11.2 Race code

Each race is one C file in `game/races/`, compiled by `tools/mkovl.sh`
into an overlay twice (one per slot, `ovl.cfg`) and linked against the
program's symbols (`tools/mksyms.py` turns `melee64.lbl` into exports).
An overlay starts with its hook table (`b64_race_ops`, `race64.h`):

| Hook | UQM counterpart | Called |
|---|---|---|
| `enter` | `APPEARING` code of the preprocess function | the ship enters |
| `pre` | race `preprocess_func` | before turning and thrust; may change the input |
| `fire`, `special` | `init_weapon_func`, race `postprocess_func` | by the engine's firing rule (button, counter, energy); 1 = fired |
| `post` | race `postprocess_func` | after the weapons |
| `tick` | a weapon's `preprocess_func` | per race code element (`EF_RACE`) |
| `hit` | a weapon's `collision_func` | a race code element hits or is hit; 1 = handled |
| `damage` | (shields) | the ship is about to take damage |
| `dying` | `death_func` (Pkunk) | the ship would die; 1 = it does not |
| `ai` | race `intelligence_func` | after the general computer player |
| `draw` | (the race's images) | after the lines are drawn; reads the battle only (§11.4) |

The ship's table row is copied to `g_battle.sd[side]`, which race code may
change (VUX limpets, Mmrnmhrm forms, Thraddash afterburner);
`g_battle.xs[side]` holds its state (`form`, Melnorme confusion, 10
bytes for the race). A second form's sprites (Androsynth Blazer,
Mmrnmhrm Y-Wing) are linked into the slot at +$7C0, which leaves 1984
bytes for code; otherwise a slot holds 3008 bytes. `tools/mkovl.sh`
prints the sizes: the largest (Chmmr) is about 2.7 KB, and Mmrnmhrm's
code is 1.7 KB of its 1984 bytes. Race variables are linked as zeroed
data, not BSS: ld65 does not write a BSS segment into the file, and the
second form's sprites then landed that many bytes too early (mkovl.sh
now checks that such an overlay fills its slot).

Race code must give the same results compiled by gcc (the host) and by
cc65 (`make vice-race` checks). The two differ where C89 leaves the
choice to the compiler, so race code avoids:

- two calls with side effects (such as `b64_rand`) in the arguments of
  one call: the evaluation order differs;
- `/` and `>>` on negative values: they round differently. Race code uses
  `r_asr` (`races/rmath.h`) and halves toward zero by hand;
- `long` arithmetic: the 32-bit runtime is too big for a slot.

### 11.3 The races

| Race | Weapon | Special |
|---|---|---|
| Androsynth | wandering acid bubbles | Blazer: a comet that burns energy and rams for 3 |
| Chenjesu | crystal that flies while fire is held, shatters into 8 on release | DOGI: up to 4, chase the enemy, drain 10 energy |
| Chmmr | megawatt laser | tractor beam; 3 ZapSats with point defense |
| Druuge | heavy cannon with recoil (both ships) | crew into energy |
| Kohr-Ah | blades that stop on release and creep toward the enemy | F.R.I.E.D. gas ring |
| Melnorme | pump-up shot, damage 2 to 16 while held | confusion pulse: forced turn, no special |
| Mmrnmhrm | X-Form: twin lasers; Y-Wing: homing missiles | transform (each form keeps its own handling) |
| Orz | howitzer from a turning turret | marines that board and kill crew |
| Pkunk | three shots, ahead and to the sides | insults for energy; 50% rebirth at a random place, with UQM's rebirth sound |
| Slylandro | lightning toward the enemy | harvest asteroids for energy |
| Supox | glob | sideways and backward thrust |
| Syreen | dagger | song: enemy crew floats out, the Syreen collects them |
| Thraddash | horn | afterburner leaving napalm |
| Umgah | antimatter cone | retro jump |
| Utwig | six lances | shield that turns hits into energy |
| VUX | laser | limpets that slow the enemy; warps in close |
| Zoq-Fot-Pik | spray that slows down | tongue, 12 damage |

### 11.4 Reductions

Kept, after measuring (§7.5: race battles are already over the 25 Hz
budget, and these keep the element count within 32):

- Element budget (32): Kohr-Ah's gas ring has 8 clouds (UQM 16);
  Thraddash napalm every 4th frame; Slylandro lightning at most 5
  segments a frame (6 lines per frame).
- UQM's images are drawn with soft-sprite dots and lines instead, by
  each race's `draw` hook (race64.h; it reads the battle and never
  changes it, so the simulation checks are unaffected):
  - Orz marines on board: yellow dots walking round the enemy's hull
    (the boarders stay a count in the simulation);
  - a ship confused by a Melnorme: two dots circling it (purple, light
    blue); drawn by the Melnorme overlay, so it stops if the Melnorme
    leaves the battle before the confusion ends;
  - the Umgah cone: its two edge lines and sparks between them;
  - the Chmmr tractor beam: rings running along the line toward the
    Chmmr;
  - the Zoq-Fot-Pik tongue: two pixels thick, with a tip.
  A soft sprite takes its 8x8 cell's colour from whatever claimed the
  cell first in the frame, so an effect that crosses a line or shot may
  show in that one's colour.
  Helpers: `race_plot` and `race_line_from` (render_c64.s, C in
  render64.c), `races/rdraw.h` (a dot on a circle round a ship).

Computer play: each race has a reduced `intelligence_func` (its `ai`
hook), tuned in host trials (each race x3 against random fleets of the
first eight races, AWESOME, 120 battles; wins with the hook / without):

| Race | Change | Wins |
|---|---|---|
| Mmrnmhrm | stays in the X-Form (the Y-Wing lost) | 32 -> 104 |
| Androsynth | Blazer only to finish a weak enemy at close range | 45 -> 52 |
| Umgah | fires the cone whenever near, retro jump only when the enemy is behind | 0 -> 17 |
| Slylandro | fires whenever near (the lightning bends), reverses instead of ramming | 0 vs Shofixti -> 58 of 60 |
| Pkunk, Supox, ZFP | fire when near and roughly aimed (`AI_LOOSE_FIRE`, `ai64.h`) | 20 -> 34, 32 -> 44, 17 -> 27 |

Win rates still differ a lot between races (Druuge, Kohr-Ah, Chmmr,
Utwig near 100%; Slylandro, Thraddash, Umgah low), as in UQM's melee.

Sounds (`game/sound_c64.s`, table `g_sfx` in `sound64.c`): each race
has its own fire and special sound (SID pitch, waveform, decay), side 2
a quarter lower; explosion and hit are shared.  The races' digitized
sounds (§11.5) replace them; they remain for a weapon fired while a
special's sound plays.

### 11.5 Digitized sounds

Every race plays UQM's own samples instead of SID effects: its weapon's
sound and its special's (a race may have several, picked at random,
never the same twice running), and the Pkunk its rebirth sound.  Races are handled alike: the
sounds are a file per race on the disk, not race code.

- Data (`tools/mkdigi.py`, `make digi`: from `../uqm/content/base/ships`
  to `data/digi/dNN`, NN the ship type; the race table, which UQM file
  is the weapon's and which the special's, is in the script): trimmed,
  low-passed, resampled, normalized, 4 bits, two samples a byte, a
  5-byte header per sound (timer, length, frames).  UQM's sounds are
  often 1-4 s long: each race's share 3 disk blocks (760 bytes) at
  3.5 kHz, so the weapon's is cut to ~0.17 s and the special's to
  ~0.26 s, with a fade-out (the start carries the effect).  The Pkunk
  keeps its gun and three of its 14 insults whole at 4 kHz (approved
  by ear), and the first 0.56 s of its rebirth sound (2.1 s in UQM) at
  2.5 kHz, in two files (below).
- Second list (`eNN`, only the Pkunk's `e16`): bit 7 of `dNN`'s count
  says the race has one.  It is loaded after the race code into the
  code slot, from `RACE_TAIL_OFFSET` ($600) to the slot's end (1472
  bytes; the race's code must end before it, `chkdata` checks: the
  Pkunk's ends at $5AE).  Its first sound is the race's extra, which
  race code plays with `dig_extra (side)` (priority over the others:
  the Pkunk's `dying` at a rebirth); the rest are more of the special's,
  picked at random with those of `dNN`.  `d16`: gun, insult04, insult12
  (1460 bytes); `e16`: rebirth, insult11 (1379 bytes).  Cost 127 bytes
  of program.  The host has no digis (an empty `dig_extra`), so the
  battle never depends on them.
- Loading: `r64_load_ship` loads `dNN` after the race code into the
  buffer of the race's code slot (`g_digi`, 2 x 1536 bytes in the
  program), so mirror matches share it like the code.
- Player (`game/digi_c64.s`, ~600 bytes): a CIA #2 timer A NMI writes
  the SID volume register, 57 / 37 cycles for the two samples of a byte
  (~16% of the CPU at 3.5 kHz while a sound plays, nothing otherwise).
  A special's sound is not cut off by a weapon's (which then gets its
  SID effect, `g_sfx`).  `disk_load` stops the sound first.
- The SID's third voice is held at a constant level while a sound plays
  (taken from the music like an effect), which the volume register
  scales: without it the samples are almost silent on the 8580.  The
  level must be high on the 6581 and low on the 8580 (high is the
  8580's zero), so `dig_init` (from `irq_install`) tells the chips apart
  at start-up (oscillator 3 after a sawtooth starts: 3 on the 6581, 2
  on the 8580).  In VICE the samples come out about as loud as the
  music on the 6581, about half as loud on the 8580.  The two other
  voices (music, effects) are scaled by the samples while one plays.
- Cost, Pkunk vs Pkunk (it fires most of the time): 2.75 -> 3.01 frames
  per step; Pkunk vs Earthling 2.26 -> 2.38.  The simulation is
  untouched (all checksums and render hashes as before).
  `tools/raceprof.sh` with `RP_FLAGS="--asm-define DIGI_OFF"` measures
  without the sounds.
- Memory: the buffers take 3 KB of the program's free RAM (1347 bytes
  left then; 966 after the pictures, §11.6); only the Pkunk needs more than 760 bytes, so cutting its
  sounds to that would give 1.5 KB back.  Disk: 25 files, 78 blocks (41
  free).  Loading a ship reads 3 more blocks (6 for the Pkunk).
- The benchmark's phase clock moved from CIA #2 to CIA #1 timers
  (`perf_clock`, set again after each disk load: the KERNAL's serial
  code uses CIA #1 timer B).
- Not yet tried on real hardware, so neither is the SID detection.

### 11.6 Loading-screen pictures

While a ship loads, its loading screen shows the ship larger, in colour,
above "LOADING" and its name, and below them what the ship does: a
"FIRE:" line for its weapon (cyan) and a "DOWN:" line for its special
(yellow; the special is joystick down), at most two lines each, from
row 20.  The texts (`DESC` in `tools/mkpic.py`) are written from this
port's race code (`game/races/*.c`, §11.3), so they describe the C64
ships as they are.  They are stored at the end of each `pNN` file as
screen codes.

- Source: UQM's largest sprite of the ship (`<ship>-big-000.png`, facing
  up; UQM has no larger picture of the ships themselves: its `-cap`
  images are the captains).  `make pics` (`tools/mkpic.py`, needs
  Pillow) writes `data/pics/p00`..`p24` and can write a contact sheet.
- Mode: multicolour text, the picture in characters 96-255.  A source
  pixel is one multicolour pixel (two hires pixels wide) and two rows
  tall, about twice the ship's UQM size; ships small enough
  (e.g. Pkunk, Spathi, Mycon, Zoq-Fot-Pik) get twice that, up to 14 x
  13 cells and 160 characters.  Colours: black, two for the picture
  (`$D022`/`$D023`, any of 16), one per cell (0-7); each picture gets
  the pair and each cell the colour closest to the sprite (all pairs
  tried).  Identical cells share a character.  Text beside it must be
  in colours 0-7 (8-15 would be multicolour).
- No raster split is possible while loading (the loader stops the
  interrupt), hence one mode for the whole screen.
- `show_picture` (`game/pic_c64.s`, ~270 bytes; in C the picture alone
  was 400) puts the cells on screen A, the colours in colour RAM,
  unpacks the characters (zero-run) to $CB00, prints the description
  and switches multicolour on.  The file
  is loaded into the ship's code slot, as the sprites are, so it needs
  no RAM.  `r64_text_mode` and the battle screen switch back to hires;
  the battle screen also clears the characters after the font (in
  every build, so the render checks still compare host and C64).
- Cost: 426 bytes of program RAM (902 free); 73 blocks on the disk (31
  free); 1-5 more blocks per ship loaded, about 1-3 s from a 1541, the
  picture showing once its own file is in.
- `make chkdata` checks every picture (size, codes, colours, packing)
  and its description.
- The render-check builds (`vice-rchk`, `vice-race-rchk`) leave the
  pictures out (no room beside the check: `RCHK_SRC`); the hashes are
  the same either way.  The benchmark disks hold the program packed, as
  the release disk does (unpacked it would not fit beside the pictures).
