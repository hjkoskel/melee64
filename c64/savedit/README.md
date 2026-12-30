# UQM64 save disk editor

A web page that reads, makes and edits UQM64's save disks (`.d81`): a
testing and demonstration tool. Open `index.html` in a browser (from
the file system: no server is needed). Plain HTML, JavaScript and
CSS, without libraries; nothing is uploaded anywhere.

- **Open save disk** reads a `.d81` (for example `c64/uqm64sv.d81`, or
  a disk VICE has written saves to). **New blank save disk** makes one
  as `make uqm64sv.d81` does. **Download .d81** saves the image again.
- **Saved games** lists the six slots: what the game's Load Game shows,
  and whether each file is good. **Edit** opens a slot; **New from a
  test game** starts one from the port's test scenarios (hyperspace next
  to Sol, Sol's system, before the last battle); **Delete** removes it.
- **The editor** shows every field of the saved game, grouped, with a
  short explanation each: the captain, ship, crew and money; modules;
  escorts; the date and timed events; the position and star; the story
  flags (checkboxes for one-bit flags, with UQM's own comments); the
  fleets; hyperspace encounters; the worlds the lander took nodes on
  (a table: star, planet, orbit and the minerals, energy and life
  masks as hex; the newest last, those the game keeps in memory after
  a load marked; add or remove worlds); and the internal bookkeeping.
  Changed values are shown yellow, values out of range red.
- **Write to the disk image** packs the game, makes its header and sum
  anew (so the game accepts it) and updates the slot list's record.

The game trusts its saves: values that do not fit together can make it
behave oddly. Keep a copy of a disk you care about.

## Files

| File | What it is |
|---|---|
| `index.html`, `savedit.css`, `app.js` | the page |
| `d81.js` | a 1581 disk image: directory, BAM, files read and written |
| `savefmt.js` | the saved game's format (`game/save64.h`): header, sum, packing, slot list, fields by name, story flags |
| `layout.js` | generated (`make savedit`): the block's layout, the flags, the names, the explanations, the test games |

## How it is made and checked (from `c64/`)

- `make savedit` regenerates `layout.js`: `tools/svlayout.c` prints the
  layout from `game/save64f.h`'s field lists (checked against
  `game/save64.c`'s own walk, which `test_save` checks against cc65's
  layout) and the star names; `tools/mksvlayout.py` adds the story flags
  (`data/state64.h`, UQM's `globdata.h` comments), the values' names
  and the field explanations (it fails if a field has none).
- `make saveditcheck` (Node, c1541): a blank disk is c1541's byte for
  byte; test_save's games read as the C reads them, value for value,
  and are made again byte for byte; random edits read back by the C
  and passed by `test_save --check`; written, replaced and deleted files
  read back by c1541, whose `-validate` changes nothing.
- `make saveditui` (headless Chromium): the page used as a person would
  (a new disk, fields, flags, an escort and a fleet changed, a bad value
  refused, a slot written and one deleted); writes `savedit_ui.d81` and
  a screenshot `savedit.png`.
- `make vice-savedit`: the disk that page made loaded by the game in
  VICE (Load Game from the title): the game in memory is the edited
  save, byte for byte.
