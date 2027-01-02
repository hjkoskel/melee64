# UQM64 user manual

**UQM64** is The Ur-Quan Masters (Star Control II) for the PAL
Commodore 64. You captain the last starship of the Alliance of Free
Stars:
- fly through hyperspace, explore solar systems, and land on planets
  for minerals and life;
- talk with the races of the galaxy, and fight them when talking fails;
- build up your flagship and fleet at the starbase.

**SuperMelee**, the ship-against-ship battle game, is on the second
disk.

This manual covers:
1. [Getting the game running](#1-getting-the-game-running): SD2IEC,
   Kung Fu Flash, a 1581 drive, VICE
2. [Controls in general](#2-controls-in-general)
3. [The title and a new game](#3-the-title-and-a-new-game)
4. [Hyperspace](#4-hyperspace)
5. [The star map](#5-the-star-map)
6. [A solar system](#6-a-solar-system)
7. [In orbit: scans and landing](#7-in-orbit-scans-and-landing)
8. [The lander](#8-the-lander)
9. [Encounters and conversations](#9-encounters-and-conversations)
10. [Battles](#10-battles)
11. [The starbase](#11-the-starbase)
12. [The ship's menu](#12-the-ships-menu)
13. [Saving and loading](#13-saving-and-loading)
14. [SuperMelee](#14-supermelee)
15. [The save disk editor](#15-the-save-disk-editor)
16. [Making the screenshots again](#16-making-the-screenshots-again)

All the screenshots come from the game as built: a script plays it in
VICE ([section 16](#16-making-the-screenshots-again)).

---

## 1. Getting the game running

The game comes as three 1581 disk images (`.d81`):

| Image | Disk | What is on it |
|---|---|---|
| `uqm64.d81` | disk 1, the game disk | the boot file and the whole game |
| `uqm64s.d81` | disk 2, the story disk | the intro, the ending, the credits and SuperMelee |
| `uqm64sv.d81` | the save disk | your saved games (6 slots); any blank D81 works too |

The game asks for each disk when it needs it, by name ("Insert disk 2
(the story disk)", "Insert the save disk", "Insert disk 1 (the game
disk)"). Change the disk, then press fire. Disk 1 is needed almost all
the time. Disk 2 is needed for a new game's intro, the ending, the
credits and SuperMelee. The save disk is needed only while saving or
loading.

The game needs a **PAL** C64 with a joystick in **port 2**. On an NTSC
machine it prints a message and stops.

**How the game loads.** Every part of the game (hyperspace, solar
system, orbit, lander, conversations, battle) is its own program, and
the game loads the next one each time you move between them.
- **With a 1581 drive** (or VICE's emulated one), the game uses its own
  fast loader, which runs inside the drive. A switch takes a few
  seconds.
- **With any other drive**, including SD2IEC, the game falls back to
  the C64's ordinary (KERNAL) loading. That works, but it is much
  slower.

The game picks the loader by itself when it starts.

**While it loads** the screen is black and, with the fast loader, its
border slowly blinks orange and black: the game is busy, not stuck.
Going into orbit and launching the lander take longer, because the
game also builds the planet; meanwhile the screen says so ("Going into
orbit", "Launching the lander"). With ordinary loading the screen stays
black without the blink.

> So far UQM64 has been tested in the VICE emulator only, including its
> ordinary-loading fallback. The SD2IEC and Kung Fu Flash notes below
> come from how the game and those devices work, not from tests on the
> hardware.

### 1.1 SD2IEC

SD2IEC is an SD card reader that acts as a disk drive on the C64's
serial port. It reads D81 images, and it can write to them, which the
save disk needs.

1. Copy `uqm64.d81`, `uqm64s.d81` and `uqm64sv.d81` into one folder on
   the SD card, for example `UQM64`.
2. Add a swap list to that folder, so that the SD2IEC's disk-change
   buttons step through the three images. Make a text file named
   `AUTOSWAP.LST` with one image name per line:

       uqm64.d81
       uqm64s.d81
       uqm64sv.d81

   (How swap lists work depends on your SD2IEC's firmware: see its
   documentation.)
3. On the C64, change into the folder and open disk 1, then start the
   game:

       OPEN1,8,15,"CD:UQM64":CLOSE1
       OPEN1,8,15,"CD:UQM64.D81":CLOSE1
       LOAD"*",8
       RUN

   (A file browser on the SD2IEC, such as CBM FileBrowser, does the
   same.)
4. When the game asks for another disk, press the SD2IEC's disk-change
   button until that image is in, then press fire. The game checks
   that the right disk is in before it goes on. It refuses to save on
   the game disk, and it asks again if the disk is wrong.

The game keeps loading from the drive number it was started from, so a
SD2IEC set to device 9 or above works too.

**Speed.** Without the fast loader, each switch between parts of the
game is slow: tens of seconds with a stock C64. A C64 with a JiffyDOS
ROM loads several times faster from an SD2IEC, since the game uses the
KERNAL's own loading. Cartridges that add fast loading by patching the
KERNAL in RAM do not help: the game takes over almost the whole memory
and resets the KERNAL's vectors at every program switch.

### 1.2 Kung Fu Flash

Kung Fu Flash is a cartridge that starts programs, cartridge images and
disk images from an SD card. Its README lists D81 images. But its drive
emulation works through the KERNAL's vectors and, in its own words,
"will not work with fast loaders or software that uses direct hardware
access". It also supports only a subset of the drive's commands.

**UQM64 does not run from Kung Fu Flash's drive emulation as it is
built now.** At every switch between its programs, the game clears the
memory where the KERNAL keeps its vectors and puts the ROM's vectors
back, so the cartridge's emulation is gone after the first switch. The
game also needs:
- disk swapping (three images);
- writing to the save disk: a file deleted with a drive command, then
  written.

Kung Fu Flash's documentation does not describe either. Use a real
drive or an SD2IEC on the serial port instead. To start from Kung Fu
Flash's menu with such a drive, use the menu's BASIC (F7), then
`LOAD"*",8` and `RUN` from the drive, as in 1.1.

### 1.3 A 1581 drive

Write the three images to 3.5" disks (for example with a 1581 copier,
or with `d81` tools on a PC with a suitable drive), then:

    LOAD"*",8
    RUN

With a 1581 the fast loader runs: the intro and most switches take a
few seconds.

### 1.4 VICE

    x64sc -pal -drive8type 1581 -autostart uqm64.d81

Keep VICE's true drive emulation on (the default) for the fast loader.
- **Alt+8** attaches another disk image when the game asks for one.
- **Alt+W** toggles warp mode, handy while loading.
- **Esc** is the C64's RUN/STOP.

The main [README](../../README.md) has more about building and running
in VICE.

---

## 2. Controls in general

| What | Joystick (port 2) | Keyboard |
|---|---|---|
| move, steer, choose | the stick | cursor keys (with SHIFT: up and left) |
| fire, choose, go on | fire | RETURN or SPACE |
| back, cancel | | RUN/STOP |

The keyboard only works while nothing is plugged into port 1 (port 1
shares the keyboard's lines). Each screen shows its keys at the bottom.

---

## 3. The title and a new game

![The title](img/title.png)

Choose with up and down, and press fire:
- **New Game** asks for disk 2 for the intro. Then it asks for disk 1
  again, and the game starts. Press RUN/STOP at the disk 2 prompt to
  start without the intro.
- **Load Game** asks for the save disk ([section 13](#13-saving-and-loading)).
- **Super Melee** asks for disk 2 ([section 14](#14-supermelee)).

![The intro](img/intro.png)

The intro tells the story so far, with pictures, subtitles and music.

---

## 4. Hyperspace

![Hyperspace](img/hyperspace.png)

Hyperspace is how you travel between stars. The red field is
hyperspace, the white dots are stars, and your flagship is in the
middle. The panel on the right shows, in the original game's order:
- your position (X, Y);
- the captain's name and the flagship's name;
- the fuel;
- the flagship's crew and how many escort ships fly with it;
- the date;
- AUTOPILOT while the autopilot has a target.

The small map at the bottom shows the stars around you.

| Control | What it does |
|---|---|
| left / right | turn |
| up | thrust |
| fire, RETURN | the star map ([section 5](#5-the-star-map)) |
| M | the ship's menu ([section 12](#12-the-ships-menu)) |

- **Fly into a star** to enter its solar system.
- **Travel uses fuel.** With no fuel you drift.
- **Other ships** may come at you. Meeting them starts an encounter
  ([section 9](#9-encounters-and-conversations)).

With a target set on the star map, the autopilot steers the flagship
there. Turning or thrusting yourself clears the target.

---

## 5. The star map

![The star map](img/starmap.png)

The map of the whole explored galaxy. The cross is the cursor. The
grey area shows how far your fuel reaches. The panel on the right
shows:
- the date and the zoom;
- the cursor's position;
- the fuel needed to get there, and the fuel on board.

| Control | What it does |
|---|---|
| the stick, cursor keys | move the cursor (faster while held) |
| fire, RETURN | set the autopilot's target at the cursor (again on the same spot: clear it); a dotted line shows the way from your ship to it |
| + and − (or Z and X) | zoom in and out |
| / | search for a star by name (not in QuasiSpace) |
| RUN/STOP | back to hyperspace |

![Searching the star map](img/starmap_search.png)

**Searching by name**, as in the original game: press **/** and type a
name. The cursor goes to the first star that matches as soon as you
stop typing:
- a constellation's name, or its beginning ("cen"), finds its first
  star; **/** again goes through its stars, then on to the next
  constellation that matches;
- a star's own name ("alpha cen") finds that star;
- the text turns red when no star matches.

**RETURN** (or fire) keeps the cursor there; then fire sets the
autopilot as usual. **RUN/STOP** puts the cursor back where it was.
DEL deletes a letter.

The panel also lists **D, M, Y** (let a day, a month or a year pass)
and **T** (show every race's sphere of influence). These are testing
aids from the port's development.

---

## 6. A solar system

![Sol's system](img/solarsys.png)

Inside a star's system, the planets circle the sun along their orbits.
The panel on the right is the original game's status panel:
- the star's name, your position and the nearest planet;
- the captain's name and the flagship's name;
- a picture of the flagship with its fitted modules, its fuel (FUEL)
  and its crew (CREW);
- your escort ships, each as its race's icon, in the grids on either
  side of the flagship;
- the date, in the green bar.

| Control | What it does |
|---|---|
| left / right | turn |
| up | thrust |
| fire, RETURN | the ship's menu ([section 12](#12-the-ships-menu)) |

- **Fly into a planet** to see it close up, with its moons. Fly into a
  world there to go into its orbit ([section 7](#7-in-orbit-scans-and-landing)).
- **Fly out over the edge** to go back to hyperspace.
- **Ships in a system** may come to meet you
  ([section 9](#9-encounters-and-conversations)).
- In Sol, the starbase circles the Earth ([section 11](#11-the-starbase)).

---

## 7. In orbit: scans and landing

![In orbit](img/orbit.png)

In orbit, the world turns in the middle of the screen. Around it is its
report: orbit, atmosphere, temperature, weather, tectonics, mass,
radius, gravity, day and tilt. Under it is the scan menu. A world under
a shield is red, with a glowing red halo, and cannot be scanned or
landed on.

| Control | What it does |
|---|---|
| left / right | choose Mineral, Energy, Bio, Land or Leave |
| fire, RETURN | scan, land or leave orbit |
| M | the ship's menu |

**Scans.** Mineral, Energy and Bio scan the surface for that kind of
thing. The map under the menu shows each find as a dot. Press fire
during a scan's sweep to see it whole at once.

![A mineral scan](img/scan.png)

**Land.** A cross appears on the map:
- move it with the stick to the place you want;
- press fire to send the lander down there;
- press RUN/STOP to stay in orbit.

Land near the dots you want: minerals, energy and life forms.

![Choosing where to land](img/landing_spot.png)

**Leave** goes back to the solar system.

---

## 8. The lander

![The lander on Mercury](img/lander.png)

The lander comes down at the spot you chose. The line at the bottom
shows its crew, and the minerals and biological data aboard (50 of each
at most).

| Control | What it does |
|---|---|
| left / right | turn |
| up | thrust |
| fire | shoot the stun gun (at life forms) |
| RETURN | take off, back to orbit |

- **Minerals:** drive over a mineral deposit to pick it up. Each
  deposit is a dot in its element's colour, in a small box of the
  ground colour that stands out most. The colours are the cargo
  menu's: common blue, corrosive red, base metal white, noble gas
  cyan, rare earth green, precious and radioactive yellow, exotic
  purple.
- **Life forms:** stun one first, then drive over it.
- **Energy finds:** drive over them too. Each special find has a
  symbol of its own, after the original's pictures: a dome with a
  mast for the moon base, columns for ruins, masts for the Burvixese
  and Umgah casters, and so on. On each world they are drawn in the
  colour that stands out most from its ground (usually white).
- **Dangers:** the world's quakes, lightning, hot spots and some life
  forms cost crew. If the crew is lost, so is the lander.

The game remembers which deposits you took on each world, so they do
not come back:
- while you play, it remembers the most recent worlds (about 8 to 17 of
  them);
- each save remembers every world you have landed on.

So save now and then on a long trip.

---

## 9. Encounters and conversations

![An encounter](img/encounter.png)

When ships meet yours, the encounter screen lists them. Choose with up
and down, then press fire:
- **Converse** hails them;
- **Attack** goes straight to battle ([section 10](#10-battles)).

![A conversation](img/conversation.png)

The alien's portrait and words are at the top. Your possible replies
are below.

| Control | What it does |
|---|---|
| fire | more of the alien's words (when **>** shows in the corner) |
| up / down | choose your reply (an arrow at the top or a **<** at the bottom: more replies that way) |
| fire | say the chosen reply |
| left, RUN/STOP | the alien's last words again (since your last reply), page by page with fire |

What you say matters: conversations decide the story, and some end in
a battle.

---

## 10. Battles

![Choosing a ship](img/battle_pick.png)

First choose which of your ships fights: an escort or the flagship.
Choose with up and down, and press fire. If you choose the flagship, it
fights to the end. When the ships are loaded, the game shows **READY -
PRESS FIRE**.

![A battle](img/battle.png)

The ships fight one at a time. Each ship warps in: for a moment it is a
yellow shadow flying in from behind its spot, and nothing can hit it.
The planet in the middle pulls ships in, and asteroids drift around. The panel shows each side's ship and its
captain's name, its crew, its battery (energy) and how many ships are
left. Your flagship's captain is you.

| Control | What it does |
|---|---|
| left / right | turn |
| up | thrust |
| fire | the ship's weapon |
| down | the ship's special (cloaking, a shield, a dart and so on) |
| RUN/STOP | run away (when it is allowed; costs fuel): your ship stops and flashes through reds, faster and faster, then warps out as a yellow shadow |

- **When your ship is destroyed**, choose the next one.
- **Win** when the other side has no ships left. Destroyed enemies pay
  a bounty in resource units (RU).
- **Lose the flagship** and the game is over.

**The end.** When you win the battle at the Sa-Matra, the game asks for
disk 2 and plays the ending as UQM does:
1. Your flagship flies into the Sa-Matra and the escape pod comes out.
2. From the pod, the countdown runs from 10.0 to 00.0 and the Sa-Matra
   explodes.
3. The slides with their text, the outtakes and the credits follow
   (the C64 port's first: Henri Koskela and Claude Code).

Fire skips the animations. Then the game asks for disk 1 again.

---

## 11. The starbase

![The starbase](img/starbase.png)

Earth's starbase in Sol is your home port. It is on the Earth's moon:
fly into the Earth in Sol's system, then into the starbase. Once the
starbase is on your side, its menu offers:
- **Starbase Commander:** talk with the commander (news and orders);
- **Outfit Starship:** fuel and modules for the flagship;
- **Shipyard:** escort ships and crew;
- **Save or Load Game** ([section 13](#13-saving-and-loading));
- **Depart Starbase:** back to space.

The box at the bottom shows your resource units (RU).

**Starbase menu keys:** up / down choose, fire selects.

### Outfit Starship

![Outfit Starship](img/outfit.png)

The flagship from above, with its rows of slots for modules, thrusters,
turning jets and landers. The line under it shows the fuel, crew and
cargo, and the menu: Fuel, Modules, Exit.

| Where | Controls |
|---|---|
| the menu | arrows choose, fire selects, RUN/STOP leaves |
| Fuel | up buys fuel, down sells it, fire is done |
| Modules | arrows choose a slot; fire on a fitted piece sells it, fire on an empty slot offers what fits there; RUN/STOP is done |
| choosing a piece | left / right choose, fire buys, RUN/STOP goes back |

### Shipyard

![The shipyard](img/shipyard.png)

The flagship and the hangar places for up to 12 escort ships.

| Where | Controls |
|---|---|
| the hangar | arrows choose a place, fire: a ship's crew or buying a ship, RUN/STOP leaves |
| a ship's crew | up hires crew, down dismisses crew, fire is done (a ship left with no crew is sold) |
| an empty place | left / right choose one of your allies' ships, fire buys it, RUN/STOP goes back |

---

## 12. The ship's menu

![The ship's menu](img/ship_menu.png)

Open it with **M** in hyperspace or in orbit, or with **fire** in a
solar system. The top lines show the date, the RU, the fuel, the crew
and where you are.

| Control | What it does |
|---|---|
| up / down | choose |
| fire | select |
| RUN/STOP | back to the game |

The menu items are:
- **Devices:** the alien devices you carry. Choose one and press fire
  to use it, for example the Quasi Portal or the Sun Device. A device
  that does nothing where you are says "Nothing happens here".

  ![Devices](img/devices.png)

- **Cargo:** the minerals in the hold by kind, the biological data, and
  their worth. Fire goes back.

  ![Cargo](img/cargo.png)

- **Roster:** your ships and their crew. Choose a ship and press fire,
  then press up to move crew to it from the flagship, or down to move
  crew back. Fire is done.

  ![Roster](img/roster.png)

- **Save Game** and **Load Game**: see [section 13](#13-saving-and-loading).
- **Settings:** the captain's and the ship's names (the aliens use
  them). Choose one and press fire, then:
  - type the new name on the keyboard;
  - or use the stick: up / down change the letter, right adds a letter,
    left takes one away;
  - RETURN or fire takes the name, RUN/STOP undoes the change.

  ![Settings](img/settings.png)

- **Quit Game:** back to the title, after "Go on playing" or "Quit this
  game". Anything not saved is lost.
- **Return:** back to the game.

---

## 13. Saving and loading

Saved games go on a **save disk** of their own, never on the game disk.
The save disk has 6 slots. Any blank D81 can be a save disk: the game
sets it up with the first save.

![Insert the save disk](img/insert_save.png)

**To save** (the ship's menu, or the starbase's Save or Load Game):
1. Choose **Save Game**. The game asks for the save disk. Put it in and
   press fire, or press RUN/STOP to go back.
2. Choose a slot with up and down and press fire. Saving over a used
   slot replaces that game.
3. "Game saved". The game asks for disk 1 again. Put it in and press
   fire.

**To load** (the title, or the ship's menu):
1. Choose **Load Game** and put in the save disk when asked.
2. Choose the saved game and press fire.
3. Put disk 1 back in and press fire. The game goes on where it was
   saved.

![Load Game](img/load_game.png)

The list shows each saved game's date, place and RU. A save from an
older version of UQM64 is refused ("Saved by another version"), as is a
damaged one.

**Game over.** If the flagship is lost, or the Kohr-Ah cleanse the
galaxy, the game ends. Press fire to go back to the title, then load a
saved game.

---

## 14. SuperMelee

![Insert disk 2](img/insert_disk2.png)

Choose **Super Melee** on the title, put in disk 2 when asked and press
fire.

![SuperMelee's mode screen](img/melee_menu.png)

| Control | What it does |
|---|---|
| up / down, fire | choose the mode: human against human (joysticks in ports 1 and 2), human against the computer, or computer against computer (a demo) |
| left / right | music on or off |
| RUN/STOP | back to UQM64's title (put disk 1 in first) |

- **Fleets:** each human picks up to 7 ships, worth at most 100 points
  in all, or RAND for a random fleet.
- **The computer's strength:** choose Standard, Good or Awesome with up
  and down on the READY screen.
- **Loading:** each ship loads its code, pictures and sounds when it
  enters a battle. The loading screen tells what its weapon and special
  do.

![A SuperMelee battle](img/melee_battle.png)

The battle controls are the same as in the adventure
([section 10](#10-battles)). Player 1 uses port 1, player 2 port 2.
RUN/STOP ends the battle and goes back to the menu.

All 25 SuperMelee races are there, each with its own weapon and
special: Earthling, Spathi, Arilou, Yehat, Shofixti, Ilwrath, Mycon,
Ur-Quan, Androsynth, Chenjesu, Chmmr, Druuge, Kohr-Ah, Melnorme,
Mmrnmhrm, Orz, Pkunk, Slylandro, Supox, Syreen, Thraddash, Umgah,
Utwig, VUX and Zoq-Fot-Pik.

---

## 15. The save disk editor

![The save disk editor](img/savedit.png)

The save disk editor is a web page that reads, makes and edits UQM64
save disks. It is a testing and demonstration tool. Open
[`c64/savedit/index.html`](../savedit/index.html) in a web browser. It
works from the file system, needs no server, and uploads nothing.

1. **Open save disk (.d81)** reads a save disk: `uqm64sv.d81`, or a
   disk that VICE or an SD2IEC has written to. **New blank save disk**
   makes an empty one.
2. **Saved games** lists the six slots as the game's Load Game shows
   them, and whether each file is good.
   - **Edit** opens a slot.
   - **New from a test game** starts a slot from a ready-made game:
     hyperspace next to Sol, Sol's system, or before the last battle.
   - **Delete** removes a slot's game.
3. The editor shows every value of the saved game, grouped, each with a
   short explanation:
   - the captain, the ship, the crew, the money and the cargo;
   - the modules and the escorts;
   - the date and the timed events;
   - the position;
   - the story flags, as checkboxes;
   - the alien fleets and the hyperspace encounters;
   - the worlds the lander has taken nodes on.

   Changed values show yellow. Values out of range show red.
4. **Write to the disk image** stores the game with a new checksum, so
   the game accepts it, and updates the slot list.
5. **Download .d81** saves the disk image. Copy it to the SD card (or
   attach it in VICE), then load the game from it.

The game trusts its saves: values that do not fit together can make it
behave oddly. Keep a copy of a disk you care about. The editor's own
[README](../savedit/README.md) has the details.

---

## 16. Making the screenshots again

The screenshots in `img/` are made by
[`tools/mkshots.py`](tools/mkshots.py). It plays the built game in VICE:
- it loads test saves (hyperspace next to Sol, Sol's system) from a
  save disk it makes;
- it moves the stick and presses keys by patching the game's input
  routines over VICE's remote monitor;
- it takes each shot at the C64's real speed;
- it shoots the save disk editor in a headless Chromium.

So when a screen of the game changes, run it again and the manual's
pictures follow.

From `c64/`:

    make manual-shots                       # every shot
    make manual-shots SESSIONS="hyper solar" # some sessions

or, after `make uqm64.d81 uqm64s.d81 test_save`:

    python3 usermanual/tools/mkshots.py                 # every shot
    python3 usermanual/tools/mkshots.py hyper starbase  # some sessions

The sessions are `title`, `melee`, `intro`, `hyper`, `solar`,
`starbase`, `battle` and `savedit`. Each one is a VICE run of its own,
a minute or so.

**Requirements:**
- VICE (`x64sc`, `c1541`). Each VICE the tools start gets its own
  free port for the remote monitor (set `CAMP_PORT` for a fixed one).
- Python 3. With Pillow, the shots are doubled in size.
- Node.js and Chromium, for the editor's shot.

If a session fails, the others still run. The failed session's own
shots are left as they were, and its screen at the failure is kept in a
temporary folder, which the script names.

### A video of a playthrough

`make vice-record` plays the game through in VICE, from the title to
the end, and records it as a video with its sound: `uqm64_play.mp4` in
`c64/` (another name: `make vice-record PLAY_VIDEO=name.mp4`). The
computer plays, at the C64's own speed, so the video takes about as long
as the run (20 to 30 minutes). Conversation pages stay up long enough
to read. Each step of the run is a chapter, so a player such as mpv or
VLC can jump between them. The run's messages are subtitles, off until
you turn them on; they are also saved beside the video as
`uqm64_play.srt`.

VICE runs on a screen and a sound card of its own (Xvfb and a
PulseAudio null sink), so nothing shows on the desktop and nothing
plays on the speakers while it records. It needs `Xvfb` (Arch/Manjaro:
`xorg-server-xvfb`), `ffmpeg` and `pactl` (PulseAudio or PipeWire).
`PLAY_UNTIL=starbase` stops it after the first starbase visit, for a
short video.
