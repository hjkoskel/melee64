# UQM64 on 1541 disks (D64): a theoretical plan

Status: a plan only (2026-12-31); nothing here is built. UQM64 ships as
D81 images (C64FULLUQMPORT.md §4) and stays so. This is the optional
"1541 D64 sides" build of Phase 10. MELEE64 keeps its own D64 and is not
touched.

## 1. Who it is for

- VICE, SD2IEC, Ultimate and Pi1541 already take the D81 images. The
  D64 build only helps owners of a **real 1541 or 1571** without a 1581
  or an SD card device.
- A 1571 can read a double-sided **D71** (1,328 blocks a disk). That is
  a middle way: 3 disks instead of 7 sides (§9).

## 2. What has to fit

A D64 side holds **664 blocks and 144 directory entries**. Today's
files (blocks of 254 bytes):

| Group | Files | Blocks |
|---|---|---|
| Programs: HYPER 119 (+21 for its part for $C000), SOLARSYS 126, STARMAP 99, BATTLE 90, ORBIT 85, LANDER 84, COMM 71, SLIDES 19, the boot 8 | 10 | 722 |
| Conversation text banks | 82 | 915 |
| Conversation scripts and portraits | 27 | 661 |
| Battle race code (two slots a race, the campaign's set-up) | 55 | 364 |
| Flight, orbit and lander data (overlays, events, tunes, maps, reports) | 26 | 207 |
| Starbase and ship's menu (overlays, pictures) | 8 | 114 |
| Battle digis | 28 | 90 |
| Battle ship sprites | 27 | 87 |
| **The game disk** | **263** | **3,160** |
| The story disk: the slides and credits 242, SuperMelee about 730 | ~154 | ~972 |

So the game needs at least 5 sides by size alone (3,160 / 664), and in
practice more. The programs alone (722 blocks) do not fit on one side:
the old idea of one "Ship" side with every program (C64FULLUQMPORT.md §4)
no longer works.

Each conversation's script, text and portrait together, in blocks:
Spathi 111, Slylandro 128, Utwig 90, Syreen 86, Slylandro's home 76,
Shofixti 69, Mycon 67, Ur-Quan 67, the others 17–61 (1,576 in all).

## 3. The sides

A side's files are those that one stretch of play needs together. Every
switch between sides is a disk swap with one drive.

| Side | Contents | Blocks (about) |
|---|---|---|
| 1 Hyperspace (boot) | boot, HYPER (both parts), STARMAP, hyperspace events and tunes, BATTLE and its set-up, the flagship's and the most often met enemies' battle files (Ur-Quan, Kohr-Ah) | ~600 |
| 2 Systems | SOLARSYS and its overlays, ORBIT and its overlays, LANDER and its files, the lander reports, the panel, COMM with the starbase and the ship's menu | ~660 (tight: the starbase pictures may move to a comm side) |
| 3–6 Comm | each: a copy of COMM, the scripts, text and portraits of about 6–7 races grouped by where they live, copies of those races' battle files | ~590 each |
| 7 Story | SLIDES, the intro's and the ending's pictures and tunes, the credits; room left for the starbase's pictures or a comm group | ~260 |
| SuperMelee | not a UQM64 side: MELEE, its BATTLE and every ship take about 730 blocks, more than a side; MELEE64's own D64 is the same SuperMelee | — |
| Saves | a blank D64 of its own (6 saves and the list: 61 blocks) | 61 |

That is 7 game sides (4 floppies, one side free) and a save disk. A tool
packs the files (§7); the table shows the intent, not a final split.

**Swaps with one drive** (the common routes):

| Play | Swaps |
|---|---|
| Hyperspace, the star map | 0 |
| Into a star system and out again | 2 (side 1 to 2 and back) |
| Orbit, landing, the scan, the starbase in Sol | 0 (all on side 2) |
| An encounter: conversation, then battle, then hyperspace | 2 (to the race's comm side, back to side 1) |
| The intro, the ending | 1–2 |

With **two drives** (8 and 9) the sides spread over both and most swaps
go away: side 1 or 2 in one drive, a comm side in the other.

## 4. The loader on a 1541

The D81 loader cannot be reused as it is:

- **The drive code.** `game/drive.s` with `DRIVE=1541` already exists
  (MELEE64's), but it reads each sector with a DOS job (about 93,000
  cycles a sector) and has no directory cache. Measured in Phase 0, a
  120-block program would take about 13 s.
- **The C64 side.** UQM64's `rcvat` reads each 2-bit pair 13–15 cycles
  after an ATN change. That fits the 1581 at 2 MHz, but a 1541 at 1 MHz
  needs about twice that. MELEE64's `rbyte` (about 145 cycles a byte)
  works with a 1541.

The new pieces:

1. **Its own sector reader in the drive:** read whichever sector of the
   file comes next under the head and decode the GCR in the drive (the
   1541 has no track cache). That is about 3 times the DOS job's sector
   rate. The files are written with the interleave that matches the
   transfer, found by measuring as `tools/d64il.py` did.
2. **A receive loop tuned for the 1541:** still clocked by ATN (so bad
   lines and in-program loads with the screen on stay safe), about
   90–110 cycles a byte.
3. **A directory cache in the drive:** the 1541 has 2 KB of RAM. With
   its own reader it needs few DOS buffers, so about 432 bytes (144
   entries × name hash, track, sector) fit beside the code. The C64
   sends the same hash flag as it does now.
4. **The disk's ID with every answer:** each side gets its own disk ID
   (`U1`–`U7`). The drive code reads it with the directory and returns
   it with "file not found", so the C64 knows which side is in the drive
   without loading anything.

**Expected times** (an estimate): a switch of about 120 blocks takes
roughly 5–7 s, against about 6 s on the 1581 today and 13 s with the DOS
job. The unpacker (`unlzb.inc`, about 37 cycles an output byte) is
unchanged.

**The resident block.** The D64 build gets its own block, like
MELEE64's `res.bin` and UQM64's `resuqm.bin`. It has the 1541 receive
loop, the LZB unpacker, the 9 program names and the disk-ID check, in
the same 1,152 bytes; `resuqm.bin` is full today. The 1581-only parts
drop out of it, which should give the room. If they do not, the KERNAL
fallback's own code is the next candidate (the fast loader then becomes
required for a real 1541, which is the only drive this build is for).

## 5. Asking for a side

- **Where a file is:** the build writes a table of sides: the side of
  each program (9 bytes) and the comm side of each conversation (27
  bytes), as `data/sides64.h`. A program uses it before a switch or a
  load. RES_STATE keeps the side last seen in the drive (one byte).
- **The prompt:** when the side differs, the program shows "Insert side
  4 (Comm: Spathi, Pkunk, ...)" and waits for fire. It uses the same
  bank-0 text screen as `game/ls_c64.s` (the character ROM, no font in
  RAM), about 110 bytes and the text. COMM (172 bytes free) is the tight
  one: its prompt texts would go into its low RAM, as was tried for the
  loading messages (LSTEXT).
- **The resident's fallback:** a file not found makes the border cycle
  until a key, then retries (as now). This covers a wrong side that the
  table did not foresee.
- The loading message rule (C64FULLUQMPORT.md §7.17) still holds: the
  border blink comes from the loader, so the 1541's loader blinks too.

## 6. Saves

The save code writes through the KERNAL and refuses the game disk by its
ID. With D64s it refuses any side `U1`–`U7`, and a D64 save disk holds
the 6 slots and the list (61 blocks). The worlds' list stays as it is.

## 7. Build and checks

- `tools/mkd64sides.py` assigns each file to a side. Files go first by
  rule (§3), then the comm races are packed by their place on the star
  map. It checks the 664 blocks and 144 entries, gives each side its ID,
  and writes `data/sides64.h`. `chkhash.py` checks the names' hashes per
  side.
- `make uqm64-d64` builds `uqm64_1.d64` … `uqm64_7.d64` from the same
  packed files as the D81. Only the boot, the resident block and the
  drive code differ, so the D81 build is untouched and stays the main
  one.
- **VICE checks** with a true 1541:
  - `vice-trip-d64`, the trip with the monitor's `attach` swapping
    sides when the game asks;
  - a check that each prompt names the side that holds the file;
  - the switch times from RS_SW_TIME.
- The loader is also checked on a real 1541: its timing margins are the
  main risk (§8).

## 8. Risks

- **The drive's GCR reader** is the biggest piece of new code, and its
  timing is the hardest to check without real hardware. VICE's true
  drive emulation is good but not proof.
- **1541 clones** (Oceanic, Excelerator, ...) have other ROMs; the boot
  already picks the KERNAL for any drive that does not answer "1541".
- **Disk swapping is tiring:** about 2 swaps per star system and 2 per
  encounter. Grouping the races well matters, and two drives help most.
- **RAM:** every prompt costs bytes in programs that have few: COMM 172,
  HYPER 709, SOLARSYS 832 (2026-12-31).
- **Disk:** COMM and the battle files are copied onto several sides. That
  costs blocks, not RAM.

## 9. Cheaper alternatives

- **D71 for the 1571:** 1,328 blocks a disk, so the game and the story
  (about 3,420 blocks) take 3 disks. The 1571's 2 MHz mode and its own drive code make
  the loader close to the 1581's. Fewer swaps, but only for 1571 owners.
- **Only the KERNAL with D64s:** no new drive code, but every switch
  would take about a minute (Phase 0 measured 55 s for 81 blocks). Not
  playable.
- **EasyFlash (1 MB cartridge):** everything fits, with no swaps and
  near-instant loads, through the same file names (C64FULLUQMPORT.md
  Phase 10). It is likely more useful than D64s for players without a
  1581.

## 10. Order of work

1. `tools/mkd64sides.py` and the side table, with the D64 images built
   for VICE using the KERNAL (correct but slow), to check the split and
   the swaps.
2. The side prompts in the programs, checked with VICE's `attach`.
3. The 1541 drive code: first the DOS job with the new C64 receive, then
   its own GCR reader, the directory cache and the disk ID.
4. The D64 resident block, with its size checked like `resuqm.bin`.
5. Times measured (`vice-trip-d64`), then tests on a real 1541.

Decisions for the user before work starts: one drive or two as the main
target, D64 against D71 or EasyFlash first, and whether copying COMM and
the battle files onto the comm sides is worth their blocks.
