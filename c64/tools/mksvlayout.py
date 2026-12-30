#!/usr/bin/env python3
"""mksvlayout.py - savedit/layout.js, the save disk editor's knowledge of
a saved game (savedit/, C64FULLUQMPORT.md section 7.14):

  - the block's layout: tools/svlayout's JSON (game/save64f.h's lists,
    checked against game/save64.c), its stars (stars64.c's names);
  - the game state flags: data/state64.h's bits, in UQM's order, with
    UQM's own comments (globdata.h) where it has them, else a short
    note made from the name;
  - the names the fields' values stand for (races, modules, elements,
    events, conversations, programs), read from the port's sources;
  - each field's short explanation (HELP below: every field must have
    one, so a field added to the format fails here until explained);
  - test games (test_save -w's scenarios) to put in an empty slot.

usage: tools/mksvlayout.py SVLAYOUT_JSON UQM_GLOBDATA_H OUT.js \
           [NAME=SAVE.prg ...]
(run from c64/)
"""
import base64
import json
import re
import sys

# --- the fields' explanations ---------------------------------------------

HELP = {
    # uqm_game
    "game.day_index": "Game date: day of the month (1-31).",
    "game.month_index": "Game date: month (1-12).",
    "game.year_index": "Game date: year (the game starts in 2155).",
    "game.tick_count": "Clock ticks left in the current day.",
    "game.day_in_ticks": "Clock ticks per day (depends on hyperspace or "
                         "a solar system).",
    "game.n_events": "How many entries of the event queue are in use.",
    "game.ev_held": "1 while an event taken off the queue is being "
                    "handled (normally 0 in a save).",
    "game.events": "The event queue, soonest first: when each timed "
                   "story event happens.",
    "game.fleet": "The races' fleets: sphere of influence, where it "
                  "is, where it moves, whether allied.",
    "game.state": "The game state flags: everything the story "
                  "remembers (shown in its own section).",
    "game.activity": "What the game was doing (UQM's CurrentActivity): "
                     "the low byte is the activity, the high byte flags.",
    "game.star_index": "Index of the special system the ship is at "
                       "(1 = Sol; 0 = an ordinary star or none).",
    "game.crew_cost": "Starbase price of one crew member (RU).",
    "game.fuel_cost": "Starbase price of one unit of fuel (RU).",
    "game.crew_enlisted": "Crew aboard the flagship.",
    "game.fuel": "Fuel aboard, in 1/100 units (100 = one unit shown).",
    "game.log_x": "Ship position in the universe, logical units "
                  "(0..159735; the starmap shows /16 roughly).",
    "game.log_y": "Ship position in the universe, logical units "
                  "(0..191990).",
    "game.autopilot_x": "Autopilot target on the starmap (-1: none).",
    "game.autopilot_y": "Autopilot target on the starmap (-1: none).",
    "game.hyper_checks": "Hyperspace encounter checks still to make.",
    "game.velocity": "The flagship's velocity (UQM's VELOCITY_DESC).",
    "game.ship_facing": "The flagship's facing + 1 (0: not set).",
    "game.drive_slots": "The flagship's 11 thruster slots.",
    "game.jet_slots": "The flagship's 8 turning jet slots.",
    "game.module_slots": "The flagship's 16 module slots.",
    "game.cur_star": "The star system the ship is in or at (0: none; "
                     "1..502 the star table; 504.. QuasiSpace portals).",
    "game.hyper_entry": "How hyperspace starts: 0 the ship appears, "
                        "1 resume as it was (after the ship's menu).",
    "game.seed": "The random number generator's state.",
    "game.fuel_ticks": "Hyperspace fuel bookkeeping (internal).",
    "game.hyper_dx": "Hyperspace movement bookkeeping (internal).",
    "game.hyper_dy": "Hyperspace movement bookkeeping (internal).",
    "game.hyper_extra": "Hyperspace movement bookkeeping (internal).",
    "game.portal_x": "Where the player's QuasiSpace portal opens.",
    "game.portal_y": "Where the player's QuasiSpace portal opens.",
    "game.hy_facing": "Flagship in hyperspace: facing (resume).",
    "game.hy_status": "Flagship in hyperspace: status (resume).",
    "game.hy_turn_wait": "Flagship in hyperspace: turn delay (resume).",
    "game.hy_thrust_wait": "Flagship in hyperspace: thrust delay "
                           "(resume).",
    "game.hy_special": "Flagship in hyperspace: special (resume).",
    "game.hy_flags": "Flagship in hyperspace: flags (resume).",
    "game.hy_rx": "Flagship in hyperspace: sub-position (resume).",
    "game.hy_ry": "Flagship in hyperspace: sub-position (resume).",
    "game.ip_x": "Ship position inside a solar system.",
    "game.ip_y": "Ship position inside a solar system.",
    "game.ip_planet": "Inside a solar system: 0 outer view, else the "
                      "planet + 1 whose inner system you are in.",
    "game.in_orbit": "0 not in orbit; 1 the planet; 2.. a moon + 2.",
    "game.ship_x": "The flagship's place on the screen (display).",
    "game.ship_y": "The flagship's place on the screen (display).",
    "game.star": "The current star's record (copied from the star "
                 "table; 'Set from star table' fills it).",
    "game.star_rainbow": "Rainbow worlds before this star in the table.",
    "game.star_pre": "The star's name prefix (Alpha, Beta, ...; ASCII).",
    "game.star_name": "The star's name (ASCII, at most 14 letters).",
    "game.n_enc": "How many hyperspace encounters are in use.",
    "game.enc": "The alien fleets met in hyperspace (encounter queue).",
    "game.grp_ref": "Battle groups: the defined groups' reference.",
    "game.grp_def_len": "Battle groups: the defined groups' file length.",
    "game.grp_star": "Battle groups: the star of the random groups "
                     "(65535: none).",
    "game.grp_day": "Battle groups: the random groups expire (day).",
    "game.grp_month": "Battle groups: the random groups expire (month).",
    "game.grp_year": "Battle groups: the random groups expire (year).",
    "game.grp_last_enc": "Battle groups: the last encounter's group.",
    "game.grp_list": "Battle groups: which list is loaded.",
    "game.grp_list_n": "Battle groups: entries in the list.",
    "game.grp_used": "Battle groups: bytes of the pool in use.",
    "game.grp_pool": "Battle groups: the pool's raw bytes (internal).",
    "game.n_escorts": "How many escort ships follow the flagship (0-12).",
    "game.escort_race": "Escorts: race (low 5 bits) and part of the "
                        "captain's name (top 3 bits).",
    "game.escort_crew": "Escorts: crew (low 6 bits) and part of the "
                        "captain's name (top 2 bits).",
    "game.res_units": "Resource units (RU): the money.",
    "game.landers": "Spare planet landers aboard.",
    "game.elements": "Minerals in the cargo holds, by kind.",
    "game.element_mass": "Total mass of the minerals.",
    "game.bio_mass": "Biological data units aboard.",
    "game.module_cost": "Starbase price of each module, in 50 RU "
                        "(0: not for sale yet).",
    "game.comm": "The conversation to hold next (or a special: "
                 "starbase, ship's menu, report, ending).",
    "game.comm_step": "Which part of a starbase visit.",
    "game.comm_resume": "Orbit view state kept over a conversation.",
    "game.taken_star": "The world whose resource nodes were taken: "
                       "its star (0: none).",
    "game.taken_planet": "The world whose nodes were taken: planet.",
    "game.taken_orbit": "The world whose nodes were taken: moon/orbit.",
    "game.taken": "Bit masks of nodes taken on that world: minerals, "
                  "energy, life.",
    "game.ship_name": "The flagship's name (15 letters at most).",
    "game.captain_name": "The captain's name (15 letters at most).",
    # ev64
    "ev.day_index": "Day of the event.",
    "ev.month_index": "Month of the event.",
    "ev.year_index": "Year of the event.",
    "ev.func_index": "Which event happens.",
    # fleet64
    "fleet.actual_strength": "Sphere of influence radius (0: none; "
                             "65535: special).",
    "fleet.known_strength": "The sphere as last seen on the starmap.",
    "fleet.loc_x": "The sphere's centre (starmap x, 0-9999).",
    "fleet.loc_y": "The sphere's centre (starmap y).",
    "fleet.known_x": "The centre as last seen on the starmap.",
    "fleet.known_y": "The centre as last seen on the starmap.",
    "fleet.dest_x": "Where the fleet is moving.",
    "fleet.dest_y": "Where the fleet is moving.",
    "fleet.allied_state": "0 dead (gone), 1 good guy (ally), 2 bad guy.",
    "fleet.days_left": "Days until it reaches its destination.",
    "fleet.growth": "Daily growth of the sphere (signed).",
    "fleet.growth_fract": "Growth bookkeeping (fraction).",
    "fleet.growth_err_term": "Growth bookkeeping (error term).",
    "fleet.func_index": "Event run when it arrives (255: none).",
    # ph_velocity
    "vel.travel_angle": "Direction of travel (0-63; 255: not computed).",
    "vel.vector_w": "Speed per frame, x (whole units).",
    "vel.vector_h": "Speed per frame, y (whole units).",
    "vel.fract_w": "Speed per frame, x (1/32 remainder).",
    "vel.fract_h": "Speed per frame, y (1/32 remainder).",
    "vel.error_w": "Remainder accumulated, x.",
    "vel.error_h": "Remainder accumulated, y.",
    "vel.incr_w": "Step sign and fix, x (internal).",
    "vel.incr_h": "Step sign and fix, y (internal).",
    # star64
    "star.x": "The star on the starmap, x (0-9999).",
    "star.y": "The star on the starmap, y (0-9999).",
    "star.type": "Size (bits 3-4: dwarf, giant, super giant) and colour "
                 "(bits 5-7).",
    "star.index": "Special system (1 = Sol, ...; 0: none).",
    "star.prefix": "Name prefix number (0: none, 1: Alpha, ...).",
    "star.postfix": "The name's number in the name table.",
    # enc64
    "enc.origin_x": "The fleet's home point (starmap units).",
    "enc.origin_y": "The fleet's home point (starmap units).",
    "enc.radius": "How far it roams.",
    "enc.star_x": "Where it is now (starmap units).",
    "enc.star_y": "Where it is now (starmap units).",
    "enc.log_x": "Where it is now (logical units).",
    "enc.log_y": "Where it is now (logical units).",
    "enc.transition_state": "Appearing / leaving animation state.",
    "enc.type": "The race of the fleet.",
    "enc.index": "Ships (low 4 bits); bit 7 one-shot, bit 6 reforming.",
    "enc.crew": "Crew of each of its 7 ships.",
}

# --- the flags ---------------------------------------------------------------

GROUPS = [
    (r"_GRPOFFS\d$", "Battle group offsets (internal)"),
    (r"^DISCUSSED_|^STARBASE_|^MOONBASE|^COLONY|^WILL_DESTROY_BASE|"
     r"^GIVEN_FUEL|^RADIOACTIVES_PROVIDED|^NEW_ALLIANCE|^LANDERS_LOST|"
     r"^CREW_PURCHASED", "Starbase and Earth"),
    (r"_ON_SHIP$|^ARTIFACT|^SHIP_VAULT|^PORTAL_|^ROSY_SPHERE$|"
     r"^AQUA_HELIX$|^SUN_DEVICE$|^TAALO_PROTECTOR$|^UTWIG_BOMB$|"
     r"^SYREEN_SHUTTLE$|^VUX_BEAST$|^TALKING_PET$|^CLEAR_SPINDLE$|"
     r"^BURVIXESE_BROADCASTERS$|^USED_BROADCASTER|^BROADCASTER",
     "Devices and artifacts"),
    (r"LANDER|MINERAL_LOAD|^PLANETARY|^SCANNED_", "Lander and planets"),
    (r"SHOFIXTI|MAIDENS", "Shofixti"),
    (r"SPATHI|PLUTO|LIED_ABOUT", "Spathi"),
    (r"ILWRATH", "Ilwrath"),
    (r"ARILOU|QUASI", "Arilou and QuasiSpace"),
    (r"MELNORME|RAINBOW", "Melnorme"),
    (r"KOHR_AH|URQUAN|SAMATRA|PROBE_|HYPNO|PET_COMPULSION",
     "Ur-Quan and Kohr-Ah"),
    (r"SYREEN", "Syreen"),
    (r"MYCON|SHATTERED|EGG_CASE", "Mycon"),
    (r"ORZ|TAALO|ANDRO", "Orz"),
    (r"VUX|ZEX", "VUX"),
    (r"UTWIG|BOMB|ULTRON", "Utwig and the Bomb"),
    (r"SUPOX", "Supox"),
    (r"UMGAH|TALKING_PET|DNYARRI", "Umgah and the Talking Pet"),
    (r"CHMMR", "Chmmr"),
    (r"YEHAT", "Yehat"),
    (r"PKUNK", "Pkunk"),
    (r"THRADD|HELIX", "Thraddash"),
    (r"DRUUGE|FRAGMENTS", "Druuge"),
    (r"ZOQFOT", "Zoq-Fot-Pik"),
    (r"SLYLANDRO|PLAYER_KNOWS|RECALL", "Slylandro"),
]

NOTES = [
    (r"_GRPOFFS(\d)$", "Byte {0} of a 32-bit offset of this group's ships "
                       "in the group file (internal; 0: not made yet)."),
    (r"_ON_SHIP$", "1: aboard the flagship."),
    (r"^DISCUSSED_", "1: talked over with the Starbase commander."),
    (r"_HOME_VISITS$", "Conversations held at their home world (what "
                       "they say next depends on it)."),
    (r"_VISITS$", "Conversations held so far (what they say next "
                  "depends on it)."),
    (r"STACK", "Which line of a conversation topic comes next."),
    (r"_INFO$", "Which piece of information they give next."),
    (r"^KNOW_|_KNOW_|^PLAYER_KNOWS_", "1: the captain knows this."),
    (r"^MET_", "1: met them."),
    (r"^SCANNED_", "1: scanned from orbit."),
    (r"_KIA$", "1: killed in action."),
    (r"_MANNER$|_HOSTILE$|_DEMEANOR$|_ANGER$", "Their attitude toward the "
                                               "captain."),
    (r"_(MONTH|DAY|YEAR)$", "Part of a date."),
    (r"_MISSION$", "Progress of their mission (story events move it)."),
    (r"_COUNT$", "A counter."),
    (r"_UNPROTECTED$|_UNGUARDED$", "1: no longer guarded."),
]

# notes for the flags UQM leaves unexplained and no name rule covers (a
# plain reading of the name, short)
EXTRA = {
    "SHOFIXTI_RECRUITED": "1: the Shofixti captain joined the alliance.",
    "PLANETARY_LANDING": "1 while the lander is down on a planet.",
    "SPATHI_SHIELDED_SELVES": "1: the Spathi shielded their world and "
                              "hide from the war.",
    "SPATHI_CREATURES_EXAMINED": "1: the creatures the Spathi fear have "
                                 "been examined.",
    "SPATHI_CREATURES_ELIMINATED": "1: those creatures were eliminated.",
    "SPATHI_QUEST": "1: the Spathi gave their quest.",
    "LIED_ABOUT_CREATURES": "How the captain lied to the Spathi about the "
                            "creatures.",
    "SPATHI_PARTY": "1: the Spathi party happened.",
    "LANDER_SHIELDS": "Lander shields bought (one bit each: quakes, "
                      "lightning, hot spots, life).",
    "MELNORME_RESCUE_REFUSED": "1: a Melnorme rescue was refused.",
    "TRADED_WITH_MELNORME": "1: traded with the Melnorme.",
    "WHY_MELNORME_PURPLE": "1: asked why the Melnorme turned purple.",
    "WHY_MELNORME_BLUE": "1: asked why the Melnorme turned blue.",
    "MELNORME_CREDIT0": "Melnorme credit, low byte.",
    "MELNORME_CREDIT1": "Melnorme credit, high byte.",
    "PROBE_MESSAGE_DELIVERED": "1: the probe's message was delivered.",
    "PROBE_ILWRATH_ENCOUNTER": "1: the probe met the Ilwrath.",
    "STARBASE_AVAILABLE": "1: the Earth starbase is on your side (the "
                          "Ur-Quan's base taken over).",
    "STARBASE_VISITED": "1: the starbase has been visited.",
    "RADIOACTIVES_PROVIDED": "1: radioactives were brought to the "
                             "starbase.",
    "LANDERS_LOST": "1: landers have been lost.",
    "GIVEN_FUEL_BEFORE": "1: the starbase has given free fuel.",
    "AWARE_OF_SAMATRA": "1: the captain knows of the Sa-Matra.",
    "YEHAT_CAVALRY_ARRIVED": "1: the Yehat came to help.",
    "URQUAN_MESSED_UP": "1: the Ur-Quan made their mistake.",
    "MOONBASE_DESTROYED": "1: the Ur-Quan moon base was destroyed.",
    "WILL_DESTROY_BASE": "1: the captain promised to destroy the moon "
                         "base.",
    "KOHR_AH_KILLED_ALL": "1: the Kohr-Ah have won (game over).",
    "SYREEN_WANT_PROOF": "1: the Syreen want proof.",
    "PLAYER_HAVING_SEX": "1 during the Syreen scene.",
    "PLAYER_HAD_SEX": "1: the Syreen scene happened.",
    "ATTACKED_DRUUGE": "1: the captain attacked the Druuge.",
    "NEW_ALLIANCE_NAME": "The name chosen for the new alliance.",
    "BURVIXESE_BROADCASTERS": "1: the Burvixese caster was taken.",
    "SHIP_VAULT_UNLOCKED": "1: the ship vault was opened.",
    "KOHR_AH_FRENZY": "1: the Kohr-Ah's frenzy has begun.",
    "KOHR_AH_BYES": "Kohr-Ah farewells said.",
    "ILWRATH_DECEIVED": "1: the Ilwrath were deceived.",
    "FLAGSHIP_CLOAKED": "1: the flagship is cloaked.",
    "MYCON_AMBUSH": "1: the Mycon ambush is set.",
    "PROBE_EXHIBITED_BUG": "1: a Slylandro probe showed its bug.",
    "PLAYER_HYPNOTIZED": "1: the captain was hypnotized.",
    "ZEX_IS_DEAD": "1: Zex is dead.",
    "UTWIG_HAVE_ULTRON": "1: the Utwig have the Ultron back.",
    "ARILOU_CHECKED_UMGAH": "1: the Arilou checked the Umgah.",
    "CHMMR_EMERGING": "1: the Chmmr are emerging.",
    "CHMMR_UNLEASHED": "1: the Chmmr are free.",
    "DRUUGE_DISCLAIMER": "1: the Druuge disclaimer was given.",
    "YEHAT_CIVIL_WAR": "1: the Yehat civil war is on.",
    "YEHAT_ABSORBED_PKUNK": "1: the Yehat absorbed the Pkunk.",
    "THRADD_CULTURE": "Thraddash culture: which era they are in.",
    "MELNORME_FUEL_PROCEDURE": "1: the Melnorme explained fuel trade.",
    "MELNORME_TECH_PROCEDURE": "1: the Melnorme explained tech trade.",
    "MELNORME_INFO_PROCEDURE": "1: the Melnorme explained info trade.",
    "USED_BROADCASTER": "1: the hyperwave caster was used.",
    "BROADCASTER_RESPONSE": "1: someone answered the caster.",
    "IMPROVED_LANDER_SPEED": "1: the lander's speed upgrade bought.",
    "IMPROVED_LANDER_CARGO": "1: the lander's cargo upgrade bought.",
    "IMPROVED_LANDER_SHOT": "1: the lander's gun upgrade bought.",
    "YEHAT_REBEL_TOLD_PKUNK": "1: the rebel Yehat heard of the Pkunk.",
    "YEHAT_ROYALIST_TOLD_PKUNK": "1: the royal Yehat heard of the Pkunk.",
    "LIGHT_MINERAL_LOAD": "Cargo of light minerals (starbase talk).",
    "MEDIUM_MINERAL_LOAD": "Cargo of medium minerals (starbase talk).",
    "HEAVY_MINERAL_LOAD": "Cargo of heavy minerals (starbase talk).",
    "STARBASE_BULLETS0": "Starbase news items heard (bits).",
    "STARBASE_BULLETS1": "Starbase news items heard (bits).",
    "STARBASE_BULLETS2": "Starbase news items heard (bits).",
    "STARBASE_BULLETS3": "Starbase news items heard (bits).",
    "CREW_SOLD_TO_DRUUGE0": "Crew sold to the Druuge (low byte).",
    "CREW_SOLD_TO_DRUUGE1": "Crew sold to the Druuge (high byte).",
    "CREW_PURCHASED0": "Crew bought at the starbase (low byte).",
    "CREW_PURCHASED1": "Crew bought at the starbase (high byte).",
    "URQUAN_PROTECTING_SAMATRA": "1: the Ur-Quan guard the Sa-Matra.",
    "ILWRATH_GODS_SPOKEN": "1: the Ilwrath's gods have spoken (the "
                           "caster trick).",
    "ILWRATH_WORSHIP": "Ilwrath worship state.",
    "ILWRATH_FIGHT_THRADDASH": "1: the Ilwrath fight the Thraddash.",
    "READY_TO_CONFUSE_URQUAN": "1: ready to confuse the Ur-Quan.",
    "MENTIONED_PET_COMPULSION": "1: the Talking Pet's compulsion "
                                "mentioned.",
    "MYCON_RAMBLE": "Which Mycon ramble comes next.",
    "MYCON_INSULTS": "Mycon insults heard.",
    "TALKING_PET_SUGGESTIONS": "Talking Pet suggestions heard.",
    "LEARNED_TALKING_PET": "1: learned about the Talking Pet.",
    "SHIP_TO_COMPEL": "Which ship the Pet is to compel.",
    "ORZ_ANDRO_STATE": "What the Orz said of the Androsynth.",
    "REFUSED_ORZ_ALLIANCE": "1: the Orz alliance was refused.",
    "PKUNK_ON_THE_MOVE": "1: the Pkunk are on the move.",
    "PKUNK_FLEET": "Pkunk fleet state.",
    "PKUNK_MIGRATE": "Pkunk migration state.",
    "PKUNK_RETURN": "1: the Pkunk are returning.",
    "PKUNK_WORRY": "Pkunk worries heard.",
    "PKUNK_WAR": "Pkunk war talk heard.",
    "PKUNK_FORTUNE": "Pkunk fortunes told.",
    "PKUNK_REASONS": "Pkunk reasons heard.",
    "PKUNK_SWITCH": "1: the Pkunk switched sides.",
    "PKUNK_SENSE_VICTOR": "1: the Pkunk sense the victor.",
    "PKUNK_DONE_WAR": "1: the Pkunk war talk is done.",
    "KOHR_AH_REASONS": "Kohr-Ah reasons heard.",
    "KOHR_AH_PLEAD": "Kohr-Ah pleas heard.",
    "KOHR_AH_SENSES_EVIL": "1: the Kohr-Ah sense evil.",
    "URQUAN_SENSES_EVIL": "1: the Ur-Quan sense evil.",
    "SLYLANDRO_PROBE_THREAT": "Slylandro probe threats heard.",
    "SLYLANDRO_PROBE_WRONG": "Slylandro probe talk: wrong answers.",
    "SLYLANDRO_PROBE_ID": "Slylandro probe identification talk.",
    "SLYLANDRO_PROBE_EXIT": "Slylandro probe farewells.",
    "SLYLANDRO_MULTIPLIER": "How the Slylandro probes multiply.",
    "UMGAH_EVIL_BLOBBIES": "1: the Umgah are hostile blobs.",
    "UMGAH_MENTIONED_TRICKS": "1: the Umgah mentioned their tricks.",
    "THRADD_INTRO": "Thraddash introductions.",
    "THRADD_BODY_LEVEL": "Thraddash body count level.",
    "ARILOU_HINTS": "Arilou hints heard.",
    "DRUUGE_SALVAGE": "Druuge salvage talk.",
    "FRAGMENTS_BOUGHT": "Rosy sphere / fragments bought from the Druuge.",
    "NO_YEHAT_ALLY_HOME": "1: the Yehat refused alliance at home.",
    "NO_YEHAT_HELP_HOME": "1: the Yehat refused help at home.",
    "NO_YEHAT_ALLY_SPACE": "1: the Yehat refused alliance in space.",
    "NO_YEHAT_HELP_SPACE": "1: the Yehat refused help in space.",
    "SUPOX_WAR_NEWS": "Supox war news heard.",
    "SUPOX_ULTRON_HELP": "1: the Supox help with the Ultron.",
    "UTWIG_WAR_NEWS": "Utwig war news heard.",
    "BATTLE_PLANET": "The planet a battle is fought over.",
    "ESCAPE_COUNTER": "Escapes from battle counted.",
    "REFUSED_ULTRON_AT_BOMB": "1: the Ultron refused at the bomb.",
    "NO_TRICK_AT_SUN": "1: no trick at the sun device.",
}

ARTIFACT_PLACE = "1: taken from where it was found (see the _ON_SHIP flag)."


def flags(state_h, globdata):
    defs = dict(re.findall(r"^#define (\w+)\s+(\d+)\s*$",
                           open(state_h).read(), re.M))
    names = [n for n in defs if "END_" + n in defs]
    names.sort(key=lambda n: int(defs[n]))
    # UQM's comments: after a flag, more indented than a section's
    text = open(globdata).read()
    body = text[text.index("START_GAME_STATE\n"):]
    body = body[:body.index("END_GAME_STATE")]
    notes, cur = {}, None
    lines = body.split("\n")
    i = 0
    while i < len(lines):
        ln = lines[i]
        m = re.match(r"\s*ADD_GAME_STATE \((\w+), *(\d+)\)\s*(/\*(.*)\*/)?",
                     ln)
        if m:
            cur = m.group(1)
            if m.group(4):
                notes[cur] = m.group(4).strip()
            i += 1
            continue
        m = re.match(r"(\t*)/\*(.*)", ln)
        if m:
            raw = [m.group(2)]
            while "*/" not in raw[-1]:
                i += 1
                raw.append(lines[i])
            raw[-1] = raw[-1][:raw[-1].index("*/")]
            com = [raw[0]] + [r.strip().lstrip("*") for r in raw[1:]]
            t = " ".join(c.strip() for c in com if c.strip())
            if len(m.group(1)) >= 3 and cur:
                notes[cur] = (notes.get(cur, "") + " " + t).strip()
        i += 1
    out = []
    uqm_order = re.findall(r"ADD_GAME_STATE \((\w+),", body)
    if uqm_order != names:
        sys.exit("mksvlayout: data/state64.h's flags are not UQM's")
    for n in names:
        start, end = int(defs[n]), int(defs["END_" + n])
        group = next((g for p, g in GROUPS if re.search(p, n)), "Other")
        note = notes.get(n) or EXTRA.get(n)
        if not note:
            for p, t in NOTES:
                m = re.search(p, n)
                if m:
                    note = t.format(*m.groups())
                    break
        if not note and n + "_ON_SHIP" in defs:
            note = ARTIFACT_PLACE
        out.append([n, start, end - start + 1, group, note or ""])
    return out


# --- the values' names -------------------------------------------------------

def c_strings(path, var):
    text = open(path).read()
    m = re.search(re.escape(var) + r"\[[^]]*\]\s*=\s*\{(.*?)\};", text, re.S)
    return re.findall(r'"([^"]*)"', m.group(1))


def defines(path, pat):
    return [(m.group(1), int(m.group(2))) for m in
            re.finditer(r"^#define (%s)\s+(\d+)\b" % pat, open(path).read(),
                        re.M)]


def names():
    races = c_strings("data/fleet64.h", "fleet_name")
    races[22] = "Yehat Rebel"
    races[23] = "Ur-Quan Drone (Sa-Matra)"
    pieces = c_strings("game/sbovl64.c", "piece_name")
    elements = c_strings("game/menuovl64.c", "element_name")
    t = open("game/gstate64.h").read()
    t = t[t.index("/* the events (gameev.h) */"):t.index("#define NUM_EVENTS")]
    events = [n for n, v in sorted(((m.group(1), int(m.group(2))) for m in
              re.finditer(r"^#define (\w+)\s+(\d+)", t, re.M)),
              key=lambda x: x[1])]
    convs = [n.replace("_CONVERSATION", "") for n, v in
             sorted(defines("data/plan64.h", r"[A-Z_]+_CONVERSATION"),
                    key=lambda x: x[1])]
    prgs = {v: n.replace("PRG_ID_", "") for n, v in
            defines("game/res64.h", r"PRG_ID_[A-Z]+") if n != "PRG_ID_COUNT"}
    specials = {v: n for n, v in defines(
        "data/stars64.h", r"[A-Z0-9_]+_DEFINED")}
    if len(races) != 24 or len(pieces) != 20 or len(elements) != 8 \
            or len(events) != 18 or len(convs) != 27:
        sys.exit("mksvlayout: names: %d races, %d modules, %d elements, "
                 "%d events, %d conversations" % (len(races), len(pieces),
                 len(elements), len(events), len(convs)))
    return {"races": races, "modules": pieces, "elements": elements,
            "events": events, "conversations": convs, "programs": prgs,
            "specials": specials}


def main():
    layout_json, globdata, out = sys.argv[1:4]
    lay = json.load(open(layout_json))
    for lst in ("game", "ev", "fleet", "vel", "star", "enc"):
        for f in lay[lst]["fields"]:
            key = lst + "." + f["name"]
            if key not in HELP:
                sys.exit("mksvlayout: no explanation for %s" % key)
            f["help"] = HELP[key]
    lay["flags"] = flags("data/state64.h", globdata)
    lay["names"] = names()
    lay["templates"] = {}
    for arg in sys.argv[4:]:
        name, path = arg.split("=", 1)
        lay["templates"][name] = base64.b64encode(
            open(path, "rb").read()).decode()
    with open(out, "w") as f:
        f.write("/* savedit/layout.js: a saved game's layout and names, "
                "made by\n * tools/mksvlayout.py from the port's sources "
                "(make savedit): do not\n * edit. */\n")
        f.write("var SAVEDIT_LAYOUT = ")
        json.dump(lay, f, separators=(",", ":"))
        f.write(";\nif (typeof module !== \"undefined\")\n"
                "    module.exports = SAVEDIT_LAYOUT;\n")
    print("mksvlayout: %d fields, %d flags, %d stars, %d templates -> %s"
          % (sum(len(lay[k]["fields"]) for k in
                 ("game", "ev", "fleet", "vel", "star", "enc")),
             len(lay["flags"]), len(lay["stars"]), len(lay["templates"]),
             out))


if __name__ == "__main__":
    main()
