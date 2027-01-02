# C64FULLUQMPORT — plan for porting the whole of The Ur-Quan Masters to the PAL C64

This plan extends **MELEE64** (`melee64port.md`, code in `c64/`) from the
SuperMelee battle mode to the **complete UQM adventure**, for a stock **PAL
Commodore 64**, built with **cc65**. It follows MELEE64's methods: strict
C89 with a C reference that runs on the host, 6502 kernels where speed
matters, data converted from `./uqm` by tools in `c64/tools/`, overlays
loaded from disk, and host-versus-VICE checks that prove bit-exactness.
Each game mode is a **separate program** loaded from disk when the game
switches to it; the modes share source code, not RAM (§5).

**Status (2026-12-24): phases 0–8 done** (§11): the mode programs and
the resident block, the galaxy data and STARMAP, HYPER, the solar system,
campaign battles, dialogue, the starbase, the lander and the ship's
systems (devices, cargo, roster, save and load, the title, game over).
Section numbers (§) refer to this file; "M§n" refers to section n of
`melee64port.md`.

All sizes below are **estimates** from the UQM sources and content
(line counts, `gzip` ratios, picture sizes). Phase 0 (§11) measures them
again, and every later phase must check its RAM and disk budget against
§4 and §5.

---

## 1. Licence

The licence is the same as MELEE64's (M§1). Code ported from UQM is under
GPL v2 or later. UQM's content is under CC BY-NC-SA 2.5: dialogue text,
portraits, music, planet colour maps, lander and lifeform graphics, and
cutscenes. Converted content keeps that licence and may not be sold. The
title screen and the credits keep the UQM attribution, and the C64
credits list both UQM's credits (`uqm/AUTHORS`, the cutscene credits) and
the port's.

## 2. What the full game is in the UQM source

UQM's main loop is `starcon.c` `StarCon2Main`. After the title menu
(`restart.c`) it loops over three **activities** until the game is won,
lost or aborted:

```
          +-----------------------------------------------+
          v                                               |
  START_ENCOUNTER? --yes--> RaceCommunication() / VisitStarBase()
          |                    (dialogue, then maybe a battle)
          no
          v
  START_INTERPLANETARY? --yes--> ExploreSolarSys()
          |                    (solar system, orbit, scan, lander)
          no
          v
  Battle(on_battle_frame) with IN_HYPERSPACE
          (hyperspace and quasispace run inside the battle loop!)
```

The game clock (`clock.c`) runs all the time, and timed story events
(`gameev.c`) move alien fleets and change the galaxy.

### 2.1 Inventory: UQM modules to C64 modes

Line counts are from `uqm/src/uqm` (C only, without headers).

| C64 mode / part | UQM sources | Lines | What it is |
|---|---|---|---|
| **Resident: game state** | `globdata.c/h`, `state.c`, `gendef.c`, `build.c` | ~1.3k | `GLOBDATA`: SIS state (flagship modules, crew, fuel, cargo, landers, escorts, position), 1238 bits of `GameState` (448 named flags), the fleet info of each race, encounter and group queues |
| **Shared source: clock and events** | `clock.c`, `gameev.c` | 1.0k | The calendar from 17 Feb 2155, day ticks at a rate set by the activity, timed events (Arilou portal, race growth, Kohr-Ah genocide, race missions) |
| **Title, new game, load** | `restart.c`, `gameopt.c`, `load.c`, `save.c`, `setupmenu.c` (dropped) | 2.8k | Title menu, save and load slots, naming the captain and ship |
| **Intro, ending, credits** | `intro.c`, `credits.c`, `fmv.c`, `content/base/cutscene/` | 1.9k | Slide shows with text and music, the ending, the credits |
| **Flight menu and status panel** | `menu.c`, `sis.c`, `flash.c`, `confirm.c` | 3.1k | The flight menu (Scan, Starmap, Devices, Cargo, Roster, Game, Navigate) and the SIS status panel (crew, fuel, date, location, modules) |
| **Hyperspace** | `hyper.c`, `galaxy.c`, `encount.c` (encounter part), `grpinfo.c` (hyperspace groups) | ~3k | Flying between the 502 stars, fuel use, black-globe encounters, entering systems |
| **QuasiSpace** | `hyper.c` (`ARILOU_SPACE_*`, portal code) | (in hyper.c) | The Arilou realm: green space, portal exits to fixed hyperspace points, the periodic portal |
| **Starmap** | `planets/pstarmap.c`, `plandata.c` (`star_array`) | 3.5k | Zoomable map of 502 stars, names, spheres of influence, autopilot, search |
| **Solar system (IP)** | `planets/solarsys.c`, `orbits.c`, `calc.c`, `planets.c`, `oval.c`, `ipdisp.c`, `grpinfo.c` (IP groups), `planets/generate/*.c` (30 generators) | ~11k | Outer and inner system views, flying between planets, alien ships moving in the system, system generation from the star's seed |
| **Orbit and scan** | `planets/scan.c`, `plangen.c`, `gentopo.c`, `pl_stuff.c`, `report.c` | 4.2k | Rotating planet, mineral, energy and bio scans, planet report, generating the surface topography |
| **Lander** | `planets/lander.c`, `surface.c`, `lifeform.h` | 2.4k | Landing, driving, collecting minerals and bio, 23 creature types plus 3 special ones, hazards (quakes, lightning, fire), shooting |
| **Devices, cargo, roster** | `planets/devices.c`, `cargo.c`, `roster.c` | 1.5k | Using artifacts (Sun Device, Portal spawner, Talking Pet, ...), the cargo list, moving crew between escorts |
| **Dialogue** | `comm.c`, `commglue.c`, `commanim.c`, `oscill.c`, `comm/*/` (27 conversations) | 2.9k + **23.4k** | Alien conversations: portrait animation, subtitles, response choices, the story logic of each race |
| **Starbase** | `starbase.c`, `outfit.c`, `shipyard.c`, `comm/starbas/` | 2.7k (+2k comm) | The Earth starbase: commander dialogue, outfitting the flagship, buying and crewing escort ships |
| **Encounter battle** | `encount.c`, `pickship.c`, `tactrans.c`, `battle.c` and MELEE64's engine | 2.4k + engine | Before the battle, picking ships, crew salvage after it, retreat, the victory and defeat flow |
| **New battle ships** | `ships/sis_ship/` (flagship), `ships/lastbat/` (Sa-Matra), `ships/probe/` (dummy for conversations) | 2.0k | Ships that are not in SuperMelee |
| **SuperMelee** | already ported (MELEE64) | — | Kept as a choice on the title menu |

Content sizes from `uqm/content/base`:

| Content | Size in UQM | Notes |
|---|---|---|
| Dialogue text (27 `comm/*/*.txt`) | 563 KB without labels; 236 KB with `gzip -9` | Melnorme 56 KB, Starbase 62 KB, Pkunk 44 KB; the Probe has the least, 6 KB |
| Alien portraits | 243 x 107 px background and 30–100 animation cels per race | Spathi has 44 cels; `.ani` files list the ambient and talking sequences |
| Music | 27 conversation MODs, plus `space`, `orbit`, `hyper`, `quasispace`, `redalert`, `outfit`, `shipyard`, `starbase`, `introx`, `victory1/2/f` | `tools/mod2sid.py` already converts MODs (M§10) |
| Planets | about 60 planet types, each with a colour map (`.ct`) and orbit pictures | Surfaces are generated, not stored |
| Lander | 60 lander frames, 55 bio animations, hazard and energy-node pictures | |
| Hyperspace | 32 star sizes and colours, 97 ambient frames, 16 flagship facings | |
| UI strings | `gamestrings.txt` 16 KB, plus `uqm.ct` and the star names | |

## 3. What MELEE64 already provides

These parts carry over unchanged or nearly so:

- **The battle engine** (`battle64.c`, `weapons64.c`, `physics64.c`,
  `move_c64.s`, `coll_c64.s`, `math_c64.s`, `render64.c`,
  `render_c64.s`). It uses UQM's fixed-point physics and is bit-exact
  with the C reference.
- **All 25 races** as overlays loaded from disk (M§11), with sprites,
  digitized sounds, ditties and computer players (M§11.3–11.5).
- **The SID music player** with effects and an over-tune for ditties
  (M§10.2), and the MOD-to-SID converter.
- **The disk loader** with the KERNAL switched in (`disk_c64.s`), the LZ
  packer and its in-place unpacker (`tools/pack.py`), and the overlay
  build (`mkovl.sh`, `mksyms.py`). The in-place unpacker is what the
  mode switch uses to start the next program (§5.3).
- **The display seam** (`display.h`) with a fake VIC-II for the host,
  which lets each mode be tested on the PC.
- **The verification system** (M§6): host tests, fuzzing, sanitizers,
  `chkasm`, `chkdata`, the VICE benchmarks and render checks.

Campaign battles need more than SuperMelee battles (§7.11):

- The **flagship** (`sis_ship`). Its weapons, thrust, turning, energy and
  crew come from the modules the player installed.
- The **Sa-Matra** final battle (`lastbat`).
- **Picking the next ship** (`pickship.c`) instead of fleet order.
- Fleets of **up to 14 ships per side** (`MAX_SHIPS_PER_SIDE`). The
  player has up to 12 escorts and the flagship (`MAX_BUILT_SHIPS`), and
  some enemy fleets are endless (`FleetIsInfinite`).
- **Crew that carries over** from battle to battle, and crew salvage
  after a win (`tactrans.c`).
- Battles in a solar system show **that system's planet** (with its
  gravity); battles in hyperspace have no planet.

## 4. Target hardware and media

- **Stock PAL C64**, as for MELEE64 (M§3): 64 KB RAM, 1541 drive, one or
  two joysticks, keyboard. NTSC gets a message and halts. No REU or
  cartridge is required.
- **Several disk sides.** The full game does not fit on one 1541 side.
  MELEE64 alone fills one (about 630 of 664 blocks). The estimate is
  about 6 sides:

  | Data | Estimate (blocks, packed) |
  |---|---|
  | Resident block and the 10 mode programs (shared code stored once per program) | ~400 |
  | Battle ships: sprites, race code (2 slots), digis, pictures (existing) | ~540 |
  | Star table, star names, system tables, planet colour maps, lander and lifeform graphics | ~250 |
  | Mode music (11 tunes, 1.5–2.5 KB each) | ~90 |
  | Dialogue text (563 KB, about 50% with per-phrase compression, §7.9) | ~1100 |
  | Dialogue scripts (27 overlays, ~3–8 KB each) | ~360 |
  | Portraits and animation cels (27 races) | ~430 |
  | Conversation music (27 tunes) | ~215 |
  | Intro, ending and credits | ~350 |
  | **Total** | **~3750 blocks, about 6 sides** |

- **Main format: D81** (decided 2026-12-22, after Phase 0).
  - One 1581 image holds 3160 blocks, so the ~3750 blocks above fit in
    2 images (perhaps 1, if the dialogue packs better), not 6 sides.
  - SD2IEC, Ultimate, Pi1541 and VICE all take D81 images.
  - The 1581 reads a whole track into its cache, so a 1581 fast loader
    avoids the 1541's DOS-job limit (§4 below).
  - The fast loader therefore needs a second drive code for the 1581
    (its CIA bus port and job queue differ). Phase 3 wrote it (below).
  - The 1541 D64 sides below become an optional build (Phase 10).
    MELEE64 keeps its D64. (2026-12-31: `C64D64PLAN.md` replans them
    from the real files: 7 sides, a 1541 sector reader of its own.)
- **Disk layout for the optional D64 build** (checked by `chkdata`):
  - *Side 1 "Ship"*: boot, resident block, all mode programs, star and system
    data, mode music, the flagship and the 25 battle ships. Most of the
    game (flight, systems, landing, starbase, battles) needs only this
    side.
  - *Sides 2–5 "Comm"*: the dialogue of a group of races per side
    (script, text, portrait and music), grouped by where they live on the
    starmap so that one trip needs one side. Each comm side also holds
    copies of its races' **battle ship files**, so a fight after a
    conversation needs no disk swap.
  - *Side 6 "Story"*: intro, ending, credits, and Sa-Matra.
  - The game asks for a side only when a file is missing. Each side
    has an ID file, and the loader checks it before it loads anything.
- **Two drives (device 8 and 9):** planned once, dropped (2027-01-01,
  the user: one drive only). The fast loader needs every other device
  on the bus silent (below), so a second drive is not supported.
- **Saved games** go to a save disk (or a side of the player's choice)
  as small SEQ/PRG files (§7.14). The game never writes to its own
  sides without asking first.
- **Fast loader: required.** Every mode switch loads a whole program
  (§5.1), about 12–20 KB packed, often several times per minute of play
  (Sol → hyperspace → encounter → battle → hyperspace). MELEE64's KERNAL
  loading runs at about 0.4 KB/s, which would make a switch take about a
  minute.
  - Write a small GPL drive-code loader, or use an existing one whose
    licence is compatible with GPL. Its C64 side lives in the resident
    block; its drive code is uploaded at boot.
  - The target is 5–10 KB/s on a 1541: **2–5 s per mode switch**,
    including unpacking.
  - MELEE64's KERNAL loader stays as a fallback for drives the fast
    loader does not support (SD2IEC, IDE64, any drive but the 1541 and
    the 1581), chosen at boot. It works but is slow.
  - **Phase 0 built it (own code, GPL):**
    - `game/drive.s` (then `drive1541.s`) runs in the 1541 at $0500. It finds the file in
      the directory, reads each sector with a DOS job, and sends it 2
      bits at a time on CLK and DATA, clocked by the C64 on ATN.
    - `game/res_c64.s` (`res_load`) is the C64 side. Each byte costs about
      145 cycles, so one sector takes about 39 ms.
    - The C64 acknowledges each sector at its end. The drive holds the
      last bits until then, because a bad line may delay the C64's read.
    - The boot uploads the drive code after it finds "1541" at $E5C4 with
      M-R. Before each file, `res_load` checks the code is still there
      ("FL" at $0503); if not, it falls back to the KERNAL.
    - All loads go through it, including BATTLE's ship files. A KERNAL
      LOAD would let the DOS put its buffers over the drive code.
  - **Measured** (VICE, true drive emulation):
    - Each sector takes about 93k cycles at interleave 10 (DOS job: the
      job pickup, the header search and the GCR decode).
    - A smaller interleave is slower: each sector misses a revolution
      (`tools/d64il.py`; 4–7 all measured worse). Interleave 10 stays.
    - The switch unpacks while the file still loads (§5.3).
    - Switch times: MELEE (25 blocks) 5–7 s, BATTLE (81 blocks) 10.2 s.
      The KERNAL fallback takes about 17 s and 55 s on a 1541.
    - With VICE's virtual drive, where loading costs almost nothing, the
      times are 1.75 s and 5.95 s: that is the bit-gamma unpack alone,
      about 172 cycles per output byte.
  - **What is left for the 2–5 s target** (open; see §12):
    1. A byte-oriented pack format (LZ4- or LZSA-like, about 20–40
       cycles per byte), so the unpack hides behind the drive.
    2. Our own sector reader in the drive: read whichever sector comes
       next on the track and decode the GCR in the drive, instead of DOS
       jobs. That is about 3 times the sector rate.
    3. Keep mode programs small: under 40 packed blocks loads in about
       4 s even now.
  - **Phase 3 added the 1581's drive code** (2026-12-23; the switches
    through the KERNAL had taken 41–57 s):
    - The same source, `game/drive.s` with `DRIVE=1581` (drive81.bin,
      409 bytes). It uses the same wire protocol and C64 side and lives
      at the same place ($0500–$06FF: the 1581 DOS keeps its channel
      buffers at $0700–$09FF, the BAM at $0A00–$0BFF and the track cache
      at $0C00–$1FFF).
    - What differs: the port is the CIA's $4001 (the same bits as the
      1541's $1800). Its ATN acknowledge has the opposite sense (clear
      while ATN is low). Its IRQ only notes an ATN (bit 0 of $76), which
      the code clears at the end unless ATN is low then. A sector is the
      ROM's job routine at $FF54 (job $80, track and sector at $0B/$0C),
      which runs it at once through a BRK, and leaves the I flag as it
      found it: the code must `sei` after it, or the drive's timer IRQ
      makes it miss ATN changes. The directory starts at 40/3.
    - The boot is built for its disk: D81 boots (UQM64) find "1581" at
      $A6E7 with M-R and upload drive81.bin; MELEE64's D64 boot finds
      "1541" and uploads drive.bin.
    - Each game also has its own resident block: MELEE64's `res.bin`
      names only its 2 programs, so its boot stays 7 blocks (its D64 has
      no block free) while UQM64's `resuqm.bin` grows with each program.
    - **Measured** (VICE, true 1581): a switch takes 8.6–11.3 s (HYPER
      11.3, SOLARSYS 8.6, ORBIT 8.7), 4–6 times faster than the KERNAL.
      The drive is not what limits it: the C64 finds the next sector
      ready (a 12-cycle wait) except once every 20 sectors, when the
      1581 reads the next track side into its cache (0.19–0.26 s). The
      C64 itself takes about 90,000 cycles a sector: about 41,000 to
      receive it (about 160 cycles a byte) and about 50,000 to unpack
      it (about 125 per output byte).
    - So the 2–5 s target now needs the C64 side faster: the
      byte-oriented pack format (1. below; about 2.5 s less per switch)
      and a faster transfer (with the screen blank, a fixed-time 2-bit
      transfer with one handshake per byte, about 40–60 cycles a byte;
      about 2 s less). The 1541 needs both too, and its own sector
      reader as well.
    - The switch now blanks the screen, so a switch from a program that
      did not blank it loses no time to bad lines.
  - **The loader after Phase 9** (2026-12-25; UQM64 only, MELEE64's
    `res.bin` and `drive.bin` are byte for byte as before):
    - **Receive:** `rcvat` in `game/res_c64.s` takes a sector's bytes
      straight to their place, about 77 cycles a byte (was about 160).
      Each 2-bit pair is still clocked by an ATN change, so bad lines do
      no harm and in-program loads keep the screen on. The bits'
      constant part is computed once per file (`ffix`).
    - **Pack format:** UQM64's programs use `tools/lzb.py`, a
      byte-oriented LZ (LZSA1-like) with an optimal parse, about 8%
      bigger than the bit format. `game/unlzb.inc` unpacks it at about
      37 cycles an output byte (the bit format: 125). It reads a token
      through one index and advances its pointers once per token. It
      checks its input only when the read pointer enters a page
      (`unp_page`, which also takes any sector already waiting, so the
      drive reads on). `$01` is `$35` for the whole unpack.
      `make unlzbcheck` (part of `make test`) runs it on the host in a
      small 6502 emulator (`tools/m6502.py`): each program unpacked as
      the switch does, against `lzb.py`'s decode, and its cycles.
    - **Directory cache:** the 1581 code keeps the files it found
      (CRC-16 of the name, first track and sector; 176 entries in
      $0740–$09FF, 202 since the fill below), so a file loaded once is
      found again without
      reading track 40. `tools/chkhash.py` checks at each D81 build
      that no two names on a disk (and no saved game's) share a hash.
      `make hseed` picks another seed if one ever does. The C64 sends a
      flag with each name: SLIDES's disk prompts and the error retry
      empty the cache; the saves' re-upload of the drive code empties it
      too.
    - **The cache filled at once** (2026-12-31): a search cost about
      0.75 s a file (track 40's sides read, seeks there and back), once
      per file and again after each disk swap or save. Now the first
      miss reads the whole directory and caches every file in it (the
      first 202, in the directory's order, which puts the programs and
      overlays first), then looks again; a file past them is searched
      for as before and cached over the entries from the 40th on (the
      first 40 stay). The hash is a subroutine for both names
      (`hname`, `hash`), `cput` takes the entry's track and sector
      itself. The cache's room: hash low bytes in buffer 1
      ($0400–$04C9), the rest after the code ($07A0–$09FD); the code
      grew to 666 bytes (the boot file 8 → 9 blocks; the game disk now
      0 blocks free). ORBIT's entry on the trip disk went from 17.26 s
      to 15.21 s (`orbtopo`'s load 1.52 → 0.82 s, `orbsph`'s 1.31 →
      0.60 s, the system generator's 1.37 → 1.05 s).
    - **Measured** (VICE, true 1581, `make vice-trip`): the switches
      take 4.6–6.8 s (HYPER 6.3, SOLARSYS 6.6, ORBIT 6.1–6.5, LANDER
      4.6); they took 7.8–11.7 s. Through the KERNAL (`make
      vice-trip-kernal`, VICE's virtual drive) 3.1–4.9 s (was 4.3–6.8).
      A repeated small load (a picture) takes 0.11 s instead of 1.75 s.
    - **What limits it now** is the drive: the C64 waits for it about
      38% of a switch, receives 38% and unpacks 18%. The drive's time
      per block is the transfer (about 20 ms), reading the track side
      into its cache (about 15 ms a block, a side every 20 blocks) and
      its job (about 5 ms). The files lie in sector order (interleave
      1), so each side is read once. What is left: a fixed-time transfer
      while the screen is blank (about 0.9 s less per switch, but in-
      program loads keep the screen on, and the resident block has no
      byte free), sending straight from the 1581's track cache (about
      0.4 s, on the ROM's internals) and a denser format.
  - **The last count's hold** (fixed 2027-01-01, found by `make
    vice-play`): after a file's last count (0, the end; $FF, not found)
    the drive left its code at once (after $FF: 20 microseconds). The
    C64 reads the last pair 18 cycles after its ATN change, but a bad
    line and sprites can come between, with the screen on (the menus'
    and the credits' loads). It then read the freed lines: $FF became
    $3F, a count, and its next ATN changes made the 1581's DOS answer
    on the lines: garbage without end, stored past $FFFF into $0000
    (the CPU port's direction: BASIC in, a crash in its ROM). The
    directory cache made it show: a miss used to read the directory
    (0.75 s), now it fails within a few hundred microseconds. Seen
    about once in 40 swaps to the save disk (`ssfl2`, which is meant to
    fail there), and as a crash at the end of the credits (the game
    disk asked for while the story disk is in). The 1581's code now
    holds the last pair 160 microseconds after both counts (no byte
    more; `drive.bin`, the 1541's, unchanged).
  - **Two drives:** the ATN-clocked transfer needs every other device on
    the bus to ignore ATN, because a second drive pulls DATA in answer.
    Not supported: one drive only (the user, 2027-01-01).
- **Later builds** (Phase 10, optional): the 1541 D64 sides above, and an
  EasyFlash cartridge image (1 MB). Both use the same file names through
  the loader.

## 5. Architecture

### 5.1 Separate programs, shared source

The game is a set of **separate mode programs**. Each is linked on its
own, with its own memory map (`<mode>.cfg`), and has all of RAM except
a small fixed **resident block**. Switching mode loads the next program
over the current one, for example from Sol (SOLARSYS) to hyperspace
(HYPER).

```
 RESIDENT BLOCK (fixed address in every program, ~3 KB)
   game state (GLOBDATA, ~2 KB), fast loader (C64 side; the drive code
   is uploaded at boot), KERNAL fallback loader, unpacker,
   mode-switch routine, disk-side check
       |
 MODE PROGRAMS (one in RAM at a time)
   TITLE    title, new game, load, intro, ending, credits
   MELEE    SuperMelee menu (MELEE64's menu, then it switches to BATTLE)
   BATTLE   MELEE64's battle + campaign additions (pick ship, flagship)
   HYPER    hyperspace and QuasiSpace
   STARMAP  the starmap
   SOLARSYS solar system, orbit, scan, planet report
   LANDER   planet surface
   COMM     dialogue engine
   STARBASE starbase menu, outfit, shipyard
   MENU     devices, cargo, roster, save and load
       |
 SUB-OVERLAYS (loaded by a mode program, linked against its symbols)
   BATTLE: race code (2 slots, as now); COMM: the race's script,
   text banks, portrait cels; SOLARSYS: special system generators
```

**Code is shared at the source level, not in RAM.** One copy of each
source file is compiled into every program that needs it:

| Shared source | Used by |
|---|---|
| IRQ, music player, SID effects, input, keys, text printing, status panel, math (`math_c64.s` mul/div/sine, `sqrt_c64.s`, `phys_c64.s` arctan and velocity), Park-Miller RNG, clock and events | all programs |
| Element engine: `battle64.c` element pool, `move_c64.s`, `coll_c64.s`, gravity, `physics64.c`, soft sprites and double-buffered screen (`render64.c`, `render_c64.s`) | BATTLE, HYPER, LANDER |
| Bitmap drawing, 4x8 font, raster split | SOLARSYS, STARMAP, COMM, STARBASE, MENU, TITLE |
| Digi player | BATTLE (others if they play samples) |

A bug fix is made once, and every program that uses the file rebuilds
with it. **UQM runs hyperspace with the battle loop** (`starcon.c` calls
`Battle()` with `IN_HYPERSPACE`), and the lander also uses elements, so
HYPER and LANDER reuse MELEE64's element engine through its sources.

Why separate programs:

- **The battle stays as MELEE64 built it.** BATTLE is today's program
  minus the SuperMelee menu. Its checksums and render hashes keep
  proving it bit-exact, and no other mode can take its RAM.
- **Each mode has its own memory budget** (~40 KB of program and data).
  A mode that grows cannot break another, and `make prg` reports each
  program's free space on its own.
- **Each mode is built, tested and benchmarked alone,** starting from a
  saved game state (host build, `vice-<mode>` targets).

What it costs:

- **Loading time.** Every switch loads a whole program, 20–35 KB
  unpacked, about 12–20 KB packed. The **fast loader is therefore
  required** (§4). The KERNAL fallback works, but takes about a minute
  per switch.
- **Disk space.** Shared code is stored once per program, about 100–150
  more blocks in all (counted in §4).
- **No RAM state carries between modes.** Each program rebuilds its view
  from the game state (§5.4), so a mode is entered the same way from a
  switch, a load, or a test.

### 5.2 Memory map (proposal; Phase 0 confirms it)

Only the resident block and the zero-page and stack areas it uses are
fixed. Everything else belongs to the mode program in RAM.

| Area | Engine programs (BATTLE, HYPER, LANDER) | Bitmap programs (SOLARSYS, STARMAP, COMM, STARBASE, MENU, TITLE) |
|---|---|---|
| $0002–$00FF | zero page of the program; a few fixed bytes for the loader | same |
| $0200–$07FF | LOWBSS tables, C stack | same |
| $0801–$B1FF | **the mode program** (code, data, BSS); UQM64's end at $B17F (2026-12-30), MELEE64's at $B1FF | same |
| $B180–$B1FF | UQM64: the recent worlds' list (`RES_WORLDS`, `game/worlds64.h`, §5.4) | same |
| $B200–$BFFF | **resident block** (`game/res64.h`): loader, unpacker, mode switch at $B200–$B67F (UQM64's 1,152 bytes: all of it), its state at $B680, the UQM game state at $B6E0–$BFFF (2,311 bytes; the group pool 896 of them). Phase 3 moved it down a page from $B300 for the IP groups | same |
| $C000–$CFFF | screens A/B, character set (as now) | screen matrix, text character set, sprite pointers |
| $D000–$DFFF | ship sprites (RAM under I/O) | buffers: unpacked text bank, portrait cels |
| $E000–$FEFF | race code slots, HIBSS | **hires/multicolour bitmap** ($E000–$FF3F) |

The VIC stays in bank 3 ($C000–$FFFF) in every program.

*Phase 5:* COMM is a text-mode program: code and data at $0801–$73FF; the
script overlay at $7400–$B1DF (packed in place, unpacked to its start;
both a page lower since 2026-12-30, $7380 and $B160, for `RES_WORLDS`;
from Phase 6 the starbase's overlay `sb` uses the same slot);
the screen at $C000 with the ROM's mixed-case characters copied to
$C800; the disk's save area at $C400–$C6FF; the unpacked text bank at
$E000–$FDFF; `g_comm_out` (the test's result) at $FF40.

**BATTLE must make room for the resident block.** The block takes about
3 KB at the top of the program area, where MELEE64's BSS ends today
($BE34, with 459 bytes free). The room comes from:

1. Moving the SuperMelee menu and fleet screen into the MELEE program.
   `menu64.o` is 2.1 KB of code, and part of `game64.o` (3.2 KB) is menu
   drawing, so about 3–3.5 KB is freed.
2. Using the 1.5 KB still free in the old packed-sprite area.
3. If needed, moving the digi buffers (3 KB) into the race slots' tails,
   as the Pkunk's `e16` already does (M§11.5).

The campaign additions to BATTLE (pick ship, 14-ship fleets, crew
carry-over) must fit in the same budget. The flagship and the Sa-Matra
are race code in the slots and cost no program RAM.

**Phase 0 must link BATTLE with the resident block before any other mode
is built.**

### 5.3 The mode switch

1. The program sets `CurrentActivity` and the next mode in the game
   state, as UQM does, and calls the switch routine in the resident
   block.
2. The routine stops the IRQ and the SID, switches all RAM in, and
   checks the disk side (§4).
3. It loads the next program's packed file so that it ends just below
   the resident block, and unpacks it upward from $0801 in place
   (`tools/pack.py` already supports in-place unpacking, M§11.1; today's
   unpacker places the data to end at $CFFF instead).
4. It jumps to the program's entry. The program starts its own IRQ and
   music, then builds its view from the game state.

**As built in Phase 0** (`game/res64.h`, `game/res_c64.s`, `game/boot_c64.s`,
`game/crt0_prg.s`):

- `res_switch()` (RES_BASE + 0) starts program `g_res.next`.
  `res_load` (RES_BASE + 3) has the same interface as the KERNAL's LOAD.
- A mode program file is written by `pack.py --stream RES_BASE`. Its
  layout is: at the load address L, the entry; then the packed data;
  then L again, ending exactly at RES_BASE.
- With the fast loader, the unpacker starts after the first sector. It
  waits for more input only when it runs out (`UNP_STREAM` in
  `game/unpack.inc`), and each sector is acknowledged at once. So the
  unpack runs while the drive reads the next sector.
- UQM64's switch (2026-12-25) unpacks `tools/lzb.py`'s format with
  `game/unlzb.inc`. It asks for input only when its read pointer enters
  a page (`unp_page`: the input there up to 2 pages on, any waiting
  sector taken), §4.
- In-place unpacking stays safe: the output stays below the read
  pointer, and the read pointer stays below the load pointer.
- With the KERNAL, the switch loads the whole file and then unpacks it,
  finding L at RES_BASE − 2.
- An error flashes the border until fire or SPACE, then tries again.
- The switch's time (CIA #2 timers A+B cascaded) goes to `g_res.sw_time`.
- `make vice-switch` and `make vice-switch-kernal` run 5 switches of
  PRG_AUTOTEST builds and report each time.
- Each program starts from `crt0_prg.s` (no KERNAL output). It must run
  the constructors before `zerobss`, because BSS overlaps the ONCE
  segment that holds them.

Sub-overlays are linked against the label file of their program
(`mksyms.py`, as race code is today against `melee64.lbl`).
`chkdata` checks that each sub-overlay on the disk was linked against
the program build on the same disk.

### 5.4 Game state

- `GLOBDATA` is ported as a packed C89 struct in the resident block:
  - `SIS_STATE`: modules (16 module, 11 drive and 8 jet slots), crew,
    fuel, landers, cargo elements, bio data, devices, escorts (up to 12),
    position, names.
  - `GAME_STATE`: the 1238 state bits (155 bytes), `CurrentActivity`,
    the clock, the encounter queue (16), the IP group queue, and fleet
    info per race (strength, location, destination, growth, alliance).
  - Estimate: **about 1.5–2 KB.** It is the only data that survives a
    mode switch.
- The flag table (`ADD_GAME_STATE` in `globdata.h`) is generated into
  `game/state64.h` by a tool. The C64 code then uses the same names and
  bit positions as UQM, so the comm scripts compile almost unchanged.
- **Per-planet persistence.** UQM's `starinfo.dat` keeps, for each
  planet visited, masks of the minerals, energy and bio already taken
  (`STAR_BUFSIZE`, up to 47 KB). On the C64 it becomes a sparse list,
  one record per planet visited: star (2 bytes), planet and moon
  (1 byte), three 32-bit masks. It is kept in the game state (≤ 1 KB,
  oldest dropped first) and saved with the game. *As built
  (2026-12-30, `game/worlds64.h`):* a list of 3 to 15 bytes per world
  (the star, planet and orbit in 2 bytes, a byte saying which masks
  follow, the masks that are not 0), the newest last. The RAM keeps the
  newest that fit in 124 bytes (`RES_WORLDS`, $B180–$B1FF: about 8 to
  17 worlds; the programs end at $B180 now); each save keeps the whole
  list, up to the file's room (about 4.5 KB: 300 to 640 worlds),
  §7.14.
- The game state's layout is generated into one header used by every
  program, and the resident block's address is checked by each
  program's link (`chkasm`), so two programs can never disagree about it.

### 5.5 Coding rules (inherited)

- C89, no floats, `gcc -std=c89 -pedantic-errors` clean (M§5.2).
- The **C reference** runs on the host through the display seam. 6502
  kernels must match it (render hashes, state checksums).
- Overlay rules (M§11.2): no two side-effecting calls in one argument
  list, no `/` or `>>` on negative values, no `long` in overlays.
  Exception: Park-Miller and the scan masks use the program's 32-bit
  helpers.
- A shared source file must not depend on which program it is in, except
  through a build define named for the program (`-DPRG_HYPER`). Each
  program's host build runs the same tests as its C64 build.
- Strings are stored as screen codes in the converted data. No `printf`.
- **cc65 2.18 makes `int` plus or minus `unsigned char` unsigned** (C89
  makes it `int`). A negative sum then compares, divides, shifts right and
  widens to `long` as a large positive number. Store such a sum in a
  signed variable before using it that way, or cast it (`(ph_i16) (x +
  w)`). Phase 3 found it: a planet left of the screen collided with
  everything (`ss_intersect`).
- **cc65 2.18's optimizer can store through a pointer set on one path
  only** (2026-12-31): after `if (r || p[0] != x ...)` it stored
  `p[0] = ...` through `ptr1`, which only the comparisons had loaded with
  `p`; the path of `r` left `ptr1` at whatever the last call put there
  (§7.14, the blank save disk). Bytes stored to a constant address after
  such a condition: copy them (`memcpy`) or store them in a function of
  their own. The release builds were scanned for the pattern (a
  `(ptrN),y` reached on a path without a store to `ptrN`): none left.

### 5.6 RAM: where more can come from (investigation, 2026-12-30)

Free below the resident block ($B200) now: HYPER 17 bytes (check 97),
LANDER 216 (check 57), BATTLE 654, SOLARSYS 1,137 (check 225), ORBIT
1,480, STARMAP 5,983, COMM 16,227, SLIDES 18,363. Measured with a
reachability pass over each program's own build (every C module compiled
again with its flags; a node per function and data label, sizes from
ca65's listings, equal to the link maps; roots: `main`, whatever the
assembler modules and the overlays' maps import, pointers in data).

- **cc65's options give nothing:** `-Ors` (as now) is the smallest;
  `-Or` and static locals (`-Cl`) make every program larger (LANDER
  +46 bytes, SOLARSYS +542, ORBIT +1,192 with `-Cl`).
- **Code linked but never reached** (the game builds):
  - LANDER 2,246 bytes: `lnd_checksum` 678 (the check's), `gstate64.c`'s
    `ActivateStarShip`, the `LOG`/`UNIVERSE` conversions, `esc_set`,
    `get`/`setGameState32`, `mul625` (about 1,280 together),
    `physics64.c`'s `set_angle`, `squared`, `set_vector` (284).
  - ORBIT 3,264: the check's sums (`orb_checksum` 411, `bm_hash` 257,
    `side_checksum` 204), `bitmap64.c`'s `bm_clear_rows`,
    `bm_cell_prio`, `bm_cell_bg` (410), `physics64.c` (about 660),
    `gstate64.c` (about 700), `clock64.c` (244), `grp_random_wipe` 198,
    `AddInitialGameEvents` 88.
  - HYPER about 450 in its main RAM (`hy_star_at` 147,
    `hy_screen_dx`/`dy` 68, `MoveGameClockDays` 43, `fleet_color` 24:
    the pass gave it the 185 bytes of `fleet_name`'s strings after it)
    and 186 in its `HICODE`.
  - BATTLE 335 (`display_c64.c`'s stubs, `b64_ship_element`,
    `r64_short_name`); SOLARSYS 275 (`physics64.c` 246).
  - The way in: the `#if` guards per program that `gstate64.c` and
    `bitmap64.c` already use for SOLARSYS (no new mechanism).
- **Code that runs only as a program starts** (the bytes reachable only
  through that call from `main`): LANDER `ld_begin` 1,214, `lnd_start`
  1,129, `ld_nodes` 654, `ld_chars` 493 (about 3.5K; its upper RAM is
  full once the sprites are in, so it needs a start overlay or a file
  part like SOLARSYS's `ENTCODE`); BATTLE `r64_init` 1,726; HYPER
  `hr_init` 937 and `hy_enter` 596 (its `GEVSLOT` already holds the new
  game's code, `HINEWCODE`: the same can hold these); ORBIT `orb_load`
  922, `orbr_init` 708.
- **ORBIT's rare events:** `gameevr64.c` (3,581 bytes) is linked whole;
  HYPER and SOLARSYS load it as a file when an event falls due
  (`GEV_LOAD`, `gev/gevh`, `gev/gevs`). The same in ORBIT: about 3.5K.
  **Done (2026-12-30), further:** ORBIT moves the clock only once in a
  game (the Talking Pet's hypnosis ends: `ZapToUrquanEncounter`), so
  the clock and all the events are its file `gevo` (`ORB_GEV`; see the
  orbit view's entry speed below); the program keeps `ValidateEvent`.
- **Small areas left:** LOWBSS free LANDER 384, STARMAP 280, BATTLE 160
  (and HIBSS 250; the game's `battlec` 8 and 4 since the warp, §7.11),
  SOLARSYS 36, HYPER 28, ORBIT 6: BSS moved there frees
  as much below $B200. LANDER's start-up unpacker at $FE00–$FF1F (288
  bytes) and $FF20–$FFF9 (218) are free once it runs (variables written
  before read, as SOLARSYS's `TOPBSS`).
- **Data:** LANDER's `TFB_Random` table (768 bytes; the map overlay
  steps it for every 4 cells, so `RAND_SHIFT` would slow the landing's
  start); HYPER's star table (502 × 8 bytes, sorted by y: 7 bytes or a
  y delta would save 0.5–1K, decoded each frame).
- **Not worth it:** the resident block ($B200–$BFFF) holds the switch,
  loader and unpacker (1,152 bytes) and the game state (2,311): a byte
  saved there is a byte for every program, but the state must survive
  the switches and the code is already tight.

**Looked at again (2027-01-01).** Free below $B180: ORBIT 8,302,
LANDER 5,182, STARMAP 2,105, battlec 1,045, SOLARSYS 706, HYPER 706
(COMM 15,919 and SLIDES 18,227 load their overlays there). The
reachability pass over the game builds, with their overlays' maps as
roots, finds nothing worth taking: SOLARSYS 23 bytes, HYPER and
battlec none. STARMAP has 1,178 unreached bytes and links the clock and
all the events (5 KB) only for the debug keys' days; it needs no room.
- **ORBIT's main RAM is unused while `orbtopo` runs** (its fixed
  buffers are all at $C400 and up): `orbtopo`'s variables (655 bytes)
  could go there and leave the overlay 779 bytes of code room (124
  now), as could the sorted fault groups' tables (about 1 KB) that
  would speed the half map's faults (48% of it). Done the same day
  (§11, "ORBIT's turning planet": the faults sorted into $9D00-$B0FF,
  some of `orbtopo`'s variables at $9B00; `tools/omain.py` checks that
  each ORBIT build's BSS ends below $9B00).
- **The disk:** the race code and the solar systems' generator overlays
  (`ssfl*`, `ssgen*`) still pack to 57% (about 75 and 25 blocks); the
  text, the portraits and the programs are packed already.

**Done (2026-12-30): the unused code and the free areas.**

| Program | Free before | Free after |
|---|---|---|
| HYPER | 17 | 399 |
| LANDER | 216 | 3,691 |
| BATTLE (campaign) | 654 | 1,320 |
| SOLARSYS | 1,137 | 1,389 |
| ORBIT | 1,480 | 4,738 |

- The unused functions are left out per program with guards on
  `__CC65__` and the program's define, so the host's tools and checks
  keep them all: `gstate64.c` `GS_NO_*`, `physics64.c` `PH_NO_*`,
  `clock64.c` `CK_NO_*`, and single `#if`s in `bitmap64.c`, `grp64.c`,
  `gameev64.c`, `hyper64.c`, `input_c64.c`. The checks' own sums
  (`lnd_checksum`, `orb_checksum`, `side_checksum`, `bm_hash`,
  `hy_star_at`, `AddInitialGameEvents`, `InitGameClock`) stay in the
  check builds (`LND_RCHK`, `OR_RCHK`, `HY_RCHK`). BATTLE's are left
  out only with `UQM_CAMP`: MELEE64's files stay byte for byte the same.
  HYPER drops `fleet_color` (`FLEET64_NO_COLOR`, `tools/mkfleet.py`).
- **The overlays take cc65's run-time routines from the program's
  labels** (`tools/mksyms.py`). A routine whose last caller in the
  program is left out goes with it, and the overlay links its own copy.
  ORBIT's `orbtopo` then overflowed its slot by 39 bytes, so ORBIT keeps
  `toslong`, `tossubeax` and `mulax6` (`OR_LDFLAGS`, `--force-import`).
  LANDER's `lndtopo` has room: it takes six routines of its own (200
  bytes, ending at $FC58 below the unpacker; 142 bytes more on the
  disk). After a change like this, compare the overlays' maps for new
  `c64.lib` modules.
- LANDER: $FDC0–$FFF9 (its sprites end at $FDBF; the unpacker at $FE00
  runs only as the program starts) is `LTOPBSS` (prg.cfg `LTOPRAM`),
  zeroed by `main` after the last `top_unpack`: `lnd`, the nodes'
  characters and colours (`ld_ncol`, `ld_node_ch`, `ld_n_ch`,
  `ld_ground`), the collision masks; 551 of its 570 bytes. Its sound
  effects moved from $0580 to $0610 (`LND_MUS`), and the lava cells'
  lists (144 bytes) went into the LOWBSS below them.
- BATTLE (`UQM_CAMP`): the collision lists `c_*` and `grav_list` (225
  bytes) in HIBSS (now to $FFE0), the fleets' tables and `g_row40` (106)
  in LOWBSS (to $06C9). Both are zeroed by `irq_install`, before any
  use.
- The game disk: 28 blocks free (16 before).
- Still open: the start-only code, ORBIT's rare events as a file, the
  data trade-offs (above).

**Done (2026-12-31): the start-only code (LANDER), HYPER's main RAM.**

| Program | Free before | Free after |
|---|---|---|
| HYPER | 250 | 717 |
| LANDER | 2,606 | 5,633 |

- **The list above was wrong for HYPER and BATTLE.** HYPER's `hy_enter`
  also runs from `hy_return` (after each stub's hold and portal), and
  `hr_init` after every load into its slot (an event's file, the
  music), so neither can live in that slot. BATTLE's `r64_init` runs up
  to three times and is MELEE64's code (its files must stay the same).
- **HYPER:** `stub_message` (406 bytes) and `encounter` (61) went under
  the KERNAL (`HICODE`, the file `hyhi`, loaded before the main loop
  calls them). The slot after it shrank to `GEV_HY_SIZE` $0E50 (the
  events' file takes 3,639 of its 3,664 bytes), so `hyhi` ends at
  $F4B2.
- **LANDER: its start code in two parts of the file's `ENTRY`**
  (unpacked to $E300 by the switch; the KERNAL out first, so `main`
  reads it after `irq_install`).
  - `ld_begin` and `lnd_terrain` (1,208 bytes, `ENTCODE`/`ENTDATA`)
    run where they are, before the map's overlay is loaded: the
    overlay starts at $E000, over them (`ld_begin` is done with by
    then), and its generator's work takes $C000–$DFFF.
  - `ld_chars`, `lnd_start`, `list_init`, `ld_nodes` and their tables
    (`lnd_lava`, `fill`, 1,939 bytes: code `LNDLATE`, tables
    `LNDLATERO`) need `lnd` and the nodes' tables in `LTOPBSS`, so they
    run after the last file is in. **The code and the tables need two
    segments:** with one, cc65 puts a function's `static const` tables
    at its label, and the call runs them. `main` copies them into the elements' pool (`lnd_obj_pool`,
    3,264 bytes, unused until `lnd_start`), and then into the screens'
    RAM at $C000–$C7FF (`LATERUN`: drawn after them, the display off).
    The pool is then zeroed again, as `zerobss` left it. `dot` stays in
    the program (the screens' 2K is full).
  - `tools/mklander.py` puts the two tables in their segments under
    `LND_START_SEGS` (LANDER's own build only; ORBIT's `lnd_terrain`
    stays where it was).
- Not done: ORBIT's `orb_load`/`orbr_init` (ORBIT has the most room).

## 6. User interface on 40 columns

- **Controls.**
  - Joystick 1 drives every mode: fire selects or shoots, and a long
    fire press or SPACE opens the flight menu.
  - The keyboard works everywhere: cursor keys, RETURN, SPACE,
    RUN/STOP to go back, F1–F7 as menu shortcuts.
  - Text entry (captain and ship names, starmap search) needs the
    keyboard.
  - In battle, joystick 2 is the second player in SuperMelee only.
- **Screen layout.** UQM's 320x240 screen has a 242-px view on the left
  and a status panel on the right (`sis.c`). The C64 keeps that split:
  - a view of 32 columns, as the battle already uses;
  - an 8-column **status panel**: crew, fuel, landers, date, location
    and the current menu, using the same panel code in every mode.
- **Text.**
  - The 8x8 font (`font64.h`, 40 columns) is for menus and subtitles.
  - A 4x8 font in bitmap modes is used where UQM shows long lists: the
    cargo list, the planet report, the starmap search.

## 7. Mode by mode

Each mode lists the UQM sources, the C64 design, the data, the planned
reductions and how it is checked.

### 7.1 Title, new game, load, SuperMelee

- **UQM:** `restart.c`, `gameopt.c`.
- **Title menu:** NEW GAME, LOAD GAME, SUPER MELEE, CREDITS. SUPER MELEE
  switches to the MELEE program (today's MELEE64 menu), which switches
  to BATTLE for each battle and back. The battle is unchanged.
- *As built (2026-12-27; the user chose disk 2):* the title's menu is
  New Game, Load Game, Super Melee (`menuovl64.c` title; UQM's credits
  are the end's). SuperMelee lives on the **story disk**
  (`uqm64s.d81`), so the game's disk keeps its room: there MELEE
  (`melee_u`, MELEE64's menu built `-DUQM_MELEE`, 29 blocks),
  MELEE64's BATTLE with its loading pictures (`battle_u`, the same
  `battle.prg` packed for UQM64's resident block, 88 blocks), the ship
  files, the race overlays (`ovl/`, MELEE64's), the sounds and the
  pictures `p??`: 730 blocks, 2,198 left. *(2027-01-02: `battle_u` is
  its own build of MELEE64's BATTLE, `-DUQM_WARP`, for the ships' warp
  in (§7.11), with its race overlays `ovlu/` linked against it;
  MELEE64's files stay as they were.)* Super Melee asks for disk 2
  ("Insert disk 2 (the story disk) and press fire", RUN/STOP back to
  the menu); fire looks for the intro's script `si` on the disk in the
  drive (the loader's directory cache flushed: `res_state.fast` bit 7)
  and says "Not disk 2" when it is not there. Found, the menu answers
  `SBR_MELEE` and COMM switches to MELEE (`main_comm.c` dispatch).
  MELEE's mode screen adds "RUN/STOP: BACK TO THE TITLE"
  (`game64.c` game_menu returns 1); `main_c64.c` uqm_title then asks
  for disk 1 until its boot file `uqm64` loads, clears `g_res.u` and
  `game_ok`, and switches to COMM, which shows the title. MELEE64's
  own disk and programs are unchanged byte for byte (`melee.prg`,
  `battle.prg`, `melee64.prg`, `melee64.d64`, `res.bin`, `drive.bin`).
  - Checks: `test_sbui` (the title on the host: disk 1 refused, "Not
    disk 2", back, a new game; with `si` there, `SBR_MELEE`);
    `make vice-melee` (`tools/vicemelee.py`): the title, Super Melee,
    the prompt; disk 2 attached, fire: MELEE from COMM; CPU vs CPU
    (`game64.c` melee_script, a test's keys): MELEE64's BATTLE from
    disk 2, its frames counting (`SHOT_melee.png`); cut short to MELEE;
    disk 1 attached, RUN/STOP: COMM's title, no game. 16 s with warp.
- **New game:** name the captain and the flagship (`outfit.c`
  `onNamingDone`), then the intro (§7.15), then the start state from
  `InitGameStructures`: Sol, near Pluto, 17 Feb 2155.

### 7.2 Flight menu and status panel

- **UQM:** `menu.c`, `sis.c`.
- **Flight menu:** Scan (in orbit), Starmap, Devices, Cargo, Roster,
  Game (save/load/quit), Navigate. It is a column in the status panel,
  driven by joystick up/down, and is shared source in every flight
  program (HYPER, SOLARSYS). Choosing Devices, Cargo, Roster or Game
  switches to the MENU program, which returns to the program it came
  from.
- **Status panel:** drawn by one shared source file that every program
  compiles in,
  with the same fields as `sis.c` (`DrawStatusMessage`, flagship
  modules shown as a small icon row).
- **As built (Phase 8):** there is no MENU program. The ship's menu is
  COMM's overlay `mn` (§7.12), opened with **M** in HYPER and in
  ORBIT's scan menu, and with **fire** in SOLARSYS (as UQM's own fire
  there). The flight program saves its state as for a conversation
  (HYPER: `hy_save`; SOLARSYS: `ss_save`, the groups parked; ORBIT:
  the groups parked, `in_orbit` kept) and calls COMM with
  `g_uqm.comm = COMM_MENU`. The menu goes back with the same value, and
  the program goes on as it was (ORBIT: no encounter, as back from the
  lander). Scan and Starmap stay where they were (ORBIT's scan menu,
  HYPER's fire).
- **As built (2026-12-27): the ship's lines.** HYPER's panel (10
  columns of its 3x5 font) shows CREW (the flagship's, `crew_enlisted`)
  and ESCORTS (how many ships fly with it) under FUEL; the date moved
  down to row 12, AUTOPILOT to 13 (`hyrender64.c` draw_panel).
  SOLARSYS's bitmap panel shows "Fuel" (to the hundredth, as HYPER's),
  "Crew" and "Escorts" under the planet's line (`ipdraw64.c`
  SHIP_LINES; its test build, SS_RCHK, has no room for them). Both are
  drawn as the program starts or draws its view again: the crew and
  the escorts change only in other programs (a battle, the starbase).
  Totals only, no line per ship (the choice made: the layout kept). The
  room came from the rare game events, now a file each program loads
  when one falls due (§7.13, and §7.16 "HYPER and SOLARSYS").
- **As built (2026-12-30): UQM's status panel.** The panel now looks
  like UQM's (`status.c`, `flagship.c` DrawFlagshipStats; the user
  chose the solar system first, and UQM's ship icons).
  - **SOLARSYS** (`SS_PANEL`): cells 32..39 (cell 31: black, as the
    space, cleared as the view's ovals clip at x 256; a grey margin
    until 2027-01-02, the user: one character too wide). `ip_panel` draws the star's
    name, the position and the planet (rows 0..3), the captain's box
    (CAPTAIN, the captain's name, the ship's name: rows 5..7) and the
    date's green bar (row 22, `ip_date`, called from the main loop as
    the day changes, with its own clip). Rows 9..20 are the picture:
    `tools/mkpanel.py` makes `data/panel64.inc` from UQM's
    `flagshipstatus` art, its module, thruster and jet frames, and the
    23 races' 16x16 `*-icons-000` icons (one colour each). It is drawn
    by `game/sspanel_c64.s`, the file `spnl` (7 blocks, packed as the
    rare events' files; `tools/mkspnl.sh`), loaded into the bitmap's
    RAM at `$E300` as SOLARSYS starts and after a rare event, before
    the view is drawn: the hull, the modules in their slots (UQM's
    frames at slot k, 3 pixels a slot), FUEL (whole units, as UQM) and
    CREW, and each escort's icon in UQM's grid order (rows 2,3,1,4,0,5,
    left and right in turn). `bm_clear` leaves cells 32..39 as they
    are. Cost: about 0.7 s more for each SOLARSYS start; the user kept
    the RAM rather than 0.4 s of it (the picture's code in the start's
    code and its icons resident: about 900 bytes). Checked by `make
    vice-panel` (`tools/pncheck.py`: the C64's panel against a model
    of it, every pixel and colour but the numbers' cells; then another
    day and the date drawn). The game disk: 14 blocks free (22 before;
    `spnl` 7, HYPER's `hyhi` 1 more).
  - **HYPER**: text only, in UQM's order and colours (its charset is
    full: a picture would need a split screen and a second charset,
    about 1.2 KB). HYPERSPACE, X, Y; CAPTAIN (cyan), the captain's and
    the ship's names; FUEL; CREW (green), ESCORTS; the date (green);
    AUTOPILOT. FUEL stays yellow: red on the grey paper is unreadable
    in multicolour text.
- **The landers (2027-01-01, the user's request):** how many landers
  the flagship carries, as UQM's `DrawLanders` (`sis.c`).
  - **SOLARSYS:** in row 8, between the ship's name and FUEL, where
    UQM draws them: each UQM's 3 x 3 icon (`flagshipstatus` frame 1:
    .#. ### ###), 2 pixels apart, centred, up to 10 (`MAX_LANDERS`), on
    a black strip of cells 33..38 (UQM's 50 pixels: 48). `ip_panel`
    calls `ip_landers` (`game/ssr_c64.s`, about 90 bytes; the same loop
    in C took 282). Not in `spnl`: it grew a block there and the game
    disk was full; SOLARSYS's packed file kept its 126 blocks
    (SOLARSYS: 834 → 706 bytes free). `make vice-panel` checks the row
    too, the landers set to 10 (`PN_LANDERS`; `PN_SHOT` a screenshot).
  - **HYPER:** a line LANDERS n under ESCORTS, the date a row lower.
    Its code under the KERNAL had no room: the panel's 10-column rows
    go through one `line_at` (10 calls, the two constant arguments
    once), HYPER 717 → 706 bytes free.

### 7.3 Hyperspace

- **UQM:** `hyper.c`, `galaxy.c`, `encount.c`, `grpinfo.c`.
- **HYPER program, built on the element engine's sources.** The flagship is element 0 and is turned and thrust
  with UQM's own physics (`MoveSIS`, `flagship_inertial_thrust` and the
  velocity code are already in `physics64.c`).
- **Stars.** The universe is 10000 x 10000 universe units. Only the stars
  near the ship are elements (`SeedUniverse`, `AllocHyperElement`). They
  are drawn as soft sprites in 4 sizes and the star's colour, on the
  red hyperspace background (`hyperspace.ct`). Each star's size and
  colour come from its type in the star table.
- **Grid and ambient dots** (`DrawHyperGrid`, `AddAmbientElement`) are
  drawn as cheap dots. The 97 ambient frames shrink to a few dot
  patterns.
- **Fuel** is used per UQM's rules. When it runs out, the ship drifts,
  and the game can end as in UQM.
- **Encounters** (`check_hyperspace_encounter`, `AddEncounterElement`)
  are ported exactly: black globes for races whose sphere of influence
  holds the ship, with the same odds and strengths. Touching one leads
  to the encounter screen (§7.11), and from there to dialogue or battle.
- **Entering a star** (`hyper_transition`) leads to the SOLARSYS mode.
- **The clock** runs at `HYPERSPACE_CLOCK_RATE`, counted in PAL frames.
- **Speed target:** 25 Hz, the battle's budget. Hyperspace has fewer
  elements than a battle.
- **Check:** host-versus-VICE state checksums of a scripted flight with
  encounters, as `vice-bench` does for battles.

### 7.4 QuasiSpace

- **UQM:** `hyper.c` (`ARILOU_SPACE_SIDE`, `PORTAL_COUNTER`,
  `QUASISPACE_PORTALS_HYPERSPACE_ENDPOINTS`).
- **Design:** the same mode as hyperspace with another palette (green)
  and another map. It has the fixed portals to hyperspace, the Arilou
  homeworld system, and the periodic portal from the Arilou events
  (`arilou_entrance_event`). The portal spawner (§7.12) opens a portal
  to QuasiSpace.
- **Cost:** a few hundred bytes in the HYPER program plus a portal table.

### 7.5 Starmap

- **UQM:** `planets/pstarmap.c`, `plandata.c`.
- **Display:** hires bitmap, 256x200 view plus the status panel.
- **Content:**
  - all 502 stars as dots sized by class, with UQM's 4 zoom levels;
  - the cursor shows the star's name (constellation and Greek letter);
  - the autopilot target can be set;
  - search by name with the keyboard;
  - race spheres of influence as circles (the known location and
    strength from the fleet info, `DrawSphereOfInfluence`);
  - the fuel range circle;
  - the QuasiSpace map when the ship is there.
- **Data:**
  - Star table: 502 x 8 bytes (x, y, type, colour, name index, prefix,
    special generator), 4 KB, made by `tools/mkstars.py` from
    `plandata.c`.
  - Names: ~6 KB of screen-code strings.
- **Check:** host render hash of each zoom level against a reference
  picture made from the star table.

- **As built (Phase 1):**
  - 5 zoom levels (x1..x16), not 4.
  - The scale: a universe unit is 1671/65536 pixels across and
    1311/65536 down at x1, doubling with each level. Coordinates are
    first made 16-bit "base" pixels (1/256), so a zoom is shifts and adds
    (`starmap64.c`).
  - The names are ASCII in the tiny font, drawn with `bm_text`; the star
    table is 8 bytes a star (x, y, type, special index, prefix, postfix).
  - **Search by name (2026-12-30), as UQM's** (`pstarmap.c`
    DoStarSearch): **/** opens it (not in QuasiSpace), typing moves the
    cursor to the first match, **/** again to the next (UQM's Tab),
    RETURN or fire keeps it, RUN/STOP puts the cursor back.
    `game/smsearch64.c` is UQM's SplitStarName, FindNextStarIndex and
    MatchNextStar; the stars' order (SortStarsOnName: the names by
    strcmp, then the prefix) is `tools/mkstars.py`'s `star_clust_post`
    and `star_clust_n` (132 clusters in that order, with their sizes);
    a cluster's stars by their prefix are found as the search reaches
    it. The search goes a cluster at a time (one look at a name that
    does not match): a search with no match takes 50,000 cycles.
    - **Checked:** `make smsearchcheck` builds UQM's own functions on
      the host (cut from `pstarmap.c` and `starmap.c` by
      `tools/smsearch_oracle.py`) and compares them with the port's on
      43,395 queries (every star's names typed letter by letter, in
      capitals and small letters, with spaces, and random text; 12
      "next" presses each): the same stars and SingleClust and
      SingleMatch flags. `make vice-starmap` has three more renders
      (a star found with the map drawn again, a cluster's third star,
      no match; then undone): the C64 draws them as the host.
    - **The keys:** a key matches and shows the text only (at most
      about 0.08 s); the cursor goes to the star found last (UQM moves
      it only to a match) when no key has been down for 12 frames, so
      the keys typed meanwhile are not lost (the user manual's script
      types at 0.1 s a key).
    - **Cost:** STARMAP 90 to 98 blocks (the game disk: 6 blocks
      free), its free RAM 5,846 to 2,720 bytes.
  - **The autopilot's path (2026-12-31), as UQM's** (`pstarmap.c`
    DrawAutoPilot): every other point of a Bresenham line, UQM's steps,
    from the ship (in a system: its star, `cur_star`) to the target, in
    light blue (UQM's 0x04, 0x04, 0x1F). The cells' one colour: the
    line has the spheres' priority and is drawn before them, so a cell
    of a sphere keeps its colour, and a star's cell its own (the dot
    in it). Setting or clearing the target draws the map again (UQM
    does too: about 1.2 s, as a zoom). `make vice-starmap` has two
    renders more (a target far off; one from a system's star), the
    C64's as the host's; STARMAP's free RAM 2,105 bytes.
  - **Not done, by choice (2026-12-31):** the spheres' growing
    animation (the user: not needed).

### 7.6 Solar system (IP)

- **UQM:** `solarsys.c`, `orbits.c`, `calc.c`, `planets.c`, `oval.c`,
  `ipdisp.c`, `grpinfo.c`, `planets/generate/`.
- **Generation:**
  - UQM seeds its Park-Miller RNG (`libs/math/random.c`, `TFB_Random`)
    from the star, then generates the planets, their orbits and types,
    and the moons (`GenerateDefault`, `GenerateMoons`). 30 generators
    override this for special systems (Sol, homeworlds, the Vault, the
    Sa-Matra, ...).
  - This part is **integer-only** and is ported exactly. Default
    generation is in the SOLARSYS program. Each special generator is a
    small sub-overlay (`gNN`) loaded when its system is entered.
  - **Oracle:** a host tool (`tools/sysoracle`) builds UQM's own
    `planets/generate/*.c`, `calc.c` and `orbits.c` from `./uqm` with
    stubs for the rest. It dumps every system's planets, moons, types,
    orbits, temperatures, mineral, energy and bio node lists. The C64
    host build must produce the same dump, byte for byte, and VICE runs
    a sample of systems to check the 6502 build. This is the adventure's
    equivalent of `vice-bench`.
- **Outer and inner system views:**
  - hires bitmap: orbits as ellipses (`DrawOrbit`), planets as small
    multicolour sprites, the sun scaled by `CalcSunSize`;
  - the flagship as a hardware sprite with `flagship_inertial_thrust`;
  - entering a planet's area zooms into the inner system
    (`enterInnerSystem`), and touching the planet enters orbit.
- **IP groups** (`ipdisp.c`): alien ships that fly in the system as
  sprites, with UQM's movement. Touching one leads to an encounter.
- **Clock:** runs at `INTERPLANETARY_CLOCK_RATE`.
- **Music:** `space.mod`.
- **Two programs (Phase 3):** SOLARSYS has the flight alone; entering
  orbit switches to **ORBIT** (`GLOBAL (in_orbit)` names the world, as a
  saved game has it), which makes the orbit, runs the conversations and
  the report (later the scans and the lander's start), then switches
  back. Each has its own special-generator overlays: SOLARSYS's hold the
  flight parts only (`SS_FLIGHT`: planets, moons, name), ORBIT's the
  whole generators.

### 7.7 Orbit and scan

- **UQM:** `scan.c`, `plangen.c`, `gentopo.c`, `pl_stuff.c`, `report.c`.
- **Surface generation** (`GeneratePlanetSurface`, `TopoScale4x`,
  `MakeCrater`, `MakeStorms`, `MakeGasGiant`):
  - UQM uses `double` here (`frandom`, `P3*`), so it cannot be bit-exact
    on the C64. It is reimplemented in **integer and assembler** with the
    same algorithms and the same seed, so it looks alike but is not
    identical.
  - The map shrinks from UQM's 242-wide topography to 128 x 40
    elevation cells (one per multicolour pixel and 2 rows).
  - The goal is under 3 s per planet, with a "SCANNING" bar while it
    runs.
- **Rotating planet:** as built (§11, "ORBIT's turning planet"): a 35
  x 33 fat-pixel sphere of six multicolour sprites, from the lander's
  surface map at half size through a longitude table per row
  (`tools/mksphere.py`), in the world's three terrain colours (a
  shielded world's red), lit from its sun; it turns 10 columns a
  second.
- **The shield glow (2027-01-02, the user: cheap extras):** a shielded
  world (UQM `CreateShieldMask`, `SetShieldThrobEffect`) has a red halo
  7 pixels wide around the sprites, in the bitmap. `tools/mkhalo.py`
  makes it (data/halo64.h: 51 cells, 510 bytes), dithered so it fades
  outward. `orbr_report` ORs it in after the text, in the cells no text
  took. The tick (`orbtick_c64.s`) steps its colour every 8th frame,
  brown, red and light red, so it throbs about once a second. The
  game's ORBIT has it (`OR_GLOW`); the checks (`orbit_t`, the trip)
  leave it out.
- **Scans:**
  - mineral, energy and bio scans plot their nodes (positions from the
    exact generator, §7.6) on a flat map view;
  - nodes already taken (§5.4) are left out;
  - the planet report (`report.c`) prints UQM's text with the 4x8 font.
- **Actions:** land (LANDER mode), drop a planet bomb when the story
  allows it, leave orbit.
- **Music:** `orbit.mod`.

### 7.8 Lander

- **UQM:** `lander.c`, `surface.c`, `lifeform.h`.
- **LANDER program, built on the element engine's sources.**
  - The surface is a multicolour character map of the elevation cells,
    tiled from the planet's colour ramp. It scrolls in 8 directions with
    hardware fine scroll and wraps horizontally.
  - The lander is a hardware sprite with 16 facings from `lander-*.png`,
    and its shots are soft sprites.
- **Nodes:** minerals and energy nodes are soft sprites. Creatures use
  UQM's 23 behaviour types plus the 3 special ones (`CREATURE_DATA`:
  speed, danger, behaviour, value), drawn as multiplexed sprites from
  the 55 bio animations (2–4 frames each).
- **Rules from UQM:**
  - the hazards: quakes, lightning and hotspots scaled by tectonics,
    weather and temperature (`AddGroundDisaster`, `lightning_process`);
  - crew loss (`DeltaLanderCrew`);
  - the hold's capacity (`MAX_SCROUNGED` 50, `FillLanderHold`);
  - stunning creatures and picking them up (`shotCreature`,
    `pickupBioNode`);
  - launch and return (`AnimateLaunch`).
- **Speed target:** 25 Hz.
- **Check:** host-versus-VICE checksums of a scripted landing on a fixed
  seed. The surface itself is checked by render hash between host and
  VICE (both use the C64's integer generator).
- **As built (Phase 7):**
  - **ORBIT's Land** (`game/main_orbit.c`): a cross on the scan map
    picks the spot (joystick; fire lands, RUN/STOP goes back). UQM's
    refusals come first, each shown as "NO LANDING" with its reason: a
    shielded world, a gas giant, too little fuel (`SurfaceGravity`
    × 2, at most 3 units), no lander, no crew. Then the fuel is paid
    and the world is handed to LANDER at $E000 (`lnd_ho`: the world's
    ids and seed, tectonics, weather, temperature, the spot, the bays'
    room, the nodes and the ones taken before). Back from the surface,
    ORBIT's scan menu goes on.
  - **The rules** (`game/lander64.c`) are UQM's `lander.c` without the
    drawing. Its random numbers are drawn in UQM's order, so a landing
    plays the same on the host and the C64: the creatures' behaviours,
    shots and stunning, picking up deposits and creatures (canisters),
    quakes, lightning and lava spots by tectonics, weather and
    temperature, crew losses, the hold's 50, the take-off and the
    explosion. On return the crew, minerals and bio go into the game
    state; the starbase buys the minerals in UQM's own commander
    script (`SellMinerals`), and the bio is for the Melnorme.
  - **The surface:** `game/topo64.c` is UQM's `gentopo.c`
    (`DeltaTopography`, `MakeCrater`, `DitherMap`, `ValidateMap`) in
    integers. It makes the map a row at a time, so the elevations are
    never held whole. On the C64 it is the overlay `lndtopo` ($E000,
    loaded after `ld_begin`, which it overwrites; its work in
    $C000–$DFFF), with the rows' work in `game/topo_c64.s`. The faults
    are kept as page-aligned fields with each line's step in 8 bits
    (q, r and g, checked against UQM's DDA on all 484 × 484 lines).
    `TFB_Random` has a fast path (`rand_c64.s` `RAND_FAST`, a 768-byte
    table of b × 16807 and UQM's quirk kept; LANDER's `RAND_FUSED`
    also reads the seed in place and returns without the wrapper when
    no correction is due). A world's map took 95.6 s in C, then about
    10 s; since 2026-12-31 it takes 7.75 s (the check world, type 16;
    it was 10.43 s), all exact (`make vice-lander-all`: the 50 worlds
    match). How:
    - each chunk's faults sorted into 8 groups by their kind (which
      lines are steep, which side, the depth's sign), each group's row
      loop with its kind's code fixed, no tests per fault;
    - the row's sum biased by 128, so its loop needs no carry fix;
    - each crater radius walked once, its spans kept (`walked[]`, as
      the half-size map did), the walk in 16 bits;
    - `ld_row` (a row to the screen's characters) with the map row's
      address and the level table patched in (`ld_lev` page-aligned
      at $0200), about 62 cycles a column instead of 96.
  - **The screen** (`game/lnddraw64.c`, `game/lnd_c64.s`): multicolour
    characters, each 2 × 2 of the map's cells (121 × 38 characters for
    the world), in three elevation colours that `tools/mklander.py`
    fits to UQM's colour tables (YUV, in order of brightness). The
    playfield scrolls both ways in hardware and double-buffers; an FLD
    split holds the panel still. The lander, the creatures, the shots
    and the disasters are sprites (`lndspr`: a part under the I/O);
    lava spots and the nodes are characters.
  - **The nodes boxed (2027-01-01, the user: minerals hard to see):** a
    node alone in its character has its dot in the character's middle
    (at most half a cell from its place) in a box a pixel wider each
    way (`lnddraw64.c` `ld_nodes`, `lnd_c64.s` `ld_ring`, checked by
    `tools/lndcheck.py`). A character has one colour of its own (the
    dot's, its element's), so the box is one of the ground's levels:
    the one whose colour is furthest in brightness (`luma`, 0 black ..
    8 white) from both the dot and the ground under the node (the
    least of the two the most; `ld_box`, 27 bytes made by `ld_begin`).
    Two nodes in a character keep their plain dots.
  - **One palette for the elements (2027-01-01, the user):** the cargo
    menu, ORBIT's scan and the lander's dots use `elemcol64.h`
    `ELEMENT_COLORS`: common blue, corrosive red, base metal white,
    noble gas cyan, rare earth green, precious and radioactive yellow,
    exotic purple. A multicolour character's own colour is one of the
    first 8, so UQM's orange (radioactive) and the menus' light blue,
    light grey and light red had no match on the surface; 7 colours
    show on black boxes and ground, so two categories share one.
  - **The special finds' symbols (2027-01-01, the user: the moon base
    looked like a mineral):** UQM draws each world's energy nodes with
    its own picture (the generator's `PlanetSideFrame[1]`: moon base,
    ruins, the casters, the Sun Device, ...). The port draws them as
    2 x 2 multicolour characters (16 x 16 pixels), 14 shapes after UQM's
    pictures (`data/finds64.txt`, `tools/mkfinds.py` ->
    `data/finds64.h`; a ring for any other), taken from the top of the
    72 node characters down. `lndpick64.c` `lnd_find_sym` names the
    world's. Their colour is the world's: of the eight, the one
    furthest in brightness from the ground's three (white on most); a
    box a pixel wider each way (two rows up and down) of the level
    that stands out most. The symbol is placed first, where its four
    characters are the ground's (a deposit under it is hidden; another
    find's node under it is shown by it). The symbol's table, the
    choice and its expansion into 64 bytes (`ld_fs`) are start code
    (`ld_begin`, ENTCODE, not kept); `game/lndfind_c64.s` `ld_finds`
    places them (`ld_fput` in `lnd_c64.s`, checked by
    `tools/lndcheck.py`), `ld_take` and `main_lander.c` `node_cells`
    know a symbol's four characters. LANDER's main RAM: about 800
    bytes more. The check's hand-over carries the star now, so the
    host and VICE agree on the special worlds.
  - **Its files packed (later, for disk room):** `lndtopo` and
    `lndspr` are lzb-packed by `tools/toppack.py` (27 blocks). Each
    loads to end at $FE00 and is unpacked in place after its load by
    `game/topunp_c64.s` (`top_unpack`). The sprites were two files,
    `lndsp1` and `lndspr`, until 2026-12-31; now `lndspr` holds both
    parts as two segments of one stream (13 blocks, was 14), the
    first for $D000 (under the I/O: LANDER unpacks it with the RAM
    in), the second for $E000. In `lndtopo` the faults' field patcher
    (`patch_fields`, 170 sites, 152 of them in the sorted groups'
    loops) is made at the map's start from a table of a byte a site
    (`pf_make`, `pf_tab`) instead of being stored as 510 bytes of
    code: 15 blocks back to 14. That unpacker
    lives at $FE00–$FF1F, above the map's work and the sprites (which
    take all of $C000–$FDBF): it is a part of the packed program
    (`prg.cfg` TOPCODE, `tools/pack.py --top`), which the resident
    block's switch unpacks there. LANDER's own code grew by 10 bytes.
  - **Not yet:** UQM's `TopoScale4x` look (the sounds came on
    2026-12-27, §7.16). §10 lists the differences. The energy nodes (the special worlds' devices and
    artifacts) are picked up since Phase 9.

### 7.9 Dialogue (comm)

- **UQM:** `comm.c`, `commglue.c`, `commanim.c`, `oscill.c`, `comm/*/`
  (27 directories, 23.4k lines).
- **Screen:**
  - **Top: portrait**, 128 x 104 multicolour pixels (32 x 13 cells,
    rows 0–12, black left and right), converted from the 243 x 107
    background by `tools/mkportrait` (Go, with mc64convert's engine:
    YUV matching, blur 15, saturation 70; the source's rows cropped to
    keep the aspect ratio). Built: see "Portraits" in Phase 5's status.
  - A raster split in row 13 (black) to **text mode, rows 14–24**: the
    alien's window rows 14–19, the responses rows 20–24.
  - The status panel is not shown during a conversation; it comes back
    after.
- **Animation** (`.ani` ambient and talking sequences): **left out**
  (decided 2026-12-30). The portraits stay still. Measured: each cel
  converted into the portrait's cells (`mkportrait`, the background's
  colour fixed) changes 3–32 cells a frame; only the changed cells,
  packed, take 82 KB for the 25 portraits (about 320 blocks; Arilou
  5.4 KB, Slylandro 6.3 KB, the Shofixti 1.6 KB), and 1 KB a race
  (the talking sequence and the 1–4 largest ambient ones) about 100.
  The game's D81 had 18 blocks free, and the text banks pack within 3%
  of zlib and LZMA, so the room would have had to come from the
  campaign battles' digis, the alien songs, or a third disk (a swap
  into and out of every conversation). The colour-map animations and
  the oscilloscope are left out with them.
- **Text:**
  - Each race's `.txt` is compiled by `tools/mktext.py` into **banks** of
    up to 8 KB, packed per phrase. It uses a shared dictionary of the
    ~1000 most common words plus an order-0 Huffman code for the rest,
    to reach ~50%.
  - Each phrase is a bank and offset in a table. The tool groups phrases
    into banks by which script function uses them, so most conversations
    need one bank.
  - A bank is unpacked into $D000–$DFFF only when a phrase in it is
    needed. The bank currently in RAM stays there.
  - Subtitles are word-wrapped to 38 columns and paged: fire, or a
    timer from the text's length.
  - Speech is dropped (no voice samples).
  - `NPCNumber` (spoken numbers) prints the number.
- **Scripts:**
  - Each `comm/<race>/<race>c.c` is ported to an overlay with a thin
    shim header (`comm64.h`). It provides `NPCPhrase`, `Response`,
    `construct_response`, `GET/SET_GAME_STATE` (the same names, §5.4),
    `NPCNumber`, and the ending hooks (`SET_GAME_STATE(BATTLE_SEGUE)`,
    `AddEscortShips`, `StartSphereTracking`, ...).
  - UQM's scripts are plain C state machines with integer logic, so most
    of each file compiles as-is. `tools/mkovl.sh` links them like race
    code.
  - Budget: ≤ 8 KB per script. If one is larger (Melnorme and Starbase
    are the biggest), it is split into two overlays at the script's
    top-level functions (e.g. Melnorme trade versus information).
- **Player responses:** up to 8, listed in the text area (a scrolling
  list if they need more than 9 rows), chosen with up/down and fire. The
  conversation summary (`DoConvSummary`) and replay (`DoLastReplay`)
  are kept: the summary pages back through the last phrases.
  **As built (2026-12-31):** in the response list, LEFT (UQM's replay)
  or RUN/STOP (its summary; not after the last battle) shows the
  alien's words since the player's last response again (UQM's track:
  `StopTrack` empties it at a response), in the same window, paged by
  fire. `main_comm.c` logs what `comm_say` gets: a phrase as its index
  (2 bytes, bit 7 set; `commglue64.c` sets `comm_say_index`), a name or
  a number as its text; 255 bytes in the low RAM (a longer speech: its
  start). Room for it: `commglue64.c`'s buffers moved to the low RAM
  (`LOWBSS`, zeroed by `main`; a link check keeps it below the sound
  effects at $0580), and the music player's 1,015 bytes travel in the
  file's `ENTRY` part (prg.cfg `MUSCODE`, moved to $CC00 by the start-up
  with the ROMs out) instead of COMM's main file: COMM 180 bytes free.
  `make vice-camp` (`vicecamp.py --history`) checks it at the Ilwrath's
  first response list. **Pacing:** fire only (the user, 2026-12-31).
- **Music:** each race's MOD converted by `mod2sid.py` (≤ 2.5 KB),
  loaded with the script.
- **Checks:**
  - `tools/commwalk`: a host harness that runs every script with fuzzed
    game state and random responses. It checks that every phrase ID
    resolves to text and that every response leads somewhere, reports
    which phrases are reached, and runs under the sanitizers.
  - `chkdata` checks every bank: each phrase unpacks to UQM's text after
    the C64 mapping of characters.
- *As built (Phase 5):*
  - The screen is text only for now: the race's name, the alien's
    window (rows 2–15, word-wrapped and paged with a `>`), the responses
    (rows 17–24). The player's chosen line is echoed in grey above the
    alien's reply. Portraits, animations and music are still to come.
  - The text is packed per bank with the existing packer (no dictionary
    or Huffman): 51% (§11, Phase 5 status). A bank is unpacked into
    $E000 (7,680 bytes), not $D000.
  - A script and its index and player text fit in one 15,840-byte
    overlay (the Starbase's is 14,924), so no script was split.

### 7.10 Starbase

- **UQM:** `starbase.c`, `outfit.c`, `shipyard.c`, `comm/starbas/`,
  `comm/comandr/` (the commander before the starbase is restored).
- **The starbase menu** (`DoStarBase`): talk to the commander (COMM
  mode with the Starbase script), outfit, shipyard, leave.
- **Outfit** (`DoInstallModule`, `ChangeFuelQuantity`):
  - a blueprint of the flagship in a bitmap with 16 module, 11 drive and
    8 jet slots, each slot a small multicolour icon from `blueprints-*`;
  - buy and sell modules, fuel and landers with resource units (RU), with
    UQM's prices and availability rules.
- **Shipyard** (`DoModifyShips`, `CrewTransaction`):
  - buy escort ships of allied races, using the ship's loading picture
    (M§11.6) as its portrait;
  - move crew;
  - 12 escort slots.
- **Time passing at the base** (`DoTimePassage`) and **the bomb**
  (`InstallBombAtEarth`) are ported from UQM's logic.
- **Music:** `starbase.mod`, `outfit.mod`, `shipyard.mod`.
- **As built (Phase 6):**
  - The starbase is part of COMM, not a program of its own. Its menu is
    in `game/main_comm.c`, after `VisitStarBase`'s conversations.
    Outfit and shipyard are an overlay, the file `sb`
    (`game/sbovl64.c` + `game/sb64.c`, 9.0 KB, 5.1 KB packed). It is
    loaded into COMM's script slot ($7400–$B1DF), so COMM's own memory
    did not grow; the next script is loaded again afterwards.
  - The rules (`game/sb64.c`) are UQM's `outfit.c`/`shipyard.c`
    without the drawing: full refunds; guns in the front slot or
    slots 13–15; a crew pod, fuel tank or storage bay can't be sold
    while its contents wouldn't fit without it; fuel is rounded to
    whole units and traded a unit at a time; bomb state 3 locks the
    bomb's ten slots and the landers; a ship is bought with one crew
    member, and sold with the last one; `CrewTransaction`'s price step
    at 1,000 crew. The SIS's capacities and `DeltaSISGauges` are shared
    with the scripts (`game/sis64.c`).
  - Both screens are in COMM's text mode rather than a bitmap
    blueprint. Outfit shows the flagship's four rows of slots
    (modules, drives, jets, landers) as two-letter reverse-video cells
    with colours, plus a Fuel / Modules / Exit menu. Shipyard lists the
    flagship and the 12 hangar places. When a ship is sold the hangar
    list closes up, and a new ship goes at its end.
  - Not yet (then): the ships' portraits and the music (both came
    later: the portraits in COMM, §7.16's music). Save and load are
    the starbase menu's "Save or Load Game" (Phase 8). The Chmmr
    taking the flagship to the starbase (bomb state 2) came in
    Phase 9.
  - **The menu as UQM draws it (later):** UQM's picture
    (`ui/starbase-000.png`) on the whole screen and the menu as five
    grey buttons on its left, the chosen one's text white, the RU in a
    box below (`sbovl64.c` base_menu, `SB_RUN_BASE`).
    - The picture: `tools/mkportrait -cols 40 -rows 25` (mc64convert's
      engine) into `data/portraits/starbase.raw` (in git, `make
      portraits`); `tools/mksbpic.py` makes the file `sbpic` (8 blocks):
      rows 0–21, the cells under the buttons zeroed, as three
      `pack.py` streams (colour RAM, colours, bitmap), each unpacked by
      COMM's `comm_unpack`, the bitmap's in place at $E000 (the tool
      checks it). It is loaded each time the menu comes, since the
      bitmap is COMM's portrait and phrase memory.
    - The buttons' letters are drawn into the bitmap: a 3×5 font, one
      letter a cell (3 multicolour pixels and a gap); %11 the text
      (colour RAM, so the highlight is a colour change), %01 the
      button's grey, %10 its light top edge.
    - The menu moved into the overlay: Outfit and Shipyard run from it
      and come back to it; it answers COMM with `SBR_TALK` (the
      commander), `SBR_GAME` (Save or Load) or `SBR_BACK` (depart).
      COMM's main program lost its text menu (it now has about 350
      bytes free); `sb` is 12.9 KB of 15.8 KB.
    - Disk room: the credits moved to disk 2 (below, §7.15). Then, for
      pictures of the outfit and the shipyard, LANDER's files were
      packed and HYPER's sprites went into its program (§7.8, §7.3):
      the game disk went from 6 blocks free to 59.
    - Checks: `test_sbui` plays the menu (the answers, the wrap,
      Outfit and back, the letters and the highlight in the bitmap);
      `tools/vicecamp.py` knows the screens by COMM's `sb_scr`.
  - **The shipyard as UQM draws it (later):** UQM's hangar
    (`ui/shipyard-000.png`) on rows 0–21, its 12 bays each holding a
    ship's icon or the empty bay's chevrons, each bay's crew under it,
    the flagship's line, a line about the chosen ship and the keys
    below (`sbovl64.c` yard_screen). The arrows move along a row of
    bays, and up and down from the top row to the bottom row, the
    flagship and the top again. Buying shows the race chosen in the
    bay where the ship goes.
    - The picture: `mkportrait -cols 40 -rows 22 -stretch` (no crop:
      UQM's 244×155 image to the whole width) into
      `data/portraits/shipyard.raw`, made into the file `ydpic` (12
      blocks) by `tools/mksbpic.py` (now with `--rows` and `--under`;
      `sbpic` is made with `--under 12 21 0 19`).
    - The icons: `tools/mkyardicons.py` draws each fleet race's melee
      icon on the bay's blue, 4×4 cells, at UQM's scale (the empty bay
      is the picture's own), each by `mkportrait -stretch -bg 11
      -blur 0` (new flags; the defaults keep the old outputs) into
      `data/portraits/yardicons.raw`. `tools/mkydicon.py` packs the 24
      icons each into a 168-byte slot, then the slots as one stream:
      the file `ydicon` (9 blocks), unpacked under the I/O at $D000
      (COMM's text-bank buffer, reloaded after the starbase anyway).
      An icon is unpacked from its slot (`comm_unpack_io`) when its
      bay is drawn.
    - The text: the bitmap font is now 53 letters (punctuation too),
      held as finished cell bytes by the code's low 6 bits (cc65's
      PETSCII strings give the same letter for either case);
      `bm_print` draws a line in under a frame.
    - Music: the shipyard's tune no longer fits the overlay. It is a
      file, `ydtune` (4 blocks, `tools/mkmusic.py`'s `shipyard_s`,
      1 KB: 86 s of the song's 156, looping), loaded into COMM's font
      RAM ($C800), which no text needs while the bitmap shows. Leaving
      stops the tune and copies the font back from the character
      ROM.
    - `sb` is 13.6 KB of 15.8 KB, leaving 2.2 KB for the outfit's
      picture screen. The game disk has 31 blocks free.
  - **The outfit as UQM draws it (later):** UQM's blueprint
    (`ui/outfit-000.png`) on rows 1–21, both views of the flagship,
    each fitted piece in its slot as UQM draws it (`starbase.c`
    DrawShipPiece, `outfit.c` DisplayLanders): modules in both views,
    drives as red pads, jets as green lights, landers in their boxes.
    The title and RU are on row 0. Row 22 has the fuel, crew and cargo.
    Row 23 has the menu (Fuel, Modules, Exit), the chosen piece and its
    price, or a refusal, which stays until the next key. Row 24 has the
    keys. The chosen slot's piece is drawn white (the cursor). Buying
    shows each offered piece in the slot. The keys are the text
    version's.
    - `tools/mkoutfit.py` (`make portraits`): the picture padded 1
      pixel on the left and cut to 240 across, so a 12-pixel slot is 2
      cells. An element (16 modules, 11 drives, 8 jets, 10 landers)
      owns the cells its pieces' pixels fall in. The tool checks that
      each row's slots are alike (moved by 2 cells; the landers' 15
      pixels alternate 2 and 3 cells, 5 for two) and that no two share
      a cell. The jets' and landers' one-line spills into the drives'
      rows are given up.
    - Each piece's cells come from the blueprint converted with every
      slot of its row holding that piece, at a middle slot. mc64convert
      weighs a tile against its left and upper neighbours, so a piece
      changes cells beyond its own; only its own are kept. An empty
      slot's cells come from the picture itself.
    - Data: `data/portraits/outfit.raw` (the file `odpic`, 6 blocks),
      `data/portraits/outfitpieces.bin` (3,740 bytes: 17 modules and
      empty, drive, jet and the landers' two phases, each on and off),
      put at $D000 by the file `odicon` (10 blocks; `mkydicon.py
      --plain`), and `data/outfit64.h` (each row's cells as runs and
      the pieces' addresses). A piece is copied from under the I/O
      (`io_copy`, $01 = $34) and its runs written.
    - `sb` is 13.8 KB of 15.8 KB; the game disk has 16 blocks free.

### 7.11 Encounters and campaign battles

- **UQM:** `encount.c`, `pickship.c`, `tactrans.c`, `build.c`.
- **Encounter screen** (`InitEncounter`): the alien fleet as ship icons
  and the race name, then "Attack / Converse". Most races open with
  dialogue (`RaceCommunication`), and its script decides on a battle
  (`BATTLE_SEGUE`). The encounter screen is part of the COMM program, so
  an encounter is one load before the conversation. A battle then
  switches to BATTLE, and BATTLE switches back to the program in
  `CurrentActivity` (HYPER or SOLARSYS).
- **Battle setup** (`BuildBattle`):
  - The enemy fleet comes from the encounter (up to 14 ships, or endless
    ones such as the Ur-Quan and Kohr-Ah).
  - The player fields the flagship and the escorts.
  - The planet is the IP planet, or none in hyperspace.
- **Picking ships** (`pickship.c`): a screen of the player's ships with
  their crew; the computer picks as UQM does. This replaces MELEE64's
  fleet order in campaign battles. SuperMelee keeps its fleet order.
  It is part of the BATTLE program, because it is needed between ships.
- **The flagship** (`sis_ship.c`, new overlay `r25`):
  - Stats come from the installed modules: thrusters and jets set speed
    and turn rate, dynamos and furnaces set energy, crew pods set the
    crew.
  - Weapons by slot: ion bolt guns, fusion blasters and hellbore cannons
    forward, sideways or rear; the tracking system; point-defense lasers
    (the Earthling engine code, M§11).
  - The overlay builds its stat row from `SIS_STATE` when it enters.
- **Sa-Matra** (`lastbat.c`, overlay `r26`, on the Story side): the
  stationary battle platform, its generators, its homing fireballs,
  comets and shield. It is checked by checksum like the other races.
- **The probe** (`ships/probe`) is a dummy ship for conversations; it
  needs no overlay.
- **After the battle** (`tactrans.c`, `UpdateShipFragCrew`):
  - the crew of each ship goes back to the escort list, and lost ships
    are removed;
  - crew salvage on a win, and the victory ditty (already in MELEE64);
  - if the flagship dies, the game is over (§7.15).
- **Fleet size:** the fleet arrays grow from 7 to 14 per side (done in
  Phase 4, outside `g_battle`: the checksums did not change).
- **The warp and running away** (`tactrans.c` ship_transition,
  flee_preprocess; done 2027-01-02, the user chose the game and disk 2's
  SuperMelee, MELEE64 as it was): `B64_WARP` (`battle64.h`: UQM_CAMP,
  or UQM_WARP for `battle_u` and the host's `test_camp`; not MELEE64,
  nor `game_main_host`, vice-bench's reference).
  - A ship entering (not the Sa-Matra, as `ship.c` has it; a Pkunk
    reborn does not enter) warps in for `WARP_LIFE` 15 frames
    (HYPERJUMP_LIFE): `b64_ship.hyper` holds `HYPER_WARP` and the frames
    left, so it is intangible, unmoved by the step, unseen by the AI and
    the weapons as an Arilou in hyperspace. UQM draws a chain of
    shadows `TRANSITION_SPEED` (40 display px) apart, one a frame, each
    fading from START_ION_COLOR; with one sprite a ship, the C64 moves
    the ship itself `WARP_STEP` (160 world units, 10 px) along its
    facing a frame, from 14 steps behind its spot, and draws it yellow
    (the chain's head).
  - Running away (RUN/STOP, `b64_flee`): the ship stops as before and
    its colour cycles UQM's 20 reds, two frames each for 80 frames,
    then one each, to the pink peak at `FLEE_FRAMES` 131 (the nearest
    C64 colours: brown, red, orange, light red, light grey, white);
    then it warps out, 16 frames ahead along its facing in yellow, and
    is gone (its crew kept, as before). `flee` is held at 1 meanwhile,
    so RUN/STOP starts no second flee.
  - The C64: `math_c64.s` `b64_warp_in`, `b64_warp_out`, `b64_warp`
    (the step: `sine_core`, `place_core`), `render_c64.s` `ds_flee`
    and the yellow; the C versions for the host. `battlec` had 225
    bytes free: the thrust's and the AI's scratch variables (46, 21
    bytes) went to its LOWBSS and HIBSS (8 and 4 bytes left there),
    5 bytes free below $B180 after it.
  - Found by the host's Sa-Matra test: the Earthling's point defence
    shot down the Sa-Matra's body, gate and generators (shots to it,
    in the port); in campaign builds its parts that last are spared
    (UQM's laser does 1 point of damage, which the body and gate
    ignore). MELEE64's overlay is as it was.
  - *The Ilwrath the probe called (2027-01-02, the user's find):* UQM's
    `ilwrath_intelligence` never cloaks IN_ENCOUNTER while
    `PROBE_ILWRATH_ENCOUNTER` is set (the Commander's "here come the
    Ilwrath": their cloak broken, as they say). BATTLE has no game
    state, so COMM's `to_battle` passes it as `RBF_NO_CLOAK` in
    `res_battle.flags` (every campaign battle through COMM is UQM's
    IN_ENCOUNTER but the last one), and the race overlay reads it
    (`UQM_CAMP` only: MELEE64's and disk 2's overlays unchanged).
    `vicecamp.py --flee` hands it over and checks that the Ilwrath never
    cloaks.
  - Checked: `make vice-camp` (`vicecamp.py --flee`: the warp in, each
    frame's colour of the flee against the table, the warp out, the
    ship gone; shots `SHOT_flee_*.png`) and `make vice-melee` (both
    ships' warp in on disk 2).

### 7.12 Devices, cargo, roster

- **UQM:** `devices.c`, `cargo.c`, `roster.c`.
- **Devices:**
  - the device list (about 25 artifacts) with UQM's descriptions and use
    rules: the Portal spawner, the Talking Pet (opens its conversation),
    the Sun Device, the Utwig bomb, the Shofixti maidens, the Taalo
    shield, ...;
  - their effects are game-state changes (`DeviceFailed`, `UseDevice`).
- **Cargo:** the mineral element types with amounts, bio data and RU
  value, in the 4x8 font.
- **Roster:** move crew between the flagship and the escorts.
- These screens are in the MENU program.
- **As built (Phase 8):**
  - **The rules** (`game/ship64.c`): `dev_inventory` is
    `InventoryDevices` (the data plates and the destruct code never
    listed); `dev_invoke` is `InvokeDevice` with `UseCaster`. The
    Portal Spawner opens a portal in hyperspace for 1000 fuel. The Sun
    Device flashes in an orbit, and at the Chmmr's planet the Chmmr
    emerge (an encounter with their ship). The casters are heard in
    hyperspace (`USED_BROADCASTER`), call the Chmmr at their planet and
    the Ilwrath at home or near one of their ships. The Talking Pet
    opens its conversation, compels a ship near and confuses the
    Ur-Quan at the Sa-Matra. The Ultron's pieces add to it, and the
    Utwig bomb ends the game. `dev_comm` is `RaceCommunication`'s "fake
    load" choice of conversation (the Spathi at Pluto first). The
    roster is `DeltaSupportCrew`: up needs a crewman on the flagship
    and stops at the ship's template crew; down needs room in the pods
    and never takes the last.
  - **The screens** (`game/menuovl64.c`, COMM's overlay `mn`, 10,410
    of the slot's 15,840 bytes; the small screen parts shared with `sb`
    in `game/ovlui64.c`): the flagship's line (date, place, RU, fuel,
    crew), then Devices, Cargo, Roster, Save Game, Load Game, Quit
    Game, Return. The devices are a list with UQM's names; an effect
    that leaves the menu (an encounter, a portal, the bomb) goes back
    to COMM's main, which holds the conversation and then returns to
    the flight. Cargo lists the eight elements with their amounts and
    worths, the bio data and the total value. Roster lists the
    escorts with their crews (left/right moves a crewman).

### 7.13 Clock and events

- **UQM:** `clock.c`, `gameev.c`.
- **Clock:** the calendar (leap years, `DaysInMonth`) and the event
  list (`AddEvent`, `processClockDayEvents`) are shared source in every
  program where time passes. The clock itself is in the game state. The rate
  per activity is in PAL frames: UQM's ticks are scaled by 50/24 with a
  fraction kept, so days pass in the same real time.
- **Events:** `gameev.c` (Arilou portal, race growth, Kohr-Ah genocide,
  Pkunk, Thraddash, Ilwrath, Utwig/Supox and Mycon missions) is ported
  exactly. Fleet strengths and positions follow UQM day for day.
  HYPER and SOLARSYS keep only the daily events (`gameev64.c`) and load
  the rest (`gameevr64.c`) as a file when one falls due (2026-12-27,
  §7.16 "HYPER and SOLARSYS").
- **Oracle:** `tools/evoracle` runs UQM's own `clock.c` and `gameev.c`
  headless, from the start state and from a set of story states, and
  dumps the fleet info per day until 2160. The port's host build and a
  VICE run must match it.

### 7.14 Save and load

- **UQM:** `save.c`, `load.c`, `gameopt.c`.
- **Save file:** the whole game state (§5.4), plus the planet records,
  the queues and the summary shown in the slot list (date, location,
  RU, ship name).
  - Estimate: 2–4 KB, about 9–17 blocks.
  - Written with the KERNAL `SAVE` to the save disk, with a version byte
    and a checksum.
- **Slots:** 6 per save disk, as `uqmsave.0`..`5` (UQM has 50). (Phase
  8 put them on the game's disk; since 2026-12-29 they are on a save
  disk again, below.)
- **Load:** checks the version and checksum, then restores the state
  and the mode.
- **Autosave:** (planned: optional, on entering a starbase) left out
  on 2026-12-30, as UQM has none (see "As built" below).
- **Check:** `test_save` on the host writes, reloads and compares the
  state of 1000 fuzzed games.
- **As built (Phase 8):**
  - **The file** (`game/save64.h`): a PRG `uqmsave.N` (N 0–5) on the
    game's disk, 2,339 bytes (10 blocks): the load address ($E000,
    COMM's text buffer), an 8-byte header ("US", version 1, the
    program to go on in, the game's size, a Fletcher-16 sum), then
    `uqm_game` as cc65 lays it out (2,329 bytes: the groups, the
    planet records of the last landing and the clock are all in it).
    The slot list is `uqmsaves`: "UI", the version, and 6 records of
    32 bytes (used, date, place, RU, the star's name). *Version 2
    (2026-12-27, §7.16):* the block is stored packed (`sv_zpack`: a
    zero run as 0 and its length, 1–255; most of a game's bytes are 0),
    the header's size word the stored size (`SV_GAME_SIZE`: as it is,
    when packing would not make it smaller). A new game's save is 3
    blocks (`test_save`'s real games, up to four years in: at most 559
    bytes). `sv_load` checks the header, unpacks (refusing a run past
    the block or of length 0) and checks the sum; the menu unpacks to
    COMM's text buffer + $0A00 and copies the game only if it is good.
  - **Writing** (`game/dsave_c64.s`, in COMM): the KERNAL's OPEN /
    CHROUT from a list of parts, after a `S0:` scratch, with the game's
    zero page saved as for the KERNAL loads. The 1581's buffers that
    hold the fast loader's drive code may be used by the DOS for the
    write, so the code is sent again (`M-W`) after every command.
  - **The 1581's track cache** (fixed 2026-12-31): the 1581 keeps the
    last track's writes in its cache and writes them back only when it
    reads another track or has idled a while, so a disk swapped at
    the "Insert disk 1" prompt lost the slot list (`uqmsaves` left open,
    0 blocks; `make vice-save` swaps at once and failed). After each
    file `dsave_c64.s` sends "U0" and $1C (the ROM's burst command at
    $BF02: the cache written back if it holds changes, before the
    drive answers; sent as bytes, as ca65 would make the "U" PETSCII
    $D5, a syntax error).
  - **A blank save disk's first save** (fixed 2026-12-31, found by
    `make vice-play`): `read_index` (`game/menuovl64.c`) stored the
    new slot list's header byte by byte; cc65 2.18's optimizer stored
    them through `ptr1`, which only the path of a list that loaded had
    pointed at the list. A blank disk has none, so `ptr1` still held
    the name `disk_load` was given: the header went into the string
    `"uqmsaves"`, and the list was written as `"UI\x04SAVES"`. Load Game
    then said "No saved games" for every save on a disk that began
    blank (`make vice-save` starts from a disk with a list, so it never
    saw it). The header is now copied (`memcmp`, `memcpy` from a
    constant). A scan of every C module of the release programs and
    the overlays (239 files of cc65's output) for a pointer used
    through `(ptrN),y` on a path where it was never set found no other
    case (§5.5).
  - **Loading** is from the title or the menu: the header's checks
    (magic, version, size, sum, program), then the game is copied
    into the resident state and COMM switches to its program as if
    the menu returned there. A game saved at the starbase goes on in
    its menu.
  - **The host** (`test_save`): the saved bytes must be the C64's. The
    host's `uqm_game` differs (8-byte longs), so `game/save64f.h`
    lists every field (X-macros) and `game/save64.c` packs them in
    cc65's layout; `tools/svoff.c`, compiled by cc65, gives cc65's
    offsets and sizes to compare (132 match; 134 with the names).
  - **The names** (2026-12-27): `uqm_game` holds UQM's ShipName and
    CommanderName (16 bytes each, "Vindicator" and "Zelnick" in a new
    game) in the C library's characters, as the dialogue's text: cc65's
    PETSCII on the C64, ASCII on the host, whose `sv_pack` converts to
    the C64's form, so a save is the same on both. The room came from
    the group pool (832 to 800 bytes; `syscheck`'s peak is 700): the
    block keeps its 2,329 bytes and its place under $C000. The save
    format is version 3 (`sv_check` wants a NUL at each name's end).
    The ship's menu has UQM's Settings (gameopt.c): the captain's name
    and the ship's, typed anew (`menuovl64.c` edit_name: the keyboard,
    `kbd_c64.s` kb_scan; or the stick: Up/Down a letter, Right one more,
    Left one less; RETURN or fire takes it, RUN/STOP leaves it). The
    conversations say them (`comm64.h` CS_CommanderName, CS_ShipName).
    `test_sbui` renames on the host, `vicesave` on the C64 (the
    overlay's `mn_type`: a test's typing).
  - **The save disk** (2026-12-29, the choice made: a disk of its own,
    6 slots): Save Game and Load Game (the ship's menu, the starbase's
    game menu, the title) ask for it ("Insert the save disk", RUN/STOP
    back), work there, then ask for disk 1 again until it is in
    (`menuovl64.c` insert_disk, the same prompt as Super Melee's disk
    2). Any disk but the game's will do: the game's is known by a file
    of its own (`ssfl2`, SOLARSYS's overlay) and refused; a disk
    without `uqmsaves` gets it with its first save, so a blank D81 is a
    save disk (`make uqm64sv.d81` makes one, never again: it holds the
    player's games). Each swap empties the fast loader's directory
    cache (`g_res.fast` bit 7). The game's disk keeps no saves, so
    rebuilding it loses none, and its room is the game's own.
    `test_sbui` swaps two disks on the host (the wrong one refused
    either way, RUN/STOP), `vicesave` and the tools that start from a
    saved game (`viceend`, `vicesam`, `vicegev`) attach the save disk
    with VICE's monitor as the game asks.
  - **The save disk editor** (2026-12-30, `c64/savedit/`, a testing and
    demonstration tool): a web page (vanilla HTML, JS, CSS; opened from
    the file system) that opens or makes a save disk, lists its slots,
    and edits every field of a saved game, grouped, each with a short
    explanation: the 447 story flags as checkboxes or numbers (UQM's
    `globdata.h` comments where it has them), modules, escorts, fleets,
    encounters as lists and tables. Writing packs the block, makes the
    header and sum anew and updates the slot list. `layout.js` is
    generated (`make savedit`: `tools/svlayout.c` from `save64f.h`,
    checked against `save64.c`'s walk; `tools/mksvlayout.py` the flags,
    names, explanations, test_save's games). Checks: `make
    saveditcheck` (the JS against the C's reading and c1541),
    `saveditui` (the page in headless Chromium), `vice-savedit` (the
    disk that page made loaded by the game, the state byte for byte).
  - **The worlds' list** (2026-12-30, version 4; `game/worlds64.h`):
    UQM remembers the nodes taken on every world (`starinfo.dat`); the
    C64 kept the last world landed on only. Now the RAM keeps the
    newest worlds that fit in 124 bytes (`RES_WORLDS`: ORBIT's
    `wl_get`, LANDER's `wl_put`, which moves a world landed on again
    to the newest place and drops the oldest when full) and a save
    keeps the whole list: after the packed block, its size and sum
    (4 bytes), then the list. Saving reads the list of the save the
    game came from (its slot and header sum kept in the RAM's list; if
    that file has been written over since, the RAM's list alone),
    merges the RAM's into it (`wl_merge`: a world in both gets both
    masks ORed, and moves to the newest place) and drops the oldest
    if the file would pass 5,104 bytes (21 blocks). Loading puts the
    newest that fit back in the RAM. So the history lasts from save
    to save; between saves, only the newest worlds are remembered, and
    one landed on past those gets its nodes back. The menu overlay
    keeps the list under the KERNAL ($E000 and up; `dsave_c64.s`
    reads each byte with $01=$35). Checks: `test_save` (lists fuzzed,
    damaged, too long), `test_sbui` (300 landings, saves, loads and
    lost sources against a model), `vicesave` (on the C64: the load's
    RAM list, the merge of a changed RAM list into the saved one),
    the editor (`savedit`: the worlds as a table).
  - **Autosave: left out** (the user's choice, 2026-12-30): UQM has
    none, and the saves are on their own disk.

### 7.15 Intro, ending, game over, credits

- **UQM:** `intro.c`, `credits.c`, `fmv.c`, `content/base/cutscene/`.
- **Slides:** each slide is a packed multicolour bitmap (≤ 9 KB, ~4–5
  KB packed) with its text lines, timed to the tune (`introx.mod`,
  `victory*.mod`). Only the slides that carry the story are kept: about
  10 for the intro and about 12 for the ending.
- **Endings:** the winning ending and the defeat endings (death of the
  flagship, the Kohr-Ah genocide when the clock runs out) are
  slides and text. Credits are a scrolling text.
- **The final battle:** on the Story side, together with Sa-Matra.
- **As built (Phase 8):** the game disk boots COMM, whose overlay `mn`
  shows the title (New Game, Load Game). The game over follows
  `starcon.c`: the crew `~0` (a lost battle, the Utwig bomb, the
  Kohr-Ah's last cleansing, the Ur-Quan's end of a conversation) sends
  every program to COMM. COMM plays the Kohr-Ah's last words
  (`BLACKURQ`) if they won, then shows the end (the bomb: the screen
  white for 3 s, as `RestartMenu`) and the title.
- **As built (Phase 9):** the slides are the SLIDES program (id 8,
  `game/main_slides.c`, `game/slides_c64.s`), which plays UQM's two
  presentations (`intro.txt`, `final.txt`) as `tools/mkslides.py`
  compiles them: a bytecode of UQM's opcodes (DRAW, WAIT, SYNC,
  RESYNC, the fades as blanking, TFI/TFO subtitles of up to 3 rows,
  CLS) and all 12 pictures, each 160 x 168 multicolour (UQM's 320 x
  240 scaled, 8 lines cut at top and bottom) packed with a small LZ:
  52,704 bytes in all. The screen is split by raster: the picture in
  rows 0–20, the subtitles in rows 22–24 in text mode. Fire skips a
  WAIT, RUN/STOP ends the presentation (as UQM's cancel).
  - The pictures live on a second image, the **story disk**
    (`uqm64s.d81`). SLIDES asks for it ("Insert the story disk (disk
    2)"), RUN/STOP goes on without it, and when it was asked it asks
    for the game disk back before the switch.
  - A new game goes COMM → SLIDES (the intro) → HYPER. The last battle
    won goes BATTLE → ORBIT → SLIDES (the ending) → COMM, whose end
    plays the outtakes (`WON_LAST_BATTLE`, as UQM's
    `Credits (TRUE)`), rolls the credits (`tools/mklrep.py`, centred
    lines, the headings coloured; fire ends them) and shows the title.
    The credits are on disk 2 (they left the game disk for the
    starbase's picture, §7.10): COMM asks "Insert disk 2 (the story
    disk)" after the outtakes and "Insert disk 1 (the game disk)"
    after the credits (its sign `ssfl2`, as the ship's menu checks it);
    `tools/viceend.py` and `tools/vicesam.py` change the disks there.
  - The game over (a lost game) stays the text screen of Phase 8: UQM
    shows no slides there either, only its own `RestartMenu`.
  - **The victory sequences** (2027-01-02): before the ending's slides,
    UQM's two animations (`cutscene/ending/victory1.txt`: the flagship
    flies into the Sa-Matra, its escape pod comes out; `victory2.txt`:
    the countdown 10.0 to 00.0 from the pod, the blast), as UQM draws
    them (`intro.c`: the SIS is the flagship's skeleton with the
    Chmmr's fit, drives, jets and the bomb; the player's own 6 modules
    are fixed ones), each with its own tune (`victory1`, `victory2`).
    - `tools/mkvictory.py` makes the story disk's `sa1` (17.5 KB) and
      `sa2` (24.8 KB): the picture by `mkslides.py`'s conversion, what
      moves as hardware sprites (multicolour, expanded while the ship
      is close: it is drawn at 90% so that it fits 6 of them; a new
      look every other step, 8 a second, the places at each, 16),
      what is too large for sprites as the picture's changed cells
      (the countdown's Sa-Matra close by, the blast; in parts of at
      most 2 KB unpacked), the digits as two hires sprites SLIDES
      draws from the file's font. `mkvictory.py ... PREVIEW` draws the
      files as the C64 plays them (`simulate`).
    - SLIDES' opcode ANIM (`$0C`): the file loaded into the buffer the
      pictures use (`SL_BIG`, 26.9 KB; 2.4 KB of RAM left), its events
      played at their times: the sprites' blocks in the RAM under the
      I/O (`$D000`: two sets of 8 in turn, the one not shown written;
      the timer's two; an empty one), their registers put in by the
      IRQ at line 251 once per time's events. The unpacking and the
      cells are assembly (`slides_c64.s`; the pictures load faster
      too). Fire ends an animation.
    - The sprites end with the picture: the IRQ at line 219 turns them
      off, and as a sprite begun goes on to its last row anyway, the
      text's screen's sprite pointers are an empty block.
    - `make vice-slides` (`--final`) sees the sprites;
      `tools/viceslides.py` runs at the C64's pace under
      `tools/vicerec.py` too (the ending on video: 4 minutes).
  - Not yet (then): the presentations' music (`introx.mod`,
    `victoryf.mod`; they came with §7.16).

### 7.16 Music and sound

- `mod2sid.py --all` is extended to the mode tunes and the 27
  conversation tunes (budgets as in M§10). The player is unchanged; each
  program brings its own tune, and music stops at a mode switch.
- **Red alert** (`redalert.mod`) plays before battles.
- **Mode sounds** (lander pickup, hazards, scan, menu click) are SID
  effects in `g_sfx`. The lander's samples (`land_*.wav`) may become
  digis through the existing player (M§11.5) if the RAM allows it.
- *As built (2026-12-26/27):*
  - **The tunes:** `tools/mkmusic.py` converts UQM's 36 mode, starbase,
    slide and conversation MODs (`make uqmmusic/stamp`: `uqmmusic/<name>.bin`,
    53 KB in all, 18 KB packed), and its TRIMMED tunes: a song's opening
    for a program short of RAM (`convert_song`'s budget: as many of its
    played runs as fit, looping back to its loop if that is among them,
    else to its start). `mod2sid.py`'s new `read_song` follows
    a song as it plays (Bxx jumps, Dxx breaks with their row) to the
    first position it plays again, and `convert_song` stores each
    played run of a pattern once per voice, the main stream jumping
    back to the loop's run. MELEE64's ditties and battle music are
    converted as before (byte for byte). `make sids` writes each as a
    PSID (`uqmmusic/<name>.sid`, the player at $1000) to listen to in
    VICE's `vsid`.
  - **The player** (`music_c64.s`; `mus_pause` now nests) costs about
    790 bytes in a program and 135–265 cycles a frame (2,400 at most,
    when three notes start at once). `MUS_LITE` (the game's programs):
    without `mus_over` and its saved state, 663 bytes; `mus_wait` waits
    for the tune's end. `MUS_HIGH`: its code and tables in the segment
    MUSCODE (`prg.cfg`: loaded after ONCE, over the BSS, so it takes no
    room there; `crt0_prg.s` moves it to MUSRAM, `__MUS_RUN__`, before
    the BSS is cleared). A program with music (`MUS_MODE`): its IRQ sets
    the SID's volume and ticks the player; `disk_load` pauses it (the
    loader stops the IRQ: no note hangs while it loads); `res_switch`
    is `mus_switch` (`res64.h`): the music stopped, then the resident
    switch.
  - **SLIDES:** the scripts' MUSIC (`mkslides.py`'s opcode $0B): the
    intro plays `introx`, the ending `victoryf`, its victory
    sequences `victory1` and `victory2` (§7.15).
    The tune pauses while a picture loads, as the script's clock does.
    `make vice-slides` checks that it plays.
  - **LANDER:** UQM's orbit tune, from the landing on; its tick is at
    the end of `irq_split` (no timed line after it until `irq_top`).
    150 bytes left. `make vice-lndmus` (`lander_m`: the game's LANDER
    taking its hand-over from the disk, as the check's) checks that it
    lands and plays.
  - **ORBIT:** the orbit tune's first 34.6 s of 96 (`orbit_o`, 267
    bytes), from the scan menu on (after the setup's loads and its long
    `sei`); 25 bytes left. `vicecamp.py --orbit` (in `make vice-camp`):
    into Mercury's orbit, the music looked at.
  - **COMM:** the player (`MUS_HIGH`) and the starbase menu's tune at
    $CC00–$CFED, the font's reversed half (COMM copies only the ROM's
    first 1 KB: `mktext.py`'s PETSCII never shows a code above $7F);
    the red alert (66 bytes) in the program. Each script's song
    (`mkcomm.py --music`: comm.c's AlienSong, `uqm.rmp`) after its
    overlay in the slot, the header's sixth word (`comm_ovl.tune`);
    whole where it fits with the portrait, else its opening: the
    Melnorme's 61 s of 81, the starbase commander's 34 s of 176. It
    starts when the conversation does (HAIL); the red alert plays to
    its end before the encounter's choice (encount.c InitEncounter);
    the starbase's menu plays `starbase`, its overlay `sb` the outfit's
    (`game/sbmus_c64.s`) and the shipyard's (the file `ydtune`, §7.10). A load into the slot stops
    the tune first (it may be there). 160 bytes left in COMM; the
    tunes took 72 blocks (the game's disk: 15 free). `vicecamp.py`
    looks at the music while a portrait is up (`--talk`, `--starbase`).
  - **Disk room:** the campaign's battles show no ship picture while a
    ship loads (UQM has none): `data/pics` (80 blocks, 27 files) is
    MELEE64's only. `battlec` has 671 bytes free (306 before).
  - **One race code file a race (2027-01-01):** `R<nn>A` and `R<nn>B`
    are the same objects linked for slot 0 ($E000) and slot 1 ($EBC0),
    so B is A with each address in the slot moved by $0BC0: a low byte
    + $C0, a high byte + $0B or + $0C (the carry), or a word + $0BC0.
    `tools/mkreloc.py` finds every byte in which B differs, writes those
    as a table (a byte an entry: the kind and the gap since the last;
    3,916 bytes for the 27 races, the largest 335) and checks that the
    table applied to A gives B. The table rides in front of the race's
    packed sprites (`ovlc/S<nn>`, written to the disk as `s<nn>`). With
    `UQM_CAMP`, `r64_load_ship` loads that file into the slot's sounds'
    buffer (`g_digi`, 1,536 bytes; their file comes last), unpacks the
    sprites from past the table's end ($FF), always loads `r<nn>a`, at
    the slot's address, and for slot 1 runs `r64_reloc`
    (`game/reloc_c64.s`, 96 bytes) over it. The game disk has no
    `r<nn>b`: 178 blocks fewer, the sprites' files 15 more, **162
    blocks free** (0 before). `battlec` 1,045 bytes free (1,184).
    MELEE64 and disk 2's SuperMelee (MELEE64's BATTLE, `ovl/`) are as
    they were. `make vice-samatra` compares both slots with `R<nn>A` and
    `R<nn>B` once the Sa-Matra is in (its writable segments left out, as
    `ovlc/<race>.map` gives them): the Sa-Matra's 2,997 bytes in slot 1,
    relocated on the C64, are B's byte for byte (its table has every
    kind of entry).
  - **HYPER and SOLARSYS** had no room (SOLARSYS 41 bytes free, HYPER
    147 and 331 in hyhi). As built (2026-12-27): the missions and the
    rare events (`gameevr64.c` gev_rare: the Kohr-Ah's victory and
    genocide, the Pkunk's, Thraddash's, Ilwrath's and Mycon's missions,
    the Zoq-Fot-Pik's distress and death, the Shofixti's return, the
    Utwig and Supox, the Spathi's shield, the Arilou's check on the
    Umgah, the Yehat's rebellion; 3.6 KB) are a file each program loads
    when one falls due (`GEV_LOAD`: `gevh`, `gevs`, 15 blocks each,
    linked against the program's labels by `tools/mkgev.sh`, as
    SOLARSYS's special systems are). The daily part stays
    (`gameev64.c`: the Arilou's portal, the hyperspace encounters, the
    races' growth, the Slylandro's), and its dispatcher hands the rest
    on. HYPER's slot is after hyhi's code under the KERNAL, over its
    start-only part (`gnew64.c` in HINEW: a new game, run before any
    event; hyhi loads again each time HYPER starts); the file stays
    there while HYPER runs. The load takes the screen (the loader's
    save is $C000), and `hr_init` draws it again. SOLARSYS's slot is
    its bitmap at $E300 (where its start-only code was), so each event
    loads it again: the screen off meanwhile, the view drawn again after
    (`ssr_invalidate`). Only the flight's clock (`GameClockTick`) runs
    events in either program, never their start-up code. Other programs
    keep the events linked in (COMM, STARMAP, ORBIT). `make evcheck`
    still matches UQM every day; `make vice-gev` (`tools/vicegev.py`)
    makes the Yehat's rebellion fall due in each program's flight
    (`test_save -w hyper`, `-w sol`) and checks its result and the
    screen. Free now: SOLARSYS 2,997 bytes (the panel's lines took
    300), HYPER 140 and 3,664 under the KERNAL after hyhi (3,712 of
    them the slot); ORBIT 13, COMM 90 (the dispatcher's call). The
    game's disk: 12 blocks free (23 before: the two files 30 blocks,
    the programs 19 fewer). That was under the 19 the six saves needed
    then, which went unnoticed until the next change.
    *Packed (2026-12-29):* the two files are stored in `tools/lzb.py`'s
    format (`tools/gevpack.py`: 9 blocks each, 15 before), loaded so
    that they end at the slot's end with their start in the last two
    bytes, and unpacked in place to the slot (`gev_c64.s` gev_unpack:
    `unlzb.inc`, about 0.13 s; gevpack checks with `lzb.py`'s model that
    the writing never overtakes the reading). HYPER keeps its copy of
    the unpacker under the KERNAL (hyhi: 19 blocks, one more).
    *A freeze fixed (2026-12-29):* SOLARSYS blanked and lit its screen
    around the load with `$D011 &=` / `|=`, but bit 7 read is the beam's
    line (bit 8) and written the raster IRQ's: done with the beam in
    the lower border, the IRQ's line went past the frame's end, so the
    frame counter stopped and the flight with it (the screen still
    drawn, the music still), in about half the loads. Both now clear
    bit 7 (`sstest64.c`'s restore too). `vicegev.py`'s music check
    (the voices' countdowns too, three looks) found it.
  - **SOLARSYS's music** (2026-12-29): UQM's space tune (`space.mod`,
    solarsys.c SpaceMusic; 277 bytes converted, whole) with the player
    (`MUS_LITE`), from the start of the flight (after the setup's
    loads, as UQM starts it on entering the system); a switch stops it
    (`mus_switch`), a load pauses it (the special systems' overlays,
    the events' file). UQM plays no sound effects in the flight itself
    (its menus' are in the ship's menu, COMM). The trip's and the
    slice's builds have it too; the check's (`solarsys_t`, 94 bytes
    free) has none. The player costs about 135–265 cycles a frame
    (about 1% of a 25 Hz step). Free: SOLARSYS 1,728 bytes (the music
    970, the unpacker 300). `vicegev.py` checks that it plays on after
    the events' file loaded (not paused, its voices on, their streams
    moving).
  - **HYPER's music** (2026-12-29, the choice made: each side its own
    tune, as UQM's battle.c): HYPER had 137 bytes free and the KERNAL's
    RAM is its code and the events' slot, so the player and a tune are
    a file in that slot (`game/hymusovl_c64.s`, `tools/mkhymus.sh`,
    packed as the events' files): `hymus`, hyperspace's (2,182 bytes
    converted, whole; 6 blocks), and `qumus`, QuasiSpace's (1,588; 5
    blocks). Jumps at the slot's start: the start (the SID's volume,
    the tune), the tick, the stop. `main_hyper.c` mus_load brings the
    side's file in as HYPER starts (after `hy_enter`), after an event's
    file took the slot (`gev_in` then 0: the next event loads its file
    again) and at a portal when the side changes; `mus_in` (1, 2; 0
    none) lets the IRQ tick it (`irq_c64.s` HY_MUSIC). Every load and
    switch first stops it (`hr_off`, which all of them call, does it
    there): the loads stop the IRQ, a note would hang. A load is about
    half a second more as HYPER starts. Free: HYPER 4 bytes; the game's
    disk 7 blocks. `vicegev.py` checks the hyperspace tune after an
    event's file, `vicesave.py` QuasiSpace's after the Portal Spawner.
  - **The saved games' room** (since 2026-12-29 the saves are on a
    disk of their own, §7.14, and this room is the game's): a saved
    game was 10 blocks (6 slots and
    `uqmsaves`: 61 blocks), on the game's disk, which was down to 12
    blocks free (17 after the portraits, 87 with the battles' pictures
    dropped; the tunes took 72, ORBIT's 3). Now the saves are packed
    (version 2, §7.14: a new game's 3 blocks) and a song takes at most
    2,000 bytes (`mkcomm.py` SONG_CAP: its opening loops; Syreen 84 s
    of 230, Slylandro 62 s of 126, Spathi 66 s of 148, Pkunk 76 s of
    128, the commander 115 s of 176, Mycon 161 s of 199): 30 blocks
    free, six saves of up to 4 blocks and the list. After the menu
    sounds and the names' editor (the ship's menu's overlay, 4 blocks
    more): 24 free, six saves of 3 blocks (`test_save`'s real games: at
    most 576 bytes) and the list take 19. With the title's Super Melee
    (§7.1; its disk check in the same overlay): 23 free.
  - **The sound effects** (2026-12-27; `music_c64.s` MUS_SFX): a
    program's effects on voice 3, which the tune gives up while one
    plays (`_mus_hold`, as the battle's). An effect is 6 bytes of the
    program's `sfx_tab` (control, ADSR, the frequency's high byte,
    frames, a sweep per frame); a higher number is the more important,
    and a less important one does not cut it off. SFX_EVENTS adds
    `sfx_events` (a mask's bits through `sfx_map`). The code and the
    table are in the segment SFXCODE, moved at the start to $0580
    (`prg.cfg` SFXRAM, $0580-$06FF: LANDER's LOWBSS ends at $057F,
    COMM's screen is at $C000), so they cost the programs only their
    callers and 3 bytes of BSS.
    - **LANDER** (`lndmus_c64.s`; 226 bytes free, with MUS_LITE now):
      UQM's LanderSounds as SID sounds, from the step's events
      (`lander64.h` LE_*: shots, a creature stunned, a lifeform canned,
      a pickup, the hold full, a crew lost, the quake, lightning and
      lava), the departure at the start, the return at the end (playing
      on as ORBIT loads) and the destruction as the explosion starts.
      `make vice-lndmus` requires an effect heard.
    - **COMM** (`commmus_c64.s`; 106 bytes free): UQM's menu sounds
      (gameinp.c): a move on a direction, a success on fire in every
      starbase, outfit, shipyard and game-menu screen (`ovlui64.c`
      sb_key) and in the conversation's replies (`comm_choose`); a
      failure when the starbase refuses (`sbovl64.c` refused).
      `make vice-save` counts them (`sfx_n`): one a key.
    - **Not:** ORBIT (13 bytes free: the scan's sounds), HYPER and
      SOLARSYS (no room then; both have their music now, above, and
      UQM has no effects in their flight), the lander's samples as
      digis.

### 7.17 Loading feedback

The user's rule (2026-12-31): whenever the game loads and the screen
goes blank, the player must see that it has not crashed ("Going to
hyperspace").  Measured on the trip disk (real speed, a screenshot every
0.3 s): the screen was black 5.4-22 s at each switch, the resident
block's load 5-7 s of it, the rest the new program's own work (ORBIT's
planet about 5 s, LANDER's world about 12.5 s, their loads around it).

A text for every switch was built first: a bank-0 text screen with the
character ROM (no RAM for a font), the message on row 19 at
$0700-$0718 (the C stack's deepest bytes: no program's LOWRAM nor calls
reach them, so it survives the load, the unpacking and the next
program's start), 13 messages by the next program and COMM's mode.  It
cost about 370 bytes in every program (COMM 180 -> 17 bytes free) and
put the game disk 9 blocks over; the user ruled it out ("if printing
text to loading screen consumes too much memory then it have to be
avoided") and chose the cheaper mix:

- **Every load: the border blinks.**  The resident block's fast loader
  (`res_c64.s` fl_sector, UQM64's only) sets the border from bit 3 of
  the page being loaded at each sector's acknowledge, in place of its 3
  NOPs (6 cycles; now 9, ATN goes high 3 cycles later): orange or black
  every 2 KB, about once a second (no fast strobe; the error stays the
  fast colour cycle).  A program ends at RES_LOW ($B180), so a switch
  ends black.  The 4 bytes more came from the switch: `sta $D011` with
  A 0 (the blank, $00), the SID's `lda #0` shared with kreload's.  The
  screen stays blank (no bad lines).  A program's own loads blink too
  (the freeze explained); `disk_c64.s` puts the border back after them
  (LD_BLINK, 8 bytes a program).  MELEE64's resident is unchanged.
- **The long work: a text.**  `ls_c64.s` ls_show (about 105 bytes, one
  message each): ORBIT's planet_build ("Going into orbit": the
  overlays' loads and the half map, in place of its bm_off; the
  orbtopo overlay no longer blanks), LANDER from its start to its
  screen ("Launching the lander"; it blanks before its bank switch).
  The program's own screen set-up (bm_init, the lander's IRQ) replaces
  it.  The bad lines cost about 5% of the CPU while it shows.

## 8. Data tools (new, in `c64/tools/`)

| Tool | Input (`./uqm`) | Output (`c64/data/`) |
|---|---|---|
| `mkstate.py` | `globdata.h` `ADD_GAME_STATE` | `state64.h`: flag offsets and widths |
| `mkstars.py` | `plandata.c` `star_array`, star names in `gamestrings.txt` / `starcon.txt` | star table, names |
| `sysoracle` (C, host) | `planets/generate/*.c`, `calc.c`, `orbits.c`, `libs/math/random.c` + stubs | reference dump of all 502 systems |
| `evoracle` (C, host) | `clock.c`, `gameev.c` + stubs | reference fleet timeline |
| `mkplanet.py` | `planets/*.ct`, orbit pictures | 4-colour ramps per planet type, small orbit sprites |
| `mklander.py` | `lander/` (lander, bio, hazard, energy) | sprites and frame tables |
| `mkcomm.py` | `comm/<race>/` pictures and `.ani` | portrait bitmap, cels, animation table |
| `mktext.py` | `comm/<race>/*.txt`, `gamestrings.txt` | packed text banks, phrase index, shared dictionary |
| `mkcutscene.py` | `cutscene/` | slide bitmaps and text |
| `mod2sid.py` (extended) | mode and conversation MODs | tunes |
| `mkd64.sh` (extended) | everything | 6 disk sides, side ID files, the side and file map the loader reads |
| `chkdata.py` (extended) | the disks | every file's size and format, every phrase, every picture, every side's needed files |

Generated data is committed, as in MELEE64, so building needs no UQM tree.

## 9. Verification

MELEE64's rules carry over: **the C reference runs on the host, the 6502
build must match it, and both are checked against UQM where UQM is
deterministic.**

| Check | What it proves |
|---|---|
| `make test` (extended) | unit tests of every mode's logic on the host |
| `sysoracle` versus the port's dump | all 502 systems generated exactly as UQM does (planets, moons, nodes) |
| `evoracle` versus the port's timeline | story events and fleet movement exactly as in UQM |
| `commwalk` | every conversation reaches only valid phrases and states; coverage report |
| `test_save` | save, then load, gives the same state |
| `test_fuzz` (extended) | campaign battles: flagship builds, 14-ship fleets, endless fleets, crew carry-over |
| `make vice-bench`, `vice-rchk`, `vice-race` (kept) | battles are still bit-exact, with unchanged checksums except the planned changes |
| `vice-hyper`, `vice-lander` (new) | HYPER and LANDER match the host step for step |
| `make prgs` (new) | builds every mode program, reports each one's free RAM, and fails if one overlaps the resident block |
| `vice-sys` (new) | a sample of systems generated on the C64 matches the oracle |
| `vice-play` (built 2026-12-31) | a playthrough of the release disks in one VICE, from the title to the end's title, the game carried through: the intro, the starbase's opening played by UQM's responses (Mercury's radioactives, the Moon base, the Ilwrath's conversation and battle, the alliance named), Fwiffo on Pluto, a save to a blank save disk, hyperspace, the load (the same bytes), then a debug jump to the Sa-Matra, the last battle, the ending, the credits and the title (§11, Phase 9) |
| `make sanitize` (extended) | all of the above on the host with ASan/UBSan |
| `chkasm` (extended) | constants shared by C and 6502 code in the new modes |

**The VICE checks' monitor ports (2026-12-31).** Each VICE the checks
start gets its own free port (`tools/freeport.py` in the shell scripts,
`vicecamp.PORT` and `vicecamp.stop` in the Python ones; `CAMP_PORT` and
the scripts' `*_PORT` still fix one), and each script waits for its VICE
to exit. Before, all used 6512 or 6513: a VICE started while the last
one still held the port ran without a monitor, silently, and the check
failed at random ("the C64 run did not finish", "the monitor does not
answer", "Load Game not reached"). With both old ports held by other
VICEs, the full regression now passes. `vicecamp.mem` also asks again
when a dump comes back short, and each command first drops what an
earlier, late reply left.

A **debug build** (like `uqmdebug.c`) on the host and the C64 can jump
to a star, set any flag, give RU and devices, and start any conversation.
Scripted tests and testers use it to reach late-game states.

## 10. Planned reductions from UQM

| UQM | C64 | Why |
|---|---|---|
| Speech | subtitles only | no room on disk; the SID |
| 320x240, 3D-lit rotating planet | 35 x 33 fat-pixel multicolour sprite sphere from the half-size surface map, 3 colours, dithered light | CPU, RAM |
| Surface topography with `double` | integer version, the same algorithm, looks alike | no floats; speed |
| Hundreds of portrait cels per race, the oscilloscope | the still portrait | disk (about 320 blocks, §7.9) |
| The presentations (`intro.txt`, `final.txt`) | all 12 pictures, 160 x 168 multicolour, on a second disk; UQM's fades as a blanked screen; the subtitles in 3 text rows under the picture; their music (§7.16) | disk, RAM, CPU |
| 50 save slots | 6, on a save disk of their own | disk, the slot list's screen |
| The flight menu in the status panel | the ship's menu: a COMM screen opened with M (HYPER, ORBIT) or fire (SOLARSYS) | RAM in the flight programs |
| The game over's screen | a text screen | — |
| The lander's discovery reports in the lander's window | queued by LANDER, shown by COMM's window (paged, "Lander Report") on the way back to ORBIT | RAM in LANDER |
| The Sa-Matra's comets (a trail of five) and sentinels (aim ahead, avoid each other) | one element a comet; sentinels aim at the target and pass through each other; the push of a sentinel not capped at 4 (a pause instead) | the 3 KB race overlay |
| The Sa-Matra's picture, its shut gate | its body as background characters and two circles to collide; the gate shut drawn black | sprites, element budget |
| Zooming battle view | fixed 256x200 arena (as MELEE64) | M§8 |
| Ambient hyperspace pictures | dot patterns | CPU |
| Kohr-Ah gas ring and other race effects | as reduced in MELEE64 (M§11.4) | element budget |
| Setup menu, netplay, add-ons, 3DO voice/video | dropped | — |
| Surface elevations past ±128 | the C64's integer sums saturate: 34 of 3,269 worlds differ in some cells (by 22 at most, only where UQM's value is beyond ±96) | integers (`topocheck`) |
| The surface drawn by `TopoScale4x` | 3 elevation colours, 2 × 2 cells to a character | CPU, RAM |
| Lander collisions by pixel masks | masks for the sprites; boxes for lava spots, creatures too big for a sprite (drawn halved) and the nodes | sprites |
| The nodes in the element list | the mineral and energy nodes stay outside it (no random numbers are drawn for them, so the order is unchanged) | element budget |
| UQM's element pool | at most 96 on the surface; a disaster that finds none is left out (as UQM's `AllocElement` failing) | RAM |
| The nodes taken, kept for every world | the newest worlds that fit in 124 bytes of RAM (about 8–17), every world in the saves (about 4.5 KB: 300 to 640 worlds): a world past those between two saves gets its nodes back | RAM, disk |
| Back from the surface | ORBIT makes the world again (its encounter left out) and shows the report again | separate programs |
| The lander's sounds (samples); UQM's take-off key | SID sounds (§7.16); RETURN takes off | disk, the SID |

Everything that changes **gameplay** is ported exactly: physics, battle
rules, system and node generation, events, prices, fuel use, encounter
odds, conversation logic. Only presentation is reduced. A deviation in
gameplay must be listed here.

## 11. Phases

Each phase ends playable, with its checks in `make test` or VICE, and
with the battle checksums unchanged unless the phase says so.

| # | Phase | Contents | Exit criteria |
|---|---|---|---|
| 0 | **Foundation** | Split MELEE64 into the MELEE (menu) and BATTLE programs; the resident block with the game state, the mode switch and the **fast loader** (KERNAL fallback kept); one `.cfg` per program and `make prgs`; multi-side `mkd64` with side IDs; measure the RAM and disk budgets of §4–5 | SuperMelee plays as before through MELEE → BATTLE → MELEE switches; all MELEE64 checksums and render hashes unchanged; BATTLE links below the resident block; a switch takes under 5 s on a 1541 in VICE (true drive) and works with the KERNAL fallback |
| 1 | **Galaxy data** | `mkstate`, `mkstars`, `sysoracle`, `evoracle`; the clock and events as shared source; the STARMAP program | The starmap shows all stars, names, zoom levels and spheres; events match the oracle until 2160 |
| 2 | **Hyperspace** | HYPER program with QuasiSpace, fuel, encounters (stub: "encounter with X"), entering a system (stub) | Fly from Sol to any star at 25 Hz; host and VICE checksums match |
| 3 | **Solar system** | SOLARSYS: generation (default + special sub-overlays), outer and inner views, IP groups, orbit, scans, planet report | `sysoracle` matches on all 502 systems; enter and leave every special system |
| 4 | **Campaign battles** | Encounter screen, pick ship, flagship overlay, 14-ship fleets, endless fleets, salvage, IP planets in battle, red alert | Battles from hyperspace and from systems; crew carries over; `test_fuzz` covers the flagship builds |
| 5 | **Dialogue** | COMM program, `mktext`, `mkcomm`, `commwalk`; first the Starbase commander and Spathi (Fwiffo), then all 27 | Every script passes `commwalk`; every race talks in VICE; encounters lead to dialogue, then battle |
| 6 | **Starbase** | Starbase menu, outfit, shipyard, time passage, the bomb | Vertical slice: new game → Sol → starbase → outfit → hyperspace → another star → back |
| 7 | **Lander** | LANDER program, integer surface generation, creatures, hazards, cargo, RU at the starbase | Land on every planet type; collect, stun, survive hazards; host and VICE match on a scripted landing |
| 8 | **Ship's systems** | Devices, cargo, roster, save and load, game over | `test_save` passes; every device works in its story situation |
| 9 | **Story complete** | All event hooks, all special systems, Sa-Matra, intro, ending, credits | A full playthrough from a new game to the ending, with saves along the way (debug jumps allowed for speed) |
| 10 | **Polish and hardware** | The faster pack format and transfer (§4) if not done earlier; real PAL C64 with 1581 (or SD2IEC), 6581 and 8580; optional 1541 D64 sides and EasyFlash builds; MELEE64's open items (M§9) | Plays on real hardware; no image swap during one trip in the common routes |

**Phase 0 status (2026-12-22, branch `uqm64-phase0`):**

- **Done:**
  - MELEE and BATTLE programs from the shared source (`make prgs`), with
    `prg.cfg` and `crt0_prg.s`. MELEE is 25 blocks packed; BATTLE is 81
    blocks packed, with 2.3 KB free below RES_BASE.
  - The resident block at $B300 with the state handed between programs.
  - The boot file, the fast loader with the KERNAL fallback, unpacking
    while loading, and the switch test (`make vice-switch`,
    `make vice-switch-kernal`).
  - The release disk `melee64.d64`: the packed boot file "melee64", then
    "melee" and "battle", then the ship files. 0 blocks are free.
- **Checks:**
  - `make test` passes. The host bench results are unchanged:
    `bench` 8168/47AA, `bench race1` FD85/C048, `bench race2` the same as
    before.
  - `vice-bench` matches (8168), and so does `vice-rchk` (render 47AA).
  - The one-program `melee64.prg` still builds.
  - `vice-pack` fails exactly as it did before Phase 0: BASIC's SAVE
    cannot read the RAM from $A000 on, and everything below matches.
- **Not met:** "under 5 s". Measured: MELEE 5–7 s, BATTLE 10.2 s (§4,
  with what is left). The switch test's limit is 11 s until then.
- **Deferred:**
  - Multi-side `mkd64` with side IDs, until the first second side is
    needed (Phase 5, dialogue): no file needs it yet.
  - A hands-on SuperMelee playthrough of the release disk. The autotest
    builds play MELEE → BATTLE → MELEE through the same code. The release
    disk boots to the menu in VICE.

**Phase 1 status (2026-12-22, branch `uqm64-phase0`):**

- **Done:**
  - Generated data, committed (`make uqm-data` remakes it from `../uqm`):
    - `data/state64.h`: 447 flags in 155 bytes;
    - `data/stars64.h`: 502 stars, 16 QuasiSpace stars, the names;
    - `data/fleet64.h`: the 24 fleets' start, names and colours;
    - `data/tiny64.h`: UQM's tiny font, ASCII 32..126.
  - The game state in the resident block: `uqm_game` at RES_GAME $BA00
    (`game/gstate64.h`), kept across programs; `res_state.game_ok` says
    it holds a game.
  - The clock and events as shared source (`gstate64.c`, `gnew64.c`,
    `clock64.c`, `gameev64.c`; about 8 KB of code). A day costs about
    34,000 cycles on average and at most about 165,000 (the genocide day).
  - The STARMAP program (`game/main_starmap.c`, `starmap64.c`,
    `bitmap64.c`, `bm_c64.s`):
    - a hires map of 256x200 and a status panel of 64x200;
    - the 5 zoom levels, the stars by class and colour, the names, the
      spheres with their race names, the fuel range, the grid;
    - sprites for the cursor, the ship and the autopilot target;
    - a cell priority (grid 0, sphere 1, star 2 + class) decides whose
      colour an 8x8 cell gets;
    - until the other programs exist: D, M and Y pass days, T shows every
      sphere, a new game starts when there is none.
  - The disk: `make uqm64` gives `uqm64.d81` (boot "uqm64", then
    "starmap"). On a 1581 the boot used the KERNAL loader (the fast
    loader was 1541-only until Phase 3). STARMAP is 31,890 bytes, 19,453 packed (77
    blocks), with 7.6 KB free below RES_BASE.
- **Checks:**
  - `make evcheck`: UQM's own `clock.c` and `gameev.c` against the port,
    every day of 3 scenarios to 2160 and beyond (quiet bab2, 1779 days;
    story 44ad, 2296 days; frenzy 0530, 3971 days). Every mission, the
    3 genocide variants and game over are covered. Without `../uqm`,
    `make evexpect` (part of `make test`) checks the recorded hashes.
  - `make vice-ev`: the C64 build of the events gives the same hashes.
  - `make vice-starmap`: 8 renders on the C64 (zoom 0..4, a cursor move,
    2159 at zoom 0 and 1) equal the host's bit for bit, colours
    included. The 6502 routines (`bm_c64.s`) and their C versions (the
    host's) are thereby the same.
- **Speed** (PAL, `make vice-starmap-prof`):
  - a zoom (one redraw) takes 1.2–1.5 s: stars and spheres about 0.4 s
    each, the panel and grid about 0.2–0.3 s each;
  - entering the map takes about 3.6 s the first time (the new game and
    the stars' base coordinates);
  - a cursor move costs about 20,000 cycles (about a frame).
- **Not done / deferred:**
  - Search by name, the autopilot path line, the sphere animation.
    (Since: the search and the path line done, the animation dropped:
    §7.5.)
  - The controls were not tried by hand (VICE's monitor cannot hold
    keys): play `make run-uqm64` once.
  - Faster drawing: make the stars' base coordinates at build time.
    (Only the visible arcs of large ovals: done 2026-12-30, Phase 9's
    "The solar system's redraw".)
  - `sysoracle` moves to Phase 3, where the solar systems are made.

**Phase 2 status (2026-12-22, branch `uqm64-phase0`):**

- **Done:**
  - The HYPER program (`game/main_hyper.c`):
    - `hyper64.c`: the flight, a port of `hyper.c` with the parts of
      `sis_ship.c`, `ship.c`, `process.c` and `starcon.c` it runs
      through; the header lists the differences from UQM;
    - `hyrender64.c`: the screen;
    - `stars64.c`: star lookup;
    - 6502 kernels in `hy_c64.s` and `hyr_c64.s`.

    HYPER does not use the battle element engine: its stars, portals
    and globes are small tables made anew every frame, as UQM makes
    them.
  - **Hyperspace and QuasiSpace:** fuel, the autopilot, the stars to
    enter, the encounter globes, the Arilou portal and the player's
    portal.
  - **The screen:**
    - sprites for the flagship, stars, portals and globes;
    - a starfield of 36 dots in 3 planes (UQM has about 180);
    - the radar, redrawn every 8th frame with the work spread over 4
      frames (UQM redraws it every frame);
    - the panel: the place, fuel and date.
  - **Stubs until the later phases:**
    - a new game leaves Sol at once;
    - an encounter shows the race and ends in peace;
    - a star shows its name;
    - fire or RETURN opens the STARMAP program, and RUN/STOP there comes
      back with the flagship where it was.
  - **Data:** `tools/mkhyper.py` makes `data/hyper64.h` from `../uqm`:
    the sprites, the flagship's collision masks as row spans, and the
    font.
  - **Memory:**
    - The player build is 42,002 bytes from $0801, with 1,288 free below
      RES_BASE; LOWBSS has 28 bytes free.
    - Two more parts for $E000 at start:
      - "hyspr" (4,994 bytes): the sprites and the font, copied into
        the VIC bank. Later (for disk room) no file of its own: a part
        of the packed program (`hyper.cfg` SPR, `tools/pack.py --spr`),
        which the resident block's switch unpacks at $E000; HYPER no
        longer loads it (20 blocks fewer on the disk, the program's
        file 5 more);
      - "hyhi" (7,879 bytes): code and data under the KERNAL, 309 bytes
        free.
    - The VIC bank:
      - screen at $C000;
      - sprites at $C400 and $D000 (under I/O);
      - characters at $C800, including the radar's two sets;
      - buffers that are written before they are read at $C600 and
        $CEA0.
  - **The disk:** `uqm64.d81` holds "uqm64", "hyper" (105 blocks
    packed), "hyspr", "hyhi" and "starmap", with 2,916 blocks free. The
    boot starts HYPER.
  - **The math split:** `phys_c64.s` (arctan, the velocity's current and
    next step) and `sqrt_c64.s` moved out of `math_c64.s`, so HYPER
    links them without the battle code. The square root now skips
    leading zero bytes.
- **A loader fix (MELEE64 too):**
  - **The bug:** `disk_c64.s` (every load) and the switch in
    `res_c64.s` cleared $0200–$03FF before calling the KERNAL, but not
    the KERNAL's zero page. A game variable at $94 with bit 7 set made
    LISTEN first send a "waiting" byte, so the bus jammed and every
    retry failed with status $80. A value of $7F at $91 would read as
    STOP held down.
  - **The fix:** $90–$FF are now cleared too. HYPER hung on its first
    load in some builds, depending on where cc65 placed the variables.
  - **MELEE64's boot:** it still packs to exactly 7 blocks (1,778
    bytes); its disk has 0 blocks free, as before.
- **Checks:**
  - **The marks:** `test_hyper` (in `make uqm-test`) flies a scripted
    check, `game/hytest64.c`, through 8 marks:
    - sol, to_star, manual and menu;
    - spathi (an encounter);
    - reform;
    - portal (into QuasiSpace);
    - quasi_out.

    At each mark it prints the state checksum and a hash of the whole
    screen: VIC registers, colours and sprites.
  - **`make vice-hyper`:** the C64 build gives the same values at
    every mark, over 2,014 frames, drawing every frame.
  - **Speed** (`make vice-hyper-speed`): the flight from Sol to the
    nearest star (161 frames, the exit criterion) takes 38,704 cycles a
    frame, which is 25.5 Hz against a budget of 39,408. Of that,
    hy_step is 21,042 and the drawing 17,662.
    - Over all 2,014 frames the average is 29.8 Hz.
    - The slowest single frames are about 80,000 cycles in flight and
      up to 147,000 at events.
  - **`make vice-hyper-prof`:** a sampling profile of one segment
    (`tools/viceprof.py` reads the PC over the remote monitor).
  - **Unchanged:**
    - `make test` and `make sanitize` pass;
    - MELEE64's `d64` builds (chkdata good);
    - `vice-bench` matches (8168);
    - `vice-switch` and `vice-switch-kernal` pass (MELEE → BATTLE 10.2 s
      and 6.0 s, as before);
    - `vice-ev` matches all 3 scenarios;
    - `vice-starmap` matches all 8 renders.
- **What made 25 Hz:**
  - Exact integer shortcuts, each checked over its whole range on the
    host:
    - the fuel distance's LOGX/LOGY identities;
    - a bound that skips the square root.
  - A cache of the stars near the screen, refreshed with the radar's
    list.
  - Exact rejects before the mask tests. Unsigned 16-bit sums are cast,
    because on the host they would not wrap.
  - Panel numbers that change in place.
  - 6502 code for:
    - the dots and the radar grid;
    - the sprite placer and the stars in the window;
    - the coordinate conversions and the digits.
- **Not done / deferred:**
  - The hyperspace menu (Starmap only, for now).
  - Encounters and entering a system lead nowhere yet (Phases 3–5).
  - The controls were not tried by hand: play `make run-uqm64` once.
  - Hyperspace's music (since 2026-12-29: §7.16).

**Phase 3 status (2026-12-23, done, branch `uqm64-phase0`; the exit
criteria met: the oracle on all 502 systems, every special system
entered and left):**

- **Done:**
  - **SOLARSYS** (`game/main_solarsys.c`): `ss64.c` is the flight
    (`solarsys.c`, `orbits.c`, the flagship's parts of `ipdisp.c`),
    `ssr64.c` its screen, `ipdraw64.c` what it shares with ORBIT. The
    flagship is a hires sprite made at start from its 16 masks.
  - **ORBIT** (`game/main_orbit.c`): `orbit64.c` loads the world SOLARSYS
    left, `orbr64.c` draws the planet report (`PrintCoarseScanPC` and the
    node counts). Conversations and battles are messages for now.
  - **A new game** starts in Sol's system (IN_INTERPLANETARY, as UQM's):
    HYPER hands it to SOLARSYS.
  - **Overlays:** `tools/mkssovl.sh` links 6 groups of the special
    generators for each program: "ssfl1".."ssfl6" (flight parts, at most
    741 bytes) in $C800–$CAFF for SOLARSYS, "ssgen1".."ssgen6" (at most
    2,327 bytes) in $C400–$CFFF for ORBIT.
  - **Memory (before the IP groups; now: below):** SOLARSYS 4,711
    bytes free below RES_BASE ($B200), ORBIT
    2,714 (with the groups; the check builds 510 and 551, HYPER's 380).
    SOLARSYS's VIC bank: screen $C000, the flagship's sprites $C400
    (the check's record instead), the overlay $C800–$CAFF, the IP
    groups' arrays $CB00–$CFFF (`SSRAM`, 1,280 bytes), bitmap $E000 (the
    loader's 768-byte save at its start: a new system is drawn after
    its overlay loads).
  - **Speed (before the IP groups; now: below):** `ss_step` took 27,935
    cycles a frame on average (from
    38,496): the zoom's division became an exact shift (checked for every
    value by `test_ssscale`) and the collision test skips far planets.
    A frame without a redraw fits 25 Hz; a redraw (a zoom, the inner
    view) takes about 10 M cycles.
- **Checks:**
  - `make syscheck`: the generators are UQM's (20 states × 2), also
    after the flight/orbit split.
  - `make vice-orbit`: ORBIT on the C64 makes the same orbits and report
    screens as `test_orbit` on all 54 special worlds.
  - `make vice-solarsys`: the C64 flies all 54 special systems (in, to
    the special world, into orbit and the hand-over, back, out) and the
    Sol drift exactly as `test_solarsys`: 271 marks, 88,079 frames.
  - `make vice-trip`: from the boot, a new game goes HYPER → SOLARSYS →
    ORBIT → SOLARSYS → HYPER by itself (`SS_TRIP`, `OR_TRIP`).
  - Unchanged: `make test`, `evexpect`, `vice-hyper`, `vice-starmap`.
- **Measured:** a switch on the 1581 through the KERNAL took 41–57 s
  (HYPER 57, SOLARSYS 44, ORBIT 41): about 0.5 s a block. So the 1581
  fast loader was written now (§4): 8.6–11.3 s.
- **Loader speed-ups left (§4):** the byte-oriented pack format and a
  faster transfer, about 2 s each per switch.
- **IP groups (stage 1: the store; 2026-12-23):**
  - `grp64.c` is `grpinfo.c`'s two state files kept as a pool in the
    game state (896 bytes; `GRP_POOL`): per file a header (offset,
    group count, ships per group) and each group as race, count and
    flags, the captains' names as nibbles (bytes if one is out of range)
    and crews only if not the race's default. The random file's list
    (group 0, or the live queue parked for ORBIT) is at the pool's end,
    11 bytes a group. `grp_pool_max` measures the peak.
  - The live queue `ip_group_q` is struct-of-arrays (`grp_b[12][32]`):
    it saved 1.5 KB of code against an array of structs.
  - `grpinit64.c` is the generators' `initNpcs`/`reinitNpcs` (BuildGroups,
    the Sa-Matra guard, the Shofixti, Zoq-Fot scout, Melnorme and colony
    groups); `uninitNpcs` is in `grp64.c`. ORBIT parks and unparks the list.
- **IP groups (stage 2: the flight; 2026-12-23):**
  - `ipgrp64.c` is `ipdisp.c`'s `DoMissions`, `ip_group_preprocess` and
    the flagship's juggle of the display list (every 42 frames the
    element after it goes to the end), line by line on the queue's
    arrays; `NotifyOthers` is in `grp64.c` (ORBIT's too). An element
    keeps its velocity as `GetCurrentVelocityComponents` gives it back
    and its `TravelAngle` (FULL_CIRCLE for a zero velocity set, 0 for
    one zeroed). The order: the entry's pass (the flagship APPEARING,
    the groups alone), then each frame the flagship and the groups.
  - **Collisions, simpler than UQM's** (the user's choice): once a frame
    after the pass, at the new places, not through the frame. The
    flagship meets the first solid group whose point (`IPF_POINT`) is
    on its mask: `EncounterGroup`, the group reforms (100 frames,
    flashing), `NotifyOthers (ALL_CLEAR)`, `START_ENCOUNTER`
    (`SE_MEET`). UQM calls `NotifyOthers` in the middle of the pass, so
    after a meeting the random numbers may differ from UQM's. Two solid
    groups on one pixel: the one a moving group hit stays where it was
    drawn, and its location becomes that display point, as UQM's
    `Object.Point` quirk does.
  - **The encounter is a stub:** the border flashes a second and the
    flight goes on (`ss_encounter_end`: a new display list, as on
    UQM's return without a battle).
  - **Drawing:** each race's melee icon (frame 1 of `*-meleeicons.ani`;
    `tools/mkip.py` writes `data/ipicon64.h`, 432 bytes) XORed into the
    bitmap at the group's display point and XORed again to go. The rows
    the 7/8 scaling folds together are ORed first. `bm_xor_core`
    (`bm_c64.s`) shifts and XORs a row. The icon takes its cell's
    colour.
- **Memory (SOLARSYS, with the groups):** the code had overflowed by
  3 KB. Fixed by: the struct-of-arrays queue; the code a program runs
  only as it starts (`ENTCODE`/`ENTDATA`: `grpinit64.c`, `uqm_new_game`)
  linked to $E300–$FF3F, where the bitmap goes after (`pack.py --ent`,
  a third part of the same file); the IP masks and the planet tables
  (3,985 bytes) moved to the RAM under the I/O (`pack.py --hi`, staged at
  $C000, moved by `crt0_prg.s`; read through `io_c64.s`); the asm square
  root; dead code fenced off. The packed stream puts the parts above the
  program first and the program last, from $0800, so the in-place
  unpacking never overtakes its input. The resident unpacker banks the
  KERNAL out for a match's copy: above $E000 it reads back what it wrote
  to the RAM under the ROM.
- **Checks added:** `make syscheck` runs `-g`: in each system the groups
  as built on entry, after meeting the first one (its ships destroyed or
  half their crews), leaving, and entering and leaving again, are UQM's
  real `grpinfo.c` and `state.c` byte for byte (502 systems, 20 states
  × 2; the random states clear the `*_GRPOFFS` game states, offsets into
  the defined file). The pool's peak: 691 of 896 bytes, none lost.
  `make vice-sys` (the generators on the C64: 502 systems, both modes)
  runs without the groups (`-DSYS_NO_GROUPS`; the host shows they change
  no world) and with the game state at $C000 (`UQM_GAME_AT`): with the
  block at $B200 the program overlapped RES_GAME. The C64's groups are
  checked by `vice-solarsys`, whose marks sum the pool.
- **Memory (stage 2):** the flight's code grew by about 7 KB. Fixed by:
  more of the code run only at entry in `ENTCODE` (`ss_enter`,
  `load_solar_sys`, the planets' generation, `GetGroupInfo`); the
  groups' arrays in `SSRAM` ($CB00–$CFFF; the overlays' slot capped at
  $300 bytes); the orbits' COSINE/SINE table (128 bytes, filled at
  entry) in `TOPRAM` ($FF40–$FFF9, after the bitmap, before the CPU's
  vectors); file statics instead of cc65's stack locals; the trip's
  target found once, at entry. SOLARSYS has 714 bytes free, the trip
  265, the check 1,079.
- **A KERNAL trap found by the check:** `disk_load` restored the
  KERNAL's vectors with RESTOR ($FD15), whose VECTOR stores each byte
  back into its own table: with the ROM banked in, into the RAM under
  it at $FD30–$FD4F. That RAM is SOLARSYS's `ENTRY`, and an overlay
  loads while `ss_enter` runs: the group setup's tables (`ENTDATA`)
  were overwritten whenever the entry code's size put them there (the
  Yehat system's groups differed from the host's). `disk_load` now
  copies the vectors from the ROM table itself. The mode switch's
  RESTOR is harmless: the next program loads after it.
- **The check builds have no game events** (`SS_NO_EVENTS`, also
  `test_solarsys`): the events come and do nothing. vice-ev checks
  them, and the check's program has no room for their 4.5 KB.
- **Speed (stage 2):** the groups made a frame about 2.5× slower in the
  check's systems. Exact speed-ups: `planetOuterLocation` cached until a
  planet's display point or the zoom changes; `reaches` without 32-bit
  products (a speed's square is below 2^15, so a distance of 256 is
  not reached); `scale_loc` in 16 bits; `ph_sine` in assembler on cc65's
  multiply (`sine_c64.s`, `PH_SINE_ASM`); `scale_loc` in assembler
  (`ss_scale7`, checked against the C for every value and shift); the
  orbits' points from a table; the icons' rows XORed in assembler
  (`bm_xor_core`). `tools/viceprof.py` found them. In the check's
  flights (the special systems, up to 6+ groups) the groups' pass went
  from 58,549 to 41,434 cycles a frame and the frame from 7.1 to 8.6 Hz:
  still well under 25 Hz. **Open:** the step's other half (the
  flagship's planet checks, `check_ship_location`; the collisions), the
  groups' `ss_to_display` and velocity `polar` (the movement stays
  exact: no skipped passes).
- **Frame rate after Phase 9** (2026-12-25; all exact: the host
  checks' output is unchanged and `make vice-solarsys` gives "the C64
  is the host" on all 271 marks):
  - **Measured** over the check's 88,079 frames in 54 systems: steady
    flight went from 8.5 to 17.8 Hz (`ss_step` 72,644 → 46,141 cycles a
    frame, drawing without a redraw 9,299). A view's redraw (a zoom, a
    planet's view) takes about 2.5M cycles; the slowest frame with one
    went from 10.3M to 4.8M. `tools/vicess.sh` now prints the steady
    rate and the redraw's cost.
  - **The groups:** their state and display points as byte arrays
    (`ipg_xl`/`ipg_xh`…, `PH_WGET`/`PH_WPUT` in `physics64.h`); the
    display point by the view's shift (`ss_rshift`, `ss_scale`), worked
    out once a pass; `reaches` on byte squares with 17-bit carries.
  - **The flagship:** the planet collisions (`check_intersect`) walk
    their images by pointers, with the far test folded into one compare
    and the coordinates in `TOPBSS` statics; `inertial_thrust` squares a
    byte.
  - **The icons:** `ssr_c64.s` XORs an icon in the window straight into
    the bitmap (`bm_xor_core`); at the edges `bm_xor_row` clips as
    before.
  - **The redraw:** `TFB_Random` without the division (`RAND_FAST`) and
    without its 768-byte table (`RAND_SHIFT`: A × s by shifts and adds;
    `make vice-rand` checks it as the other two); the star background's
    pieces through `ip_stamp` on the pixel cores (`bm_star_dot_core`,
    `bm_odot_core`), with static locals; its modulos by `ssr_mod`.
  - **Memory:** SOLARSYS has 489 bytes free below the resident block
    (it had 1); unused `gstate64.c` functions are left out of it.
- **25 Hz in flight** (2026-12-25, second round; exact as the first):
  - **Measured** over the 54 systems: steady flight at 26.4 Hz
    (`ss_step` 32,883 + drawing 4,485 cycles a frame, within 25 Hz's
    39,408). `vicess.sh` now times `ss_step` alone and takes the check's
    own timers off (calibrated at the start, about 4,100 cycles a step):
    the rates are the game's, not the check's.
  - **The icons:** the 7/8 scaling puts the rows on consecutive screen
    rows with rows m and m + 1 (m = 7 y & 7) on one, so `ssr_icon_xor`
    steps the bitmap address row by row and shifts each row at most 4
    bits; an icon wholly outside the window is skipped (it went through
    `bm_xor_row` row by row): about 4,400 cycles an icon before.
  - **The collisions:** `ss_box` (`ssr_c64.s`) is `ss_intersect`'s
    far test and boxes in assembler; the masks' pixels stay C.
  - **The groups:** `reaches` answers from exact bounds before its
    squares (checked against the full comparison on 2.9 million cases);
    the orbit points as byte tables; byte copies without pointers.
  - **The flagship:** `inertial_thrust` keeps the angle's and top
    speed's sines until the ship turns; `sq32` by `umul16x16r32`; the
    display point without `ss_to_display`'s pointers.
  - **`planetIndex`** without cc65's division (14 k bytes: 7 k × 37 >>
    8 is k for k < 86; the host keeps the division).
  - **`ss_scale7`** in `game/scale_c64.s`, unrolled (144 cycles, was
    193): `make scalecheck` (in `make test`) runs it in `tools/m6502.py`
    against the C for all 65,536 values at each shift.
  - **Memory:** SOLARSYS has 41 bytes free; ORBIT 79. **Open:** room
    (entry-only code that could go to `ENTCODE`), then the other modes'
    rates (LANDER, ORBIT's sphere, HYPER at about 25).
- **The solar system's redraw** (2026-12-30; exact: the host checks'
  output unchanged, `make vice-solarsys` "the C64 is the host" on all
  271 marks, `make vice-starmap` and `vice-orbit` the host's):
  - **Measured:** a redraw (a zoom, a planet's view) went from about
    2.50M to 1.43M cycles (2.5 s to 1.4 s); the slowest frame with one
    from 3.78M to 2.85M. Steady flight is unchanged (26.3 Hz). The star
    map's ovals share the walk: a zoom 1.0–1.3 s (zoom 1 from 1.39 s, a
    cursor move from 2.58 s to 2.42 s).
  - **Large ovals** (radius 128 on; the orbits): `bm_oval_large`
    (`bm_c64.s`; its C, `bitmap64.c`, is the host's) walks only the
    steps whose points may be on the map, jumping the walk's state
    between: at step x, y is the largest with y² − y < r² − x² and
    d = (x + 1)² + y² − y − r² (checked against the walk on all 22.6
    million steps of radii 1..8000), so y = ⌈m / 2⌉ with m = isqrt (4
    (r² − x²)). `make ovalcheck` (in `make test`) draws 2,160 random
    ovals with it in `tools/m6502.py` against the whole walk: the
    bitmap, colours and priorities the same. An oval's points go a row
    at a time (`orow`: the cells' and bitmap's pointers once for the
    row's points, only if one is on the map; `opt`).
  - **The star background:** `ssr_stars` (`ssr_c64.s`) is the pieces'
    loop; their modulos (`mod`: the high byte less d, then 8 steps of
    one byte; all 16-bit values and divisors 128..255 checked); a piece
    of one pixel (240 of the 280) without the stamp's loops.
  - **`ip_stamp`** in assembler (`ssr_c64.s`; the C is the host's): the
    columns in the clip worked out once, each row's pointers once
    (`bm_orow`, `bm_opt`, `bm_spt` from `bm_c64.s`), the 1-byte rows of
    the frame last drawn kept (the masks are under the I/O).
  - **`TFB_Random`** (`RAND_SHIFT`): A × s as s (1 + 2⁸) plus s shifted
    on, added at A's bits (bit 14: s << 6 a byte up): 851 cycles a
    call, was about 1,800 (`make vice-rand`).
  - **Memory:** SOLARSYS has 1,137 bytes free, its check build 225: the
    line cores (`NO_LINES`), `bm_plot` and `bm_cell` left out; the
    check's starting fleets' tables and `UNIVERSE_TO_LOGY` in `ENTCODE`.
  - **Left:** the ovals (about 0.47M a redraw) and the star background
    (about 0.55M: 280 `TFB_Random` steps, 851 cycles each) are most of
    it; `ss_orbit_rect`'s 32-bit divisions about 80k.
- **The flight's planet checks and collisions** (2026-12-31; exact):
  - **Measured** (`vice-solarsys`, a frame's average of the check's
    flight, 88,079 frames): `ss_step` 32,899 cycles, of which the groups'
    pass (`preprocess`: their moves) about 21,000; the planet checks
    (`check_ship_location`, `check_intersect`) about 2,900 and the groups'
    collisions (`ipg_collide`: each group's point on the ship, then the
    pairs on one pixel) about 3,300 (a profile's shares).
  - **`ss_intersect`** (UQM's `DrawablesIntersect` on still frames) tested
    the boxes' overlap pixel by pixel, each pixel two calls of
    `mask_bit` (a multiply, the masks under the I/O): up to 225 pixels
    (the ship's 15 x 13) at about 400 cycles, when a ship's box overlaps
    a world's without the masks touching.  Now a row of the overlap at a
    time: each mask's row as 16 bits from the overlap's first pixel
    (`row_bits`: the ship is at most 15 wide), ANDed: at most 13 rows,
    two row reads each.  `ss_step` 32,670 cycles a frame (the check's
    flight reached the pixel loop rarely: 39,662 pixels in all, at most
    27 in a frame; the gain is in the frames where it did).
  - **`make ssintcheck`** (in `make test`, `test_ssint.c`): `ss_intersect`
    against UQM's pixel loop for every ship frame, every frame and every
    place where their boxes overlap (653,404, 157,520 of them overlapping
    without touching), and each row's windows against the pixels (a
    window one pixel narrower, the third byte not read, a wrong shift:
    each found).
  - **Tried, not kept:** ss_box's distance test before the call chain
    (most worlds are within its 80 pixels, so they paid for it twice:
    `ss_step` 32,963).
  - **Left:** the groups' moves (`preprocess`, about 19,000 a frame) are
    most of the step; the groups' pair test in assembler would save
    about 35 cycles a pair (10 to 45 pairs a frame).
- **The lander at full speed** (2026-12-25; exact: `test_lander -v`'s
  checksum of every step in 51 worlds and `--story`'s 30 unchanged,
  `make vice-lander` and `vice-lander-all` the host's):
  - **Measured:** `make vice-lander` now gives the frames drawn, the
    steps a second and the cycles of a step and a draw (CIA 2's timers,
    `lnd_cyc` in `lnd_c64.s`), and the rates without the check's own
    cycles (its autopilot and sums, about 5,600 a step).  At the start
    the check drew 5.2 Hz with 14.8 steps a second (of the game's 35);
    now 15.0 Hz and 29.4, without its own cycles 18.0 Hz and 35 steps
    (a step 16,000 cycles, a draw 19,400; 22,600 and 28,100 when the
    timers came, after the first changes below).
  - **The frame:** `draw` waits for the last frame's blank only before
    it writes the back buffer (it waited after it: the steps now run
    meanwhile); `ld_copy` column by column, unrolled (10,400 cycles a
    view, was 13,900; 17,900 with the wrap); `main_lander.c` with
    static locals; the sprites' arguments static.
  - **The steps:** `lnd_at` (`&lnd_obj_pool[i]` from a table, without
    cc65's multiply by 34); the boxes in bytes (`bm_near`, `bm_set`,
    `bm_meets`: values in -64..63, which `test_lander` checks, so two
    boxes meet only within 127); `node_scan` (the nodes in the lander's
    window of cells first); `obj_step` (an element's velocity step and
    move); `rand_mod` (`TFB_Random () % d` without cc65's 32-bit
    division); `lnd_rel_x` in assembler; the helpers' element static;
    the lander's 16 velocities made as it lands; the shots' walk ends
    at the first element neither a shot nor the explosion (the host
    checks that order every step).
  - **`make lndcheck`** (in `make test`) runs `lnd_c64.s`'s routines in
    `tools/m6502.py` against what they are to do: `ld_copy` on 1,815
    views, `lnd_rel_x` on 134,552 values, the boxes, `node_scan`,
    `obj_step`, `rand_mod` on 103,296 remainders, `lnd_at`.
  - **Memory:** the colour cells' buffers and the new tables in LOWBSS
    ($0200-$057F); LANDER has 1,497 bytes free.
  - **Second round** (2026-12-30; exact the same way, and `test_lander
    -v`'s 23,425 step checksums unchanged): the check now draws 21.3 Hz
    (was 15.0); without its own cycles **26.2 Hz** (was 18.0), so the
    game's lander draws at 25 Hz, a frame every other one.  A draw
    12,100 cycles (was 19,400), a step 8,500 of the game's (was 10,500).
    A profile (`viceprof.py`) showed where:
    - `sprites` in assembler (`lnd_c64.s`): the elements' frames,
      colours, anchors and places, the same skip turn when over seven;
      2,400 cycles a draw on average, was about 9,100.
    - `ld_copy`'s addresses: the stores' high bytes flipped between the
      buffers ($C0.. and $C4..) instead of worked out every view, the
      sources' set unrolled when the whole view is on the map (9,400
      cycles a view, was 10,400).
    - `lc_scan`: `lander_collide`'s walk of the elements (kind, gone,
      `bm_near`, `obj_box`'s box, `bm_meets`), only the rare meetings
      left to C.
    - `mm_rows`: `masks_meet`'s rows in bytes (a window of five bytes,
      then 0-7 bit shifts) instead of 32-bit shifts per row.
    - The elements' and the lava's x wrap by subtraction instead of
      cc65's `% LND_W` division.
    - `lndcheck` tests the new routines too: `sprites` on 6,000 cases,
      `lc_scan` on 4,000 element lists, `mm_rows` on 46,248 places (a
      changed constant gives tens to thousands of differences).
    - Memory: LANDER 3,583 bytes free (108 bytes used).
  - **Third round** (2026-12-31; the simulation untouched: `make
    vice-lander` and `vice-lander-all` the host's): the two screen
    buffers each got the view copied (`ld_copy`, about 9,400 cycles)
    after the view crossed a character, the second one with the view
    already on the screen: `vice-lander` counted 423 copies in 808
    draws, 188 of them such.  Now, when the back buffer's view is old
    and the shown one has the new view, the shown buffer stays (no copy,
    no swap): the sprites go into the back buffer and the raster
    interrupt copies their 8 pointers to the shown one at the blank
    (`ld_ptrs`), with the scroll and the sprites' registers as always.
    Not when lava spots (characters drawn each frame) are on either.
    The check: 240 copies in 930 draws, 691 with the shown buffer kept;
    a draw 8,326 cycles (was 12,197); 25.4 Hz with the check's own
    cycles (was 21.5), **31.4 Hz** without them (was 26.4), the steps
    falling behind 75 times (127).  LANDER 5,419 bytes free.
  - **Left:** `build_object_list` (about 5,000 cycles a step: the
    elements' steps, animation, lightning) and `shot_collide`, if the
    steps should go faster still; the raster interrupt's split (about
    20 lines a frame waited, its bad-line trick) and, in the game, the
    music's tick.
- **ORBIT's turning planet** (2026-12-26; a new picture, so not exact
  to UQM, but the C64 is the host's model):
  - **What it is:** a 35 x 33 sphere of fat pixels (70 x 66 screen
    pixels) beside the report, of six multicolour sprites (3 x 2,
    twice as tall) in VIC bank 3. Its map is the lander's surface at
    half size: the same generator and random numbers (`topo_half`,
    `TOPO_HALF`), every other row and column (121 x 38), each cell's
    level in the world's three colours (the lander's `lnd_terrain`, by
    its temperature band). It turns one column in 5 frames (10 a
    second); the sun's side is lit, with a 2 x 2 dithered terminator
    and a trace of the dark side.
  - **How:** two overlays loaded in turn into the bitmap's RAM ($E300,
    the screen off meanwhile). `orbtopo` makes the half map and keeps
    the 28 half rows the sphere shows, packed 2 bits a cell. `orbsph`
    unpacks them, lights each sprite byte's pixels (`orbsphr_c64.s`:
    the light's terms as byte tables, the shade by thresholds) and
    keeps a record per byte not all dark (236 at most): its four map
    columns, a mask and its place. Its turn code (`orbrend_c64.s`, at
    `ORB_REND` under the I/O) redraws a half of the back buffer a frame
    from the records (about 9,000 cycles each), then flips the sprite
    pointers; `orb_tick` runs it from the report's and the scans' waits.
  - **The half map's speed-ups:** the faults stepped two rows at a time
    (`topo_faults_double`), the crater rows the half map leaves out not
    drawn (`topo_cr_skip`), a crater radius's walk done once
    (`walked`), the rows packed in assembler (`orb_pack`). Since
    2026-12-31: the row's sum two cells a turn, the odd cell's only
    added (`topo_compact` keeps the even cells, and a crater changes a
    cell alone), biased as LANDER's (T = sum + 128, in range when its
    high byte is 0); `TFB_Random` fused (`RAND_FUSED`, as LANDER's).
    `orb_topo` 5.25M → 4.86M cycles; ORBIT's entry on the trip disk
    15.21 → 14.83 s (it was 17.26 s before the 1581's directory cache
    was filled at once, §4). The overlay's BSS ends at $FF6A (143 bytes
    to $FFF9).
  - **The craters' sizes and places (2027-01-01, exact):** each
    crater's `% (W - cw)`, `% (H - cw)` and `crater_size`'s `% 18`,
    `% 9` were cc65's 16-bit division (`tosumoda0`, a few hundred
    cycles each); now `topo_mod8` (`topo_c64.s`) subtracts, v / d being
    small (at most 1, 6, 14 and 28 times). The trip disk's world (230
    faults, about 200 craters): the craters' set-up 635k → 420k
    cycles, `orb_topo` 4.73M → 4.52M. LANDER's map runs the same code
    (its check world, type 16, fewer craters: 7.66 s). `make
    vice-orbit` and `vice-lander-all` (50 worlds) match the host. The
    overlay's BSS ends at $FF7D.
  - **The craters in assembler, the rows after the last kept
    (2027-01-01, exact):** `topo_c64.s` `topo_craters_init` makes the
    craters' sizes, places and first-row list (LANDER's map and the half
    map alike; a radius not walked before goes to the C's `topo_walk`),
    which replaces `topo_mod8`; the trip world's craters 420k → 245k
    cycles (most of the rest is `crater_walk`, in C, once a radius).
    The half map stops after the last half row the sphere shows
    (`sph_hrow`'s last, 35: the map's row 70; `topo_h`): a row's work
    changes no row before it, and the seed is put back after. `orb_topo`
    4.52M → 4.18M cycles; LANDER's check world (type 16, fewer craters)
    7.66 → 7.55 s. Both overlays are smaller (`orbtopo` 6,503 bytes,
    21 blocks; `lndtopo` 6,379, 14 blocks). `make vice-orbit` (the host
    makes all 75 rows) and `vice-lander-all` match.
  - **Tried, not kept: LANDER's sorted fault groups in the half map,
    in ORBIT's free main RAM** (the groups' loops, 1,606 bytes, a
    second part of `orbtopo` at $A940, above `orbit_t`'s BSS). Exact,
    and the faults' rows went 58k → 48.5k cycles each, but sorting the
    faults (swaps of 10 fields) took about 135k and `orbtopo` grew 3
    blocks (about 150k cycles more to load): 0.07 s in all. It would pay
    with the 8 loops made at the start from one (the file no bigger) and
    an out-of-place sort (the faults' 2.5 KB in main RAM, with `orbit_t`
    taking its events as `gevo` too): next.
  - **The fault groups made at the start, in ORBIT's main RAM
    (2027-01-01, exact):** `topo_c64.s` `hsort` (the half map only)
    counts each chunk's faults in LANDER's 8 groups (the lines' ways,
    the depth's sign), copies them in that order to ORBIT's main RAM
    (`ORB_FLT` $9D00, a field at a time through their places, kept for
    a moment where the packed rows go), and makes a loop for each group
    that has faults, a page each, where the faults were: one template in
    the file, its chunk's field pages added and its group's opcodes
    turned (clc/sec, bcc/bcs, inc/dec: eor $20; adc/sbc: eor $80). A row
    runs the pieces and patches nothing. The sums (`ORB_ACC`) and the
    row (`orb_row`) are constants in the half map's code now (no
    patching at the start), which keeps `orbtopo` at 21 blocks (5,256
    packed bytes); its variables for this are at $9B00-$9CFF
    (`orbovl.cfg` TOPOHI, with `topo_act`). `orbit_t` leaves the rare
    events out (it moves no clock) to end its BSS at $9AC4. The trip
    world: the faults' rows 58.4k → 48.3k cycles, their set-up and sort
    494k → 597k; `orb_topo` 4.18M → 3.92M cycles (0.26 s an orbit).
    `make vice-orbit` and `vice-lander-all` match the host.
  - **Where the time goes now** (the trip disk, back from the lander,
    14.9 s to the report): the switch 5.3 s, the system's generator
    1.1 s, the set-up 0.6 s, `orbtopo`'s load 1.1 s, the half map
    4.5 s (the faults' rows 48%, their set-up 5%, the craters' rows 14%,
    the dither 11%), `orbsph`'s load and the sphere 1.5 s. The half map
    made before the landing is lost with LANDER's RAM (about 1 KB of
    packed rows, but no room survives LANDER, the switch's load and
    the generators at $C400).
  - **Time:** from `orbtopo`'s start to the report 7.3M cycles (13.4M
    at first); with `orbtopo`'s load about 10 s on entering an orbit.
    Of it the 1581's sectors (about 50,000 cycles each) take about
    3.7M, the faults about 2.3M. **Open:** the loader's drive side
    (§ the loader notes), fewer half rows' faults.
  - **Entry speed (2026-12-30), all exact:** the trip disk's Moon, from
    SOLARSYS's switch to the report, 18.0 s to 16.35 s:

    | Part | Before | After |
    |---|---|---|
    | The switch (ORBIT's file) | 5.85 s (93 blocks) | 5.51 s (85) |
    | `sys_enter_orbit` (the scan's nodes) | 1.59M | 0.34M |
    | `orbtopo`'s load | 1.63M (27 blocks) | 1.79M (21, packed) |
    | The half map (`orb_topo`) | 5.12M | 5.12M |
    | `orbsph`'s load | 1.43M (15 blocks) | 1.12M (10, packed) |

    - **The scan's nodes in one pass:** UQM makes node n by running
      the generator again up to n (n² random numbers for a scan of
      n). `sysgen64.c`'s shared generators (`CalcMineralDeposits`,
      `CalcLifeForms`, `GenerateRandomNodes`) report each node as
      they make it (`sys_node_hook`); `side64.c` keeps them (32 at
      most) and falls back to UQM's way when a generator reports
      none or out of order (the VUX's own loops).
    - **ORBIT's `TFB_Random` without the division** (`RAND_FAST`,
      `RAND_SHIFT`: no table; `orbtopo` keeps its table version).
    - **The overlays packed** (`tools/toppack.py --stub`): each file
      ends at $FE00 with the unpacker (`topunp_c64.s`, linked with
      ORBIT's labels: `orbunp.cfg`) after it; `planet_build` calls
      $FE00 after each load. Fewer sectors, the unpacking about 37
      cycles a byte: `orbsph` gains, `orbtopo` loses a little, the
      disk gains 10 blocks.
    - **The clock and the events a file** (`gevo`, 14 blocks,
      `game/orbclk64.c`, at $E300 as the overlays): ORBIT's
      `MoveGameClockDays` turns the screen off, loads and runs it.
      Checked on the C64 against the old ORBIT: 15, 400 and 4000 days
      moved over the monitor give the same game state.
    - **Left:** the switch (5.5 s, the 1581's sectors), the half map's
      faults and craters (about 2.9M of `orb_topo`'s 5.1M; `orbtopo`
      had 78 bytes free for faster code). (2026-12-31: the sum and the
      random numbers faster, above; LANDER's sorted fault groups would
      need about 1 KB more than the overlay's 143 bytes.)
  - **Checks:** `make orbcheck` builds every world's planet (3,802)
    through the overlays' C and the model of the turn code
    (`tools/orbcheck/orbmodel.c`) and prints one CRC; `make vice-orbit`
    now also builds the first world of each type among the check's
    first ten (a gas giant and a shielded world among them) on the C64
    and compares the sprites' CRC after the first picture and after 37
    columns, and the records, with `test_orbit`'s: 64 marks, the C64
    is the host. `topocheck -2`'s half maps differ from the full
    map's every other cell in 21 of 3,802 worlds (43 cells).
  - **Memory:** ORBIT 979 bytes free (the trip 1,441, the check 359);
    the overlays' variables are not in their files (their head clears
    them); the lander's overlay is byte for byte as before.
- **Battles: drawings left out when behind** (2026-12-26; the user
  chose this with exact work on the simulation): a battle step that
  ends behind its 2-frame schedule skips its drawing and flip
  (`game64.c` `draw_skip`), never two in a row, so the game keeps its
  speed in heavy fights; far behind (a ship loaded) the schedule starts
  over. Not in the render check, whose hashes need every step drawn.
  The benchmarks now print how many drawings were left out: SuperMelee's
  24.5 → 25.3 Hz (42 of 500 left out), the race ones 17.3 → 19.3 and
  18.1 → 20.1 Hz (about 31 % left out); the simulations are the host's.
  The Androsynth mirror match still needs 278 x 256 cycles a step (153 is
  25 Hz): render 82, weapons 41, moving 33, input and AI 31, collisions
  27. battlec has 104 bytes free (250 before); `tools/raceprof.sh`
  builds again (text code).
- **Battles: exact work on the simulation** (2026-12-26): VICE's
  profiler between two battle frames (a mirror match, frames 200 to 400)
  found the time spread thin, no one part above a quarter. Moved to
  assembler, the C staying the host's reference: `b64_rand` (the
  xorshift: cc65's shifts made it ~450 cycles), `b64_enemy` (~450
  cycles of C stack work for four lines) and the benchmarks' checksum
  (`perf_c64.s`; their trace took it every 16 steps). `B64_XS (s)` and
  `B64_SD (s)` take `g_battle.xs[s]` / `sd[s]` without cc65's runtime
  multiply (the race code's hooks used it at every step). The element
  loop (`move_c64.s`) is shorter on its moving path, the collision scan
  (`coll_c64.s`) has an end mark in `c_x` instead of a count test. The
  Androsynth mirror match: 225 → 203 × 256 cycles a step (2.84 frames a
  step, was 3.10), type 12's 157 → 145; the race benchmarks 20.1 → 20.9
  and 21.2 → 21.6 Hz (the drawings left out take most of a gain);
  SuperMelee's 25.3 Hz. All checks are the host's (vice-race, vice-bench,
  vice-rchk 47AA, vice-camp). battlec has 306 bytes free. What is left
  is spread over drawing, weapons, moving, AI and collisions, each a few
  per cent: more exact gains are small.
- **Checks added (stage 2):** `make syscheck` flies each system's groups
  600 frames with the flagship at rest in the outer view, then 600 in
  planet 0's view (a new display list, as UQM makes it), with UQM's
  real `ipdisp.c` and `velocity.c` on a small display list (`process.c`'s
  `PreProcess` and `PostProcessQueue`, no collisions): the queue, the
  elements' order, shown and solid flags every 100 frames are UQM's in
  all 502 systems, 20 states × 2. `make vice-solarsys` meets groups (39
  meetings and 22 group stops in its flights) and draws them: the C64
  is the host on all 271 marks.
- **The scans (ORBIT):**
  - `side64.c` is `scan.c`'s `GeneratePlanetSide` (with
    `generateBioNode`'s placing): at each `LoadPlanet` (now a function:
    `sys_load_planet`, with the hook `sys_side_hook`) the nodes in UQM's
    display list order, biological, energy, then minerals, each from its
    last node down, the ones taken left out; a moving creature
    (`PLAN_LIFE_MOVING`, from `lander.c`'s `CreatureData`) at a random
    place, and every creature takes one more random number (its frame),
    as UQM's, so the game's random numbers go on the same.
  - Under the report a menu (Mineral, Energy, Bio, Leave; the joystick
    and fire or RETURN), and the map under it: UQM's own 242 × 75, the
    SIS window's width, so the nodes are at UQM's very pixels. A scan
    sweeps it line by line (one frame each, 1.5 s; fire shows it whole)
    and each node comes as the line passes: deposits as squares by their
    size in their element category's colour (`plan_elem_cat`, from
    `element_array`), energy and life as pluses. A shielded world: no
    scan.
  - **Not yet (then):** the planet's surface on the map (the topography,
    `GeneratePlanetSurface`, uses `double`: §7.7's integer version comes
    with the lander, Phase 7, which needs it too), the rotating sphere,
    the auto scan, the lander's dispatch. (The surface, the sphere and
    the lander came later: Phase 7 and the frame-rate work.)
  - **Memory:** ORBIT moved its masks and planet data under the I/O as
    SOLARSYS (`IP64_MASK_IO`, `PLAN64_IO`, `IO_STAGE`): 6,089 bytes free,
    3,372 with the scans (the check 1,2xx, the trip 3,5xx).
  - **Checks:** `make syscheck` runs both sides with `-p`: the nodes of
    every orbit (how many times `LoadPlanet` built them, the list, the
    random seed after) are UQM's in all 20 states × 2, the taken nodes
    fuzzed; up to 56 nodes on one world (96 kept). `sysuqm` runs UQM's
    generators, masks, `TFB_Random` and `CreatureData`; `scan.c`'s loop
    itself is transcribed (it needs the display list, the graphics and
    the menus). `make vice-orbit` adds each world's three scan screens
    and its node list to the marks.
- **Not done:** the encounters (a stub); a speed-up of the redraws.

**Phase 4 status (2026-12-23, done, branch `uqm64-phase0`; the exit
criteria met: battles from hyperspace and from systems, crews carried
over, `test_fuzz` covers the flagship's builds):**

- **Done:**
  - **Two BATTLE programs** from one source: `battle` (SuperMelee's,
    MELEE64's disk) and `battlec` (`-DUQM_CAMP`, UQM64's disk: SuperMelee's
    battles and the campaign's). The campaign's parts of `battle64.c`
    (running away, the crews carried in and out, endless fleets, the
    pick) are `B64_CAMPAIGN`: in the host's builds and in `battlec` only.
    MELEE64's disk had no room for them (0 blocks free).
  - **The hand-over** (`res_battle`, `g_res.u.camp`, `RES_BATTLE_CAMP`):
    the enemy's ships (race, crew, captain's name; up to 14), endless or
    not, the program to go back to, running away allowed (UQM
    `RunAwayAllowed`: the starbase and no bomb). Back: the end (won,
    lost, not decided), the crews left, the ships destroyed.
    `campcall64.c` sends it (HYPER, SOLARSYS) and takes it back
    (`camp_back`, the Thraddash body count).
  - **Hyperspace:** an encounter (not at Arilou space's side) clones the
    group's ships as `RaceCommunication` does (`campadd64.c`, the
    captains' names as `NameCaptain`), and the survivors go back to the
    group (`hy_encounter_done`: the group reforms; not fought: once).
  - **Systems:** meeting an IP group (`SE_MEET`) takes the group's ships
    (`grp_get`, `GetGroupInfo`'s group branch, now resident) and the
    flagship's place (`ss_keep`); on re-entry the survivors (or all,
    for an endless fleet) go back into the group (`camp_to_npcs`) before
    `reinitNpcs`. ORBIT's battles come from conversations: Phase 5.
  - **The campaign overlay** (`game/campovl64.c`, the file "camp" in
    race slot 0, 2,228 of 3,008 bytes): the encounter screen (the enemy's
    ships and crews, "Attack / Converse": a stand-in for COMM's
    `InitEncounter`), the fleets' set-up and the end (`UninitEncounter`,
    `tactrans.c`). Resident in `battlec` (`camp64.c`): the pick screen
    (`pickship.c`: the ships left with their crews; the computer side
    keeps its order) and the run (`camp_run`).
  - **The flagship** (`game/races/flagship.c`, `sis_ship.c`; ship 25,
    overlay `r25`, sprites `s25`, picture `p25`, sound `d25`): its stats
    from the modules (crew pods, thrusters and jets, dynamos and the
    furnace, the guns by slot, the tracking system, point defense), crew
    up to 42 in play and the rest in reserve (it refills the losses, as
    UQM's `CrewEnlisted`).
  - **Fleets:** 14 ships a side (`b64_fleet_type`, outside `g_battle`);
    endless fleets (UQM `FleetIsInfinite`, only the planets' fleets);
    each ship enters with its carried crew.
  - **Running away** (RUN/STOP, if allowed): UQM's `DoRunAway` (the
    ship stops, takes no orders, warps out after 131 frames with its
    crew); the flagship leaving costs 5 units of fuel.
  - **The end:** on a win every enemy ship counts as destroyed and pays
    `RACE_SHIP_COST >> 3` each (the salvage, in RU); the escorts keep
    their crews, the lost ones leave the list; the flagship's crew goes
    back to `CrewEnlisted`. The flagship destroyed: for now a new game
    (the game over comes with §7.15).
  - The SuperMelee checksums did not change (bench `8168`, render
    `47AA`): the new code runs only in campaign battles.
- **Checks:**
  - `test_fuzz`: every third battle a campaign one, the flagship with a
    random build, random crews, endless enemies, running away (2,000
    battles, 666 with the flagship): the invariants hold.
  - `test_camp`: the overlay's set-up and end on the host (400 battles,
    each twice: the same result): escorts, the flagship's crew, the
    salvage, the destroyed count, the fuel.
  - `make vice-camp` (`tools/vicecamp.py`): on UQM64's disk, a battle
    from SOLARSYS's flight with no player (`RBF_AUTO`: the CPU on both
    sides) and back: with escorts, and the flagship alone (r25 from the
    disk). `--strong` checks the loss's route.
- **Found by the checks:**
  - `b64_ship` shrank (its fleet array moved out), and four 6502 routines
    had its old size as a literal (`#30`: the second ship's offset), out
    of `chkasm`'s sight: SuperMelee's C64 checksum differed (`vice-bench`).
    They now name `SHIP_SIZE`, and `chkasm` also reads
    `game/races/*.s` (247 constants).
  - The race render-check builds (`vice-race-rchk`) had overflowed by
    49 bytes before this phase (248 after it): the trace
    (`g_bench_trace`) is now 104 entries (the races' battles are 1,600
    and 1,488 steps) in HIBSS.
  - The C64 check of the battle used one connection to VICE's monitor
    for the whole run: a connection closed before VICE took it stays in
    its queue, and after a few the port takes no more.
- **Memory:** `battlec` 372 bytes free below RES_BASE, `battle` 2,100,
  HYPER 311, SOLARSYS 19 (the trip build 306). SOLARSYS's room came from
  its `ENTRY` code, `SSRAM` (the systems' BSS) and `LOWBSS`.
- **Not done:** the red alert (the encounter's music and flash, with
  COMM's encounter screen); the IP planet in the arena
  (`BATTLE_PLANET`); the Sa-Matra (Phase 9).
- **The captains' names (2027-01-02, the user: cheap extras):** in the
  status, under the ship's race, as UQM's `shipstat.c`. Each race's
  names (UQM's `race_strings` from `NAME_OFFSET`, 16 to 18 with
  Fwiffo, Tanaka and Katana) ride at the front of its `S<nn>` file
  (`tools/mkreloc.py`: 8 characters each, upper case; the Orz's
  "*Frumple*" without its stars). `r64_load_ship` keeps them for the
  race slot (`g_capt`, 288 bytes), and `camp_captain` picks the name:
  the enemy's from `g_res.u.camp.name`, an escort's from `ESC_NAME`,
  the flagship's the commander's. `camp_pick` has the status drawn
  anew for each ship, since two ships of one race differ only in
  their captains. MELEE64's battles show none.

**Phase 5 status (2026-12-24, done, branch `uqm64-phase0`; the exit
criteria met: every script passes `commwalk`, every race talks in VICE
as on the host, and encounters lead to dialogue, then battle):**

- **Done:**
  - **The scripts:** all 27 of UQM's `comm/*/*c.c`, copied from `uqm/`
    and lightly edited by `tools/mkcommsrc.sh` (`commsrc/`, not in
    git), compiled unchanged otherwise against the shim
    `game/commshim/comm64.h` (UQM's names: `NPCPhrase`, `Response`,
    `construct_response`, `GET/SET_GAME_STATE`, `NPCNumber`,
    `AddEscortShips`, ...). The runtime shared by the C64 and the host
    is `game/commglue64.c` (~3.2 KB on the C64).
  - **`tools/mkcomm.py`:** each script compiled by cc65 and linked as an
    overlay (`commovl.cfg`, the slot $7400–$B1DF) against COMM's
    symbols, with its phrase index and the player's text, packed in
    place: the files `c00`–`c26` (97 KB packed in all).
  - **`tools/mktext.py`:** the alien's text in banks of up to 7,680
    bytes (`t<script><bank>`, 81 files), mapped to PETSCII and packed
    (503 KB → 258 KB).
  - **The COMM program** (`game/main_comm.c`): the screen (§7.9), the
    encounter screen ("You have encountered:" with the fleet, Converse
    or Attack: UQM's `InitEncounter`), and `InitCommunication`'s logic
    (the race's script, `BATTLE_SEGUE`, the battle or not). It covers
    `RaceCommunication` (the ships that came with the hand-over, the
    Chmmr, the Slylandro in a system) and the starbase's visit
    (`VisitStarBase`: the commander; the Ilwrath that answers the probe,
    with its battle and the return to COMM).
  - **The hand-over:** `camp_call (back, conversation)` from HYPER (its
    encounters, and the Arilou's world in QuasiSpace), SOLARSYS (an IP
    group met) and ORBIT (a world's conversation, and the starbase).
    COMM goes to BATTLE when there is a fight, and BATTLE back to the
    caller. ORBIT keeps its world and the system's groups over the
    conversation, then resumes the generator where it asked
    (`sys_orbit_again`, `g_uqm.comm_resume`). After the starbase it
    goes out into the system (`CleanupAfterStarBase`).
  - A new game starts with the starbase not yet available, as UQM's
    does (HYPER had made it available as a stand-in since Phase 2).
  - The game state gained the SIS's landers, elements, bio data and
    module costs the scripts read, and `g_uqm.comm`/`comm_step`/
    `comm_resume`. The captain's name has 5 bits. The group pool is
    now 832 bytes.
- **Checks:**
  - `make commwalk` (`tools/commwalk.c`): every script on the host,
    under the sanitizers, with fuzzed game state and random responses.
    It checks phrase ranges, response counts, constructed lengths and
    turn limits: 2,000 walks a script, 0 errors, 3,191 of 3,451
    phrases reached.
  - `make vice-comm` (`tools/vicecomm.py`): a test build of COMM
    (`COMM_AUTO`) plays every script from a new game, the responses
    picked by rule, three passes each. A CRC of everything said and
    offered matches the host's for all 27.
  - `make vice-camp`, two new routes. `--talk`: SOLARSYS → COMM (the
    Ilwrath talk, the responses by rule) → BATTLE → SOLARSYS. Its lines
    are read off COMM's screen. `--starbase`: Earth's orbit → ORBIT →
    COMM (Commander Hayes's first conversation) → ORBIT → SOLARSYS
    (outside the orbit, `START_ENCOUNTER` cleared). Both run with no
    player (`RBF_AUTO`, `RBF_TALK`).
  - `test_orbit` and `vice-orbit` now take every world's conversation
    the ORBIT → COMM → ORBIT way (the orbit loaded again, the ships
    handed back). 19 conversations are reached, and the checksums
    (`86dc`) did not change.
- **Portraits** (2026-12-26; C64FULLUQMPORT.md §7.9):
  - **The text packed tighter to make room:** `tools/mktext.py` now
    codes all the dialogue with byte pairs (194 pairs, trained on all
    scripts with `make commdict`: `data/commdict64.h`, in git; ESC
    $01 before the 20 rarest bytes) before packing. A bank holds up to
    4,096 bytes of tokens, unpacked under the I/O at $D000
    (`comm_unpack_io`); its file loads to end at $FF40, and never
    below $F180 (the portrait's black row ends there). A phrase is
    expanded when it is shown (`game/ctext_c64.s` `comm_phrase`, reading
    under the I/O) into $F180 (at most 3,520 bytes). The player's
    phrases are in the overlay as tokens, expanded in place as it
    loads (`comm_expand`). The banks went from 1,058 to 915 blocks
    (82 files), the overlays' text from 395 blocks to 371.
  - **The pictures:** `make portraits` builds `tools/mkportrait` (Go;
    `go.mod` points at the local mc64convert) and runs
    `tools/mkportraits.py`: 25 pictures, packed, as
    `data/portraits/v00`–`v26` (in git; the Yehat rebels have the
    Yehat's picture, the starbase the commander's), 62 KB in all;
    `portraits.png` is a sheet of them (with PIL).
  - **No new files on the disk:** a D81's directory holds 296 files and
    the game's disk had 280; the portraits would have made 305. Each
    portrait goes in its script's overlay file instead (`mkcomm.py`
    with a portraits directory): the portrait's packed data, then the
    overlay's, the portrait's start in the word before the overlay's.
    `load_script` unpacks the portrait to $E000 first, then the overlay
    in place over the file.
  - **The screen:** `portrait_show` sets the 32 x 13 cells out in the
    bitmap at $E000 (the screen colours at $C000, colour RAM), row 13
    black in both modes, and turns `comm_split` on: COMM's IRQ
    (`irq_c64.s`, `COMM_SPLIT`) makes the frame a multicolour bitmap
    at line 251 and text again at line 156. The window's rows are
    variables: the old layout for the lander's reports, the starbase's
    menus and the credits (a clear of row 0–12 turns the portrait off).
    `COMM_AUTO` (the check's build) has no portraits.
  - The fast loader stops the raster IRQ while it loads, so the screen
    would stay in one mode (half of it wrong): a text bank's load with
    a portrait up turns the display off for its time (about half a
    second).
  - **Disk:** the game's D81 has 17 blocks free, 280 files. COMM has
    355 bytes free below $7400.
  - **Checks:** `make vice-comm` (27 of 27 as the host, the new
    banks); `vice-camp` (all five routes; `--talk` reads the window
    under the portrait: COMM's `_comm_split` from `comm.lbl`; its shot
    `camp_comm.png` shows the Ilwrath), `vice-slice` and `make test`
    pass; MELEE64's `res.bin` and `drive.bin` are unchanged.
  - **Found:** `vice-camp --talk` failed now and then with "no
    conversation seen" (once before the portraits too): the state at
    $B680 is under the BASIC ROM, and when VICE's monitor stopped the
    C64 while the loader had the ROM in, the ROM's bytes (next 200,
    prev 177) read as a finished COMM. `vicecamp.py` now reads the
    state with `bank ram` (six of six since; it was about one in two).
- **Found by the checks:**
  - The Druuge's fuel loop never ended in the walker when the fuzzed
    fuel was over the capacity: the fuzz keeps within the modules.
  - `NPCNumber` overflowed its buffer (ASan); the Starbase's date check
    read index -1 with a month of 0.
  - `vicecamp.py` had `uqm_game`'s offsets as numbers, which moved: it
    now asks cc65 for them (`offsetof`). The `ovlc` rule left its
    directory older than its files, so the D81 was rebuilt every time.
  - ORBIT cleared its world (`in_orbit`) on loading and had not parked
    the groups: the way back from COMM would have gone to HYPER.
  - $D018's bit 0 reads back as 1 (COMM's $02 is $03).
  - The trip test met a Slylandro probe as soon as it was back in
    HYPER (UQM's 100% before the starbase), and switched to COMM.
- **Memory:** COMM 5,684 bytes free below $7400; HYPER 307, SOLARSYS 17,
  ORBIT 2,672, `battlec` 384 (`campovl64.c`'s encounter screen went to
  COMM).
- **Not done:** animations and the oscilloscope (left out, §7.9; the
  portraits: done 2026-12-26, below); the races' music; the conversation summary and replay; ORBIT's other encounters
  (the zap to hyperspace, the last battle); the starbase's menu
  (Phase 6: done).

**Phase 6 status (2026-12-24, done, branch `uqm64-phase0`; the exit
criterion met: `make vice-slice` plays new game → Sol → starbase →
outfit → hyperspace → another star → back on the game's disk):**

- **Done:**
  - **The starbase menu** (`DoStarBase`) in COMM, after the visit's
    conversations: Starbase Commander (the Starbase script), Outfit
    Starship, Shipyard, Depart StarBase (`STARBASE_VISITED` 0). It
    shows the RU. (Later UQM's picture with the menu on its left:
    §7.10.)
  - **Time passage** (`DoTimePassage`, 14 days, the screen dark for a
    moment) before the commander's talk about the Moon base or the
    bomb. **`InstallBombAtEarth`** (bomb state 2 with no starbase): the
    time passes, bomb state 3, back into the system.
  - **Outfit and shipyard**: the overlay `sb` and the rules in
    `game/sb64.c` (§7.10 as built). RUN/STOP goes back a step.
  - `game/sis64.c`: the SIS's counts and capacities, `DeltaSISGauges`,
    ship prices, captains' names, shared by COMM, the scripts, the
    walker and the overlay.
- **Checks:**
  - `test_starbase` (host): 2,000 random games, 300 random operations
    each (307,849 in all). After every operation it checks the
    invariants (slot rules, capacities, crew and fuel bounds, the
    hangar) and that RU plus the worth of what was bought stayed the
    same (except at UQM's own exceptions: the crew price step, an
    escort's first crew member). Two planted bugs (a refund one RU
    off; the crew pod check removed) were both caught.
  - `test_sbui` (host, under the sanitizers): the overlay's screens
    built for the host (`SB_HOST`), with scripted keys through outfit
    (a module bought and one sold, the drives, the landers, fuel
    refused when full) and shipyard (a ship bought, crewed, then
    dismissed until sold; the flagship's crew). It checks the game
    state and the screen.
  - `make vice-camp --outfit` (`tools/vicecamp.py`): Earth's orbit with
    the starbase allied → the menu → the overlay's check
    (`SB_RUN_AUTO`: a fixed flagship and 400 operations by a fixed
    generator) → Depart → SOLARSYS. The C64's CRC of the result
    matches `./test_starbase --auto 400` (`9b0a`). The screens were
    read off the C64 and shot.
  - **`make vice-slice`** (`tools/viceslice.py`, the exit criterion):
    `uqm64_slice.d81` is the game's disk with SOLARSYS flying by itself
    (`SS_TRIP TRIP_SLICE`) and ORBIT not waiting (`OR_TRIP`, COMM with
    no player). The route: a new game, into Sol, the starbase (its menu
    and the overlay's check, CRC matched), out of Sol, hyperspace by the
    autopilot to Sol's neighbour (1806, 1507), into its system and out,
    the autopilot back to Sol, into Sol. That takes 69 s with warp off
    from Sol to the neighbour, and the fuel goes 57.00 → 56.23 → 55.46.
    Hyperspace encounters are switched off for this run (the tool takes
    `HYPERSPACE_ENCOUNTER_EVENT` out of the queue): the battles belong
    to `vice-camp`.
- **Found by the checks:**
  - A new game's Earthling cruiser filled the first hangar place
    (`test_sbui`'s first script assumed an empty hangar).
  - With the slice's encounters left on, the flagship met Slylandro
    probes just outside Sol. With the CPU playing both sides it won
    one battle and lost the next, and losing starts a new game.
  - Any thrust in a system turns the autopilot off (`ss64.c`, as in
    UQM): the pilot sets it only on the way out. The flagship turns
    while it flies, so its facing never exactly met the outward
    direction; anything within 3 of 16 steps now counts.
  - The COMM_AUTO build (`vice-comm`) has no `auto_play`: the menu is
    left out of it.
- **Memory:** COMM 4,688 bytes free below $7400 (the menu and the
  overlay loader: 996 bytes); the overlay uses 8,995 of the slot's
  15,840. HYPER 307, SOLARSYS 17, ORBIT 2,672, `battlec` 384, as
  before; the slice's SOLARSYS has 71 bytes free. The game's D81 has
  262 files, 459 blocks free.
- **Not done:** listed under §7.10 as built.

**Phase 7 status (2026-12-24, done, branch `uqm64-phase0`; the exit
criterion met: a landing on every world type plays on the host and, the
same step by step, on the C64; collecting, stunning and the hazards
included):**

- **Done:**
  - **The LANDER program** (`game/main_lander.c`) and ORBIT's Land
    (§7.8 as built). A landing goes ORBIT → LANDER → ORBIT. The cargo
    goes into `g_uqm.elements` and `bio_mass`, which the starbase
    script's `SellMinerals` reads through the comm shim (not yet played
    through from a landing to a sale).
  - **The rules** (`game/lander64.c`), **the surface's generator**
    (`game/topo64.c`, `game/topo_c64.s`, the overlay `lndtopo`) and
    **the screen** (`game/lnddraw64.c`, `game/lnd_c64.s`, the sprite
    files `lndsp1` and `lndspr` made by `tools/mklander.py`).
  - `game/lndauto64.c`: a player for the checks. It steers to the
    nearest node it can take, shoots the creatures on its way, and
    leaves when the hold is full, nothing is left or the crew is low.
- **Checks:**
  - `test_lander` (host): a landing on the first world of each of the
    50 types that can be landed on, played by `lndauto64.c`. Every step
    checks the crew, the hold, the bio, the element pool and the nodes
    (each taken once, its cargo counted once), and the end checks the
    cargo in the bays. 0 failures.
  - `make topo-check` (`tools/topocheck`): the generator against UQM's
    own `gentopo.c` built on the host, on 3,269 worlds of the 50 types.
    34 worlds differ in 1,100 cells, by 22 at most, all where UQM's
    value is beyond ±96 (§10). The craters' spans need 1,982 bytes at
    most (2,048 kept).
  - **`make vice-lander`** (`tools/vicelander.py`): the check build
    (`lander_t`, `LND_RCHK`) lands on a world handed over by
    `test_lander -o` and plays it with the same player. The steps, the
    map's sum, the crew, the minerals, the bio, the final checksum and
    every 32nd step's checksum must equal the host's.
    **`make vice-lander-all`** (`tools/vicelandall.sh`) does this for
    the first world of each of the 50 types, about 10 s a world with
    warp: all 50 match. Among them, a cratered world (type 16): 1,049
    steps, the hold full with 50 of minerals and 42 bio, the crew down
    to 10. Another world has lava spots, quakes and lightning
    (type 42): 736 steps, the crew down to 3.
  - `make vice-rand`: the C64's `TFB_Random`, both builds (the
    division and `RAND_FAST`), CRC 046e as the host's, with seeds at
    the quirk's edge added.
  - `make vice-trip`: HYPER → SOLARSYS → ORBIT → LANDER → ORBIT →
    SOLARSYS → HYPER (LANDER's trip build plays 20 seconds); the
    switches take 7–12 s. `make vice-slice` passes as before, and so
    do `make test` and `make chkasm` (257 constants).
- **Speed:** the map took 95.6 s in C. The rows' work in assembler
  (the faults, the craters, the dither, the validation, the characters)
  and a fast `TFB_Random` brought it to 19.8 s. With the faults in
  page-aligned fields, 8-bit line steps and the faults made in
  assembler too, it is 9.9 s (a cratered world) to 10.6 s (500
  faults). A landing still
  waits about 25 s in all: the switch 7 s, the overlay 2.4 s, the map
  about 10 s, the two sprite files 4.8 s. Each file costs about 2.4 s
  whatever its size, in the 1581's open and seek; that is the loader
  work of Phase 10.
- **Found by the checks:**
  - The C64 hung on the first frame: it waited for a buffer flip before
    the raster interrupt was on.
  - The hand-over's magic was written as cc65 character constants,
    which are PETSCII.
  - Collisions differed from the host's: the masks were read from
    sprite frames under the I/O, with the I/O in.
  - The map's sum was taken after the nodes had changed the map.
  - The trip met an encounter in HYPER after the landing; the check
    now waits for HYPER's own entry in the switch log.
  - The Moon was greenish and the lander invisible on it: the colour
    fit now works in YUV, keeps the levels in order of brightness, and
    the lander is white.
  - Grey dots and a row of the VIC's idle byte under the playfield: the
    split sets the colours black once, in the border of the
    playfield's last line.
- **Memory:** LANDER 2,712 bytes free below $B200 (the check build
  1,398); `lndtopo` 4,755 of its 5,882; ORBIT 504 (Land and the spot's
  cross cost 2,168), its check build 375. HYPER, SOLARSYS, COMM and
  `battlec` are as before.
- **Not done:** listed under §7.8 as built.

**Phase 8 status (2026-12-24, done, branch `uqm64-phase0`; the exit
criterion met: `test_save` passes, and every device works in its story
situation, in `test_ship` and, for the Portal Spawner, on the C64):**

- **Done:**
  - The rules of the devices and the roster (`game/ship64.c`), the
    menu's screens, the title and the game over (`game/menuovl64.c`,
    COMM's overlay `mn`), the saved games (`game/save64.c`,
    `game/dsave_c64.s`) — §7.2, §7.12, §7.14, §7.15 as built.
  - COMM's main dispatches the title (no game), the game over (the
    crew `~0`), the ship's menu (`COMM_MENU`) and the starbase's new
    "Save or Load Game". BATTLE sends a lost battle to COMM's game over.
  - The game disk boots COMM; the checks that start a new game at once
    use `uqm64_v.d81`, which boots HYPER.
  - The `sb` overlay's screen helpers moved to `game/ovlui64.c`, which
    both overlays link: `sb` alone is 9,021 bytes as before.
  - `stars64.c` sets `g_uqm.star_index`: it was set only by the tools
    and tests, so `gameev64.c`'s "at the star" checks were never true in
    the game. The devices need it too.
- **Checks:**
  - `test_save`: 1000 fuzzed and 40 real games round-trip; a bit
    flipped, a wrong magic, version or program are refused; 132 field
    offsets and sizes equal cc65's (`svoff.s`).
  - `test_ship`: 33 checks of the devices in their story situations
    (the portal with and without fuel, in quasispace, in a system; the
    Sun Device at the Chmmr's planet, at another planet, at a moon,
    out of orbit; the casters in hyperspace, at the Chmmr, at the
    unleashed Chmmr, at the Ilwrath's home, near an Ilwrath ship, at
    Sol; the Talking Pet alone, with a ship near, at the Sa-Matra; the
    Spathi first; the Ultron's pieces; the bomb; the devices that do
    nothing) and of the roster's limits.
  - `test_sbui` plays the menu by script: the portal, the Sun Device in
    hyperspace, the Talking Pet, the cargo's value, the roster, a save
    and its load (the same bytes), a damaged save refused, the
    starbase's save, the title (new and loaded), the bomb's game over,
    quit.
  - **`make vice-save`** (`tools/vicesave.py`): the game's D81 with a
    saved game (`test_save -w hyper`). From the title, Load Game: the
    game in memory at the switch to HYPER is the file's, byte for
    byte. In HYPER, M; Save Game to slot 1: the menu leaves the game
    unchanged, the fast loader stays on after the KERNAL's writes and
    HYPER loads with it, and `uqmsave.1` read back from the image is
    the game (`test_save --check`). M again, the Portal Spawner: 1000
    fuel less, and HYPER flies into QuasiSpace. 16 s with warp.
  - `make test`, `make evcheck`, `vice-slice`, `vice-trip`,
    `vice-camp`, `vice-lander` and `vice-rand` pass as before.
- **Disk:** the game's D81 has 296 blocks and 29 directory entries
  free; the six saves and the list take 61 blocks and 7 entries. The
  slides (Phase 9) need the second image.
- **Not yet:** the ship's name and the captain's (the title's new game
  starts at once, as UQM's: the names came on 2026-12-27, in the ship's
  menu's Settings, §7.14); the intro and ending slides (Phase 9);
  SuperMelee from the
  title (the MELEE program is on MELEE64's disk; it came on 2026-12-27,
  from the story disk, §7.1); the save disk apart
  from the game's; a VICE run of the menu from SOLARSYS and ORBIT (the
  same calls as their conversations, which `vice-trip` and `vice-camp`
  check).

**Phase 9 status (2026-12-24, done, branch `uqm64-phase0`; the exit
criterion met as a chain of checks, each from a saved game or the
title: a new game to its intro and hyperspace, the story's steps on the
host, the last battle won on the C64 and on to the end's title):**

- **Done:**
  - **The lander's story pickups** (`game/lander64.c`, UQM's
    `pickupEnergy` and the life hooks of every special world): the
    energy nodes are picked up once each, with their game states, the
    devices and artifacts, the crew lost (the Spathi's and the Vux's
    creatures, Sol's ruins) and the take-off they force. The nodes
    taken on earlier landings are handed to LANDER. Fwiffo's Eluder
    after Pluto's discovery: ORBIT builds his ship (1 crew), the
    Spathi's conversation, then the orbit again.
  - **Discovery reports:** LANDER queues them (`g_res.u.lrep`), COMM
    shows them in its window, paged ("Lander Report"), and hands the
    report's state back to ORBIT; the Chmmr starbase's report on
    entering orbit goes the same way. The texts are UQM's
    `lander/energy/*.txt`, packed by `tools/mklrep.py` into 3 bank
    files with an index.
  - **The bomb and the last battle:** the Chmmr take the flagship to
    the starbase (bomb state 2); running away is barred once the
    flagship carrying the bomb is out (`BOMB_CARRIER`); the hypnotised
    zap to the Ur-Quan starts its encounter in HYPER.
  - **The Sa-Matra** (`game/races/samatra.c`, race 26, 2,997 of the
    overlay's 3,008 bytes): its body as background characters (drawn
    by the new `r64_bg_hook`, `tools/mksamatra.py`), the turning
    turret as its sprite, the eight generators, the gate, comets and
    sentinels, UQM's rules from `lastbat.c` (§10 lists what is
    reduced). The flagship with the bomb in the shut gate wins it.
  - **The end:** ORBIT → SLIDES (the ending) → COMM's outtakes and
    credits → the title. **The intro:** a new game, COMM → SLIDES →
    HYPER. SLIDES and the story disk are as §7.15 says.
  - **Fast loader fix:** a missing file sent the `$FF` count and freed
    the bus at once, so the C64 read the freed lines as the count's
    last bits and then a stream of junk "sectors" through its memory.
    The drive now holds the last pair as long as the others. SLIDES
    needs a missing file to tell the disks apart; `res_switch`'s retry
    needed it too.
- **Checks:**
  - `make test` passes, with `test_lander --story` (each of the 30
    special worlds landed on in its story state: its flags after the
    landing as UQM's), `test_camp --samatra` (the Sa-Matra's battle
    flown by the computer on both sides to its end), and `commwalk`
    walking the end's activity too (3,000 walks of each script, 0
    errors).
  - `make vice-slides` (new): from the title, New Game; SLIDES asks for
    the story disk, the disk is swapped in VICE's drive, and the intro
    plays (pictures drawn, subtitles from the script); it asks for the
    game disk, and the switch goes to HYPER. Then the same for the
    ending's slides (`--final`).
  - `make vice-samatra` (new): from a save in the Sa-Matra's system
    (`test_save -w samatra`): COMM → BATTLE, the Sa-Matra's body,
    parts and crew checked; the generators destroyed, the gate shut,
    the flagship in the gate: won; ORBIT → SLIDES → COMM, the outtakes,
    the credits, the title.
  - `make vice-end` (new): two reports paged on the C64 and handed back
    to ORBIT; the outtakes, the credits and the title.
  - `vice-save`, `vice-camp`, `vice-slice`, `vice-trip`,
    `vice-lander`, `evcheck` and MELEE64's `vice-switch` pass as
    before (MELEE leaves out the Sa-Matra's table rows, `B64_ROWS`, to
    keep MELEE64's test disk within its blocks); the lander's check build moved its level table to `LOWBSS`
    to fit.
- **Disk:** the game's D81 has 195 blocks free (SLIDES takes 11, the
  report banks and the credits the rest of what Phase 9 added); the
  story disk (`uqm64s.d81`, "uqm64 story") holds the two scripts and
  the 12 pictures in 232 blocks, 2,928 free, room for the
  presentations' music. (SuperMelee came there on 2026-12-27, §7.1:
  2,198 free.)
- **Not yet:** the presentations' music (came with §7.16); a single
  continuous
  playthrough on the C64 (the steps between a new game and the
  Sa-Matra are checked on the host: `evcheck`, `commwalk`, the story
  landings, `test_camp`). *Since 2026-12-31:* `make vice-play` below.

**The playthrough** (`make vice-play`, `tools/viceplay.py`, 2026-12-31):
the release disks (`uqm64.d81`, `uqm64s.d81`) and a blank save disk in
one VICE (warp, a 1581 with its true drive), about 190 s, from the title
to the end's title with the game carried from step to step (no saved
game made on the host until the last step's jump).

- **The input is a player's:** each program's `in_joy` patched to answer
  a byte (`lda #v / ldx #0 / rts`, put in only when the CPU is out of it
  and no return address on the stack points into it: `in_joy` begins
  with `jsr pusha`), COMM's `comm_script` (its read index, the static
  after it, set back for each choice), `kb_scan` for RETURN (LANDER) and
  M (HYPER), the menus' and SLIDES's keys. VICE's binary monitor's
  joystick command was tried: VICE took it, the game never saw it.
- **The conversations** are picked by UQM's response names: at each
  `comm_choose` (a breakpoint, or the list on the screen when VICE
  misses it) the refs (`comm_resp_ref`) named from the script's
  `strings.h`, the script known by its overlay's first word; a list of
  names to prefer, else a goodbye, else one not said before. The
  commander's three visits go: "no, but we'll help" / "ok, I will get
  radioactives"; "we will transfer now", who we are, "we will take care
  of the base"; "the base was abandoned" (the Ilwrath come: their
  conversation, the battle), "cook their butts", the name "NAFS" (the
  alliance; the allied commander: goodbye; the starbase's menu: Leave).
  Fwiffo: every question first, then "join us" (he comes: a Spathi
  escort of 1).
- **The debug jumps** (Phase 9 allows them for speed): the flights
  (SOLARSYS taken into an orbit as its flight arrives, as
  `tools/vicecamp.py` does; out of Sol by `END_INTERPLANETARY`), the
  lander put on the nodes it is to take (Mercury's radioactive ones
  first; back to the ship below 4 crew), the battles flown by the
  computer on both sides (`RBF_AUTO`, off again after each), the
  flagship's crew kept up; at the end the Sa-Matra's star copied from
  `test_save -w samatra` into the game, `CHMMR_BOMB_STATE` 3, the
  escorts left behind, the switch made COMM's, then
  `tools/vicesam.py`'s steps (its generators destroyed, the flagship
  put in the gate). The ending runs as a player has it: SLIDES asks
  for the story disk, COMM for disk 2 (credits) and disk 1.
- **Checked:** each step's game states (`STARBASE_VISITED`,
  `RADIOACTIVES_PROVIDED`, `WILL_DESTROY_BASE`, `MOONBASE_DESTROYED`,
  `STARBASE_AVAILABLE`, `FOUND_PLUTO_SPATHI` 2), radioactives aboard,
  the Ilwrath battle won, Fwiffo aboard, the menu leaving the game as it
  was, the fast loader on after the save, the loaded game byte for byte
  the saved one, the last battle won, the ending's slides, disks and
  credits, the title with no game.
- **Found:** the blank save disk's first save (§7.14); a crash now and
  then when a load fails with the screen on (the 1581's last count,
  §4: the fast loader); and a test's own flakes (an `in_joy` patch
  while a call from it was on the stack; the Sa-Matra's flagship hit on
  its way into the gate).
- **Repeated:** 9 runs before the drive fix (2 stuck at the end's
  credits: the crash above); a disk asked for again now fails the run
  (as a finding) and a wait that runs out shows the screen. 2027-01-01
  two more of the test's own flakes: Mercury's lander lost all its crew
  between two of the crew's reads (now read after each 0.4 s on a
  node), and "HYPER does not fly" from one PC sample in HYPER's code
  under the KERNAL (now one of six samples).
- Shots: `play_*.png` (the title, Sol, the landers, the Ilwrath battle,
  the starbase's menu, the ship's menu, hyperspace, the Sa-Matra, the
  end's title). `PLAY_UNTIL=starbase|mercury|moon|alliance|pluto|load`
  stops after a step; `PLAY_LIMIT` (s) the waits.
- **2027-01-02, two more of the test's own races:** the Ilwrath battle's
  `RBF_AUTO` was taken off only when a poll (0.4 s) saw BATTLE's
  switch; in warp COMM could load and start before it and play the
  commander's talk by itself (`auto_play`: no "cook their butts", the
  alliance's name and the RU different, the starbase's menu never
  seen). Now BATTLE's switch is caught at the resident switch's entry
  (a breakpoint at $B200). And a full page's '>' is not looked for on
  the starbase's screens (`sb_scr`): their colours at $C000 can read
  as one. (The captains' names had made the files bigger, moving the
  timing.)

**The playthrough recorded** (`make vice-record`, `tools/vicerec.py`,
2027-01-02, the user: a video with sound to look the game over): the
same playthrough at the C64's pace, as a video.
- VICE gets its own X display (Xvfb: package `xorg-server-xvfb`) and its
  own sound card (a PulseAudio null sink, loaded for the run and
  removed after), so the desktop and the speakers are left alone.
  ffmpeg records both in real time (x11grab and the sink's monitor).
  The moments the test stops the C64 stop its picture and sound alike,
  so they stay together; the music has no gaps from them.
- `VICE_RECORD` (set by `vicerec.py`) makes `viceplay.py` start VICE
  without warp, with its sound on (`-sounddev pulse`, no CRT filter, no
  status bar), turns `vicecamp.py`'s `warp on` off, waits longer
  (`PLAY_LIMIT` 1500 s) and keeps COMM's full pages and choices up
  `PLAY_READ` seconds (2.5) to be read.
- Then the recording is cut to the C64's screen (found at the start:
  the BASIC screen's blue), encoded (H.264, AAC) as `PLAY_VIDEO`
  (`uqm64_play.mp4`), with the run's lines as subtitles (in the file,
  off by default, and as a `.srt` beside it) and its steps as chapters.
  `--keep` keeps the raw recording, `--crop WxH+X+Y` sets the screen.
- The part up to the first starbase visit (`PLAY_UNTIL=starbase`): 4.5
  minutes. The whole playthrough (2027-01-02): 22 minutes, 42 MB, 46
  chapters, every check passed.
- At the C64's pace the test met waits it had only ever passed in warp;
  now:
  - ORBIT's menu is pressed once the world turns (`orb_sp`'s shown
    byte), not 1.5 s after its music starts: the planet's build took
    the presses;
  - the ship's menu from SOLARSYS waits for the flight's loop
    (`ss_flying`), and a message COMM shows first (the Ur-Quan drone's
    warning, when the game's clock brings it) is paged through: the
    menu follows in the same COMM (`ship_menu`);
  - HYPER's Load Game keys each wait until COMM has read them;
  - the tests' fixed waits are `SLOW` (8) times as long
    (`vicecamp.py`).


The **first vertical slice** (phases 0–2, 3 for Sol, 5 for the
starbase, and 6) is done, as `make vice-slice`: start a game, fly in
Sol, dock at the starbase, outfit the ship, go to hyperspace, visit
another star and come back. It exercises the resident block, the fast
loader and the main mode switches.

## 12. Risks and open questions

1. **BATTLE below the resident block** (§5.2). With separate programs
   this is the only program that is short of RAM. Moving the SuperMelee
   menu out should free about 3–3.5 KB for the ~3 KB block, and the
   campaign additions need room too. Fallbacks: the digi buffers into
   the race slots' tails, then giving up the digis in campaign battles.
   Phase 0 decides it before any other work.
   *Phase 0:* decided. BATTLE links below $B300 with 2.3 KB free; the
   campaign additions (Phase 4) must fit in that or move code into
   sub-overlays. *Phase 3* moved the block to $B200 (the group pool):
   BATTLE has 1,714 bytes free. *Phase 4:* the campaign's set-up and end
   went to an overlay ("camp", race slot 0, loaded before and after the
   battle); UQM64's BATTLE (`battlec`) has 372 bytes free, SuperMelee's
   2,100. SOLARSYS (19 bytes) and HYPER (311) are now as tight: Phase 5's
   hooks there must come with savings. *Phase 5:* the hand-over to COMM
   cost little, because BATTLE's encounter screen moved to COMM: SOLARSYS
   17 bytes free, HYPER 307, ORBIT 2,672, `battlec` 384, COMM 5,684
   (below its overlay at $7400). The next SOLARSYS hook needs savings
   first. *Phase 7:* ORBIT's Land cost 2,168 bytes (504 free); LANDER
   has 2,712. *Phase 8:* the menu's hooks: HYPER 250 bytes free,
   SOLARSYS 1 (after sharing its switches), ORBIT 478, `battlec` 374,
   COMM 3,161 below $7400. SOLARSYS needs savings before any new hook.
2. **Dialogue size.**
   - 563 KB of text is the biggest content. If per-phrase compression
     misses 50%, the text needs another disk side, or rarely heard
     phrases may be shortened (listed in §10).
   - If a script is over 8 KB, split it (§7.9).
   *Phase 5:* the alien text (503 KB as the C64's text) packs to 258 KB
   (51%) with the existing packer, in 81 bank files. With the 27 script
   overlays (97 KB packed) it all fits on the game's D81 (262 files,
   483 blocks free), so no second image is needed yet. No script needed
   splitting (§7.9).
3. **Disk swapping.** Six sides is a lot for a 1541 player. Mitigations:
   - two-drive support;
   - battle ship files copied onto the comm sides;
   - grouping the races on the comm sides by the starmap;
   - D81 as the main format (2 images, decided after Phase 0) and the
     EasyFlash build (Phase 10).
   Which races share a side is decided with a route analysis of where
   each race lives and how the story moves.
4. **The fast loader is required** (§4), so its compatibility (1541
   clones, 1571, 1581, SD2IEC, Ultimate, Pi1541) matters more than in a
   one-program game. The KERNAL fallback must always work, though at
   about a minute per switch. The loader is chosen at boot, and the
   player can override it.
   *Phase 0:* the boot chooses by "1541" at $E5C4, so 1541 clones with
   their own ROM get the KERNAL. A key to force the KERNAL is still
   missing. Untested so far: real 1541s, 1571. Two drives on the bus:
   not supported (§4).
5. **How often the mode switches.** A fight in hyperspace loads HYPER →
   COMM → BATTLE → HYPER, about 10 s with the fast loader (the plan's
   estimate; Phase 0 measured 10.2 s for BATTLE alone, §4). If that
   feels slow in play, the options are: a COMM program that also
   holds the encounter screen (one load fewer), smaller packed programs,
   or showing the next mode's picture while it loads, as MELEE64's
   loading screens do (M§11.6).
6. **Planet surface generation time** on the 6502. If 3 s is not met,
   cache the last few surfaces in a disk-free RAM area, or lower the
   map resolution.
7. **The 40-column conversation layout.** UQM's response lines are up
   to ~60 characters, so some need 2 lines. The response list scrolls.
8. **Speed of HYPER and LANDER** with many elements: the hyperspace
   star field and lander creatures. Budget as for battles (M§7.4), and
   use the same per-phase profiling.
9. **Licence of each new asset** (the cutscenes, the conversation
   MODs): confirm them per file, as MELEE64 did for Maru (M§10.3).
10. **Settled (2026-12-31):** speech-free conversations are paced by
   fire only (the user's choice; no timer). (The intro keeps
   all of UQM's pictures: they fill a second disk, Phase 9.)
