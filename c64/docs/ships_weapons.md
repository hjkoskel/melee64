# MELEE64 — UQM ship & weapon inventory + memory estimates

Investigation of `./uqm` to answer: *how many ships / weapon systems are
there, and does the C64 port need to load/unload code per ship?*

**Short answer: no per-ship code overlays are needed.** UQM's per-ship
weapon systems are ~90% *data* (type, damage, speed, cooldown, energy,
sprite) on top of a small set of *shared behavior functions*. The 28
distinct `initialize_*` weapon functions collapse to ~10 behaviors, and
the per-ship differences are table entries. A data-driven weapon table +
~10 shared behavior functions fits in a few KB — far cheaper than code
overlays, and simpler/faster on a 6502. The real memory pressure is ship
*graphics* (72 sprite sets), which is handled by the asset pipeline, not
code.

---

## 1. Ship inventory

28 race directories in `src/uqm/ships/`; 28 matching content dirs in
`content/base/ships/` (names differ slightly: `androsyn`↔`androsynth`,
`blackurq`↔`kohrah`, `slylandr`↔`slylandro`, `thradd`↔`thraddash`,
`zoqfot`↔`zoqfotpik`). Content adds variant dirs `drone`, `flagship`,
`samatra`; src adds non-playable `probe`, `sis_ship`, `lastbat`.

**72 ship classes** total (content `.ani` sets, size/icon variants folded).

| Race (src) | Ship classes (content) | Weapon init funcs |
|---|---|---|
| androsyn / androsynth | blazer, bubble, guardian | bubble, missile |
| arilou | skiff, warp | autoaim_laser, laser |
| blackurq / kohrah | buzzsaw, gas, marauder | buzzsaw, missile |
| chenjesu | broodhome, doggy, spark | crystal, missile |
| chmmr | avatar, muzzle, satellite | laser, megawatt_laser |
| druuge | cannon, mauler | cannon, missile |
| human | cruiser, saturn | laser, missile, nuke |
| ilwrath | avenger, fire | flame, missile |
| melnorme | confuse, pumpup, trader | confusion, missile, pump_up, test_pump_up |
| mmrnmhrm | torpedo, xform, ywing | dual_weapons, laser, missile |
| mycon | plasma, podship | missile, plasma |
| orz | howitzer, nemesis, turret | missile, turret_missile |
| pkunk | bug, fury | bug_missile, missile |
| shofixti | destruct, missile, oldscout, scout | missile, standard_missile |
| slylandr / slylandro | probe | laser, lightning |
| spathi | butt, eluder, missile | missile, standard_missile |
| supox | blade, glob | horn, missile |
| syreen | dagger, penetrator | dagger, missile |
| thradd / thraddash | horn, napalm, torch | horn, missile |
| umgah | cone, drone, spritz | cone, missile |
| urquan | dreadnought, fighter, fusion | fusion, laser, missile |
| utwig | jugger, lance | lance, missile |
| vux | intruder, limpets, slime | horrific_laser, laser, missile |
| yehat | missile, shield, terminator | missile, standard_missiles |
| zoqfot / zoqfotpik | proboscis, spit, stinger | missile, spit |
| *(non-playable)* probe, sis_ship, lastbat | (probe, blaster/flagship, drone) | (—, blasters/laser/missile, missile) |

## 2. Weapon-system dedup

28 unique `initialize_*` functions, but they are thin wrappers over a
small number of **behaviors**:

| Behavior | UQM init funcs | Notes |
|---|---|---|
| laser (straight, fast) | laser, autoaim_laser, megawatt_laser, horrific_laser, blasters | speed/damage/color params |
| missile (seeking) | missile, standard_missile(s), bug_missile, turret_missile, nuke | homing flag, damage |
| projectile/spit | spit, crystal, plasma, fusion, cannon, dagger, lance, buzzsaw | gravity-affected projectile |
| spread/cone | cone, horn, flame | multi-projectile arc |
| special | bubble, confusion, pump_up, test_pump_up, dual_weapons, lightning | race-unique effects |

≈ **10 shared behaviors**. Per-ship differences = a data row
(type, damage, speed, wait, energy, sprite, flags) ≈ 16–24 bytes.

## 3. Memory estimates (C64, ~38 KB usable)

| Component | Estimate | Notes |
|---|---|---|
| Weapon behavior code (~10 fns) | ~3 KB | shared, no overlays |
| Weapon data table (72 ships × ~20 B) | ~1.5 KB | ROM table |
| Ship sprite graphics (72 sets) | **dominant** | handled by asset pipeline, loaded per-battle |
| AI (`sis.c`) per-rating logic | ~4–6 KB | shared via fn-pointer + data, not per-race code |
| Battle sim + physics | ~6 KB | already ported (battle64/physics64) |

**Conclusion:** data-driven weapons + shared behaviors ≈ 5 KB total;
**no per-ship code load/unload (overlays/bank-switching) required.**
Overlays would only be justified if per-race *code* differed, which it
doesn't — UQM already expresses ship differences as data + fn pointers
(`init_weapon_func`, `init_ship_func`). The port mirrors that: a
`weapons64` data table + shared behavior functions, and race descriptors
as fn-pointer tables (exactly UQM's `RACE_DESC` pattern).

## 4. Implications for the port

- `weapons64` = data table (per ship: type/damage/speed/wait/energy/sprite)
  + ~10 shared behavior fns. No overlays.
- Race descriptors = fn-pointer tables (UQM `RACE_DESC` pattern), one per
  race, selected at runtime — not loaded/unloaded.
- Ship *graphics* are the memory driver; the sprite/charset converter and
  contact sheets already validate per-race art. Battle loads only the two
  fleets' sprites.