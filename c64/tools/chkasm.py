#!/usr/bin/env python3
"""chkasm.py - check the assembler's copies of C constants (make chkasm).

The 6502 files (game/*.s, game/races/*.s) name struct offsets, sizes, enum values and
flags as constants ("E_X = 19").  Each must equal the C (cc65's layout
on the C64, not the host's):

  - every "NAME = value" line with a plain number in game/*.s is looked
    up in TABLE below (by "file:NAME" first, then "NAME");
  - a C expression is checked by compiling a file of
    typedef char chk[1 / !((expr) - value)] with cc65 -t c64 (division
    by zero on a mismatch; cc65 takes no comparison as a constant);
  - "=FILE:MACRO" compares with a #define in a .c file (not a header);
  - None: a constant of the assembler's own (hardware, local).

A constant that is in no list fails too: add it, so the table stays
complete.  Exit status 1 on any mismatch.
"""
import glob
import os
import re
import subprocess
import sys
import tempfile

E = "offsetof (b64_element, %s)"
S = "offsetof (b64_ship, %s)"
D = "offsetof (b64_ship_desc, %s)"
B = "offsetof (b64_battle, %s)"
V = "offsetof (ph_velocity, %s)"
EV = "offsetof (b64_element, vel) + offsetof (ph_velocity, %s)"

TABLE = {
    # ORBIT's turning planet (game/orbsph64.h, data/sphere64.h)
    "orbrend_c64.s:SPR": "ORB_SPR", "orbrend_c64.s:P0": "ORB_P0",
    "orbrend_c64.s:P1": "ORB_P1", "orbrend_c64.s:P2": "ORB_P2",
    "orbrend_c64.s:P3": "ORB_P3", "orbrend_c64.s:MSK": "ORB_MSK",
    "orbrend_c64.s:DST": "ORB_DST", "orbrend_c64.s:RT": "ORB_RENDT",
    "topo_c64.s:ORB_ACC": "ORB_ACC", "topo_c64.s:ORB_FLT": "ORB_FLT",
    "topo_c64.s:ORB_PACKED": "ORB_PACKED",
    "orbrend_c64.s:NROWS": "SPH_SY", "orbrend_c64.s:SPLIT": "21 - SPH_OY",
    "orbrend_c64.s:HW": "ORB_HW", "orbrend_c64.s:PTRS": "ORB_SPR - 8",
    "orbrend_c64.s:BLOCK": "ORB_BLOCK",
    "orbsphr_c64.s:ORB_P0": "ORB_P0", "orbsphr_c64.s:ORB_P1": "ORB_P1",
    "orbsphr_c64.s:ORB_P2": "ORB_P2", "orbsphr_c64.s:ORB_P3": "ORB_P3",
    "orbsphr_c64.s:ORB_MSK": "ORB_MSK", "orbsphr_c64.s:ORB_DST": "ORB_DST",
    "orbsphr_c64.s:NONE": "SPH_LON_NONE", "orbsphr_c64.s:HW": "ORB_HW",
    "orbsphr_c64.s:ROW": "ORB_ROW", "orbsphr_c64.s:HROW": "ORB_HROW",
    "orbtick_c64.s:ORB_REND": "ORB_REND",
    # b64_element
    "E_TYPE": E % "type", "E_SIDE": E % "side", "E_FLAGS": E % "flags",
    "W_FLAGS": E % "flags", "E_RADIUS": E % "radius", "E_ANGLE": E % "angle",
    "E_SHAPE": E % "shape", "E_COLOR": E % "color", "E_AUX": E % "aux",
    "W_AUX": E % "aux", "E_PX": E % "px", "EL_PX": E % "px", "E_PY": E % "py",
    "E_LIFE": E % "life", "W_LIFE": E % "life", "E_X": E % "x", "E_Y": E % "y",
    "E_VEL": E % "vel",
    "E_VECTOR_W": EV % "vector_w", "E_VECTOR_H": EV % "vector_h",
    "E_FRACT_W": EV % "fract_w", "E_FRACT_H": EV % "fract_h",
    "E_ERROR_W": EV % "error_w", "E_ERROR_H": EV % "error_h",
    "E_INCR_W": EV % "incr_w", "E_INCR_H": EV % "incr_h",
    "EL_SIZE": "sizeof (b64_element)", "MAX_EL": "B64_MAX_ELEMENTS",
    # ph_velocity
    "V_TRAVEL": V % "travel_angle", "V_VEC_W": V % "vector_w",
    "V_FRACT_W": V % "fract_w", "V_ERR_W": V % "error_w",
    "V_INCR_W": V % "incr_w", "V_SIZE": "sizeof (ph_velocity)",
    "VEL_SIZE": "sizeof (ph_velocity)",
    # b64_ship (several files use their own prefix)
    "SHIP_SIZE": "sizeof (b64_ship)",
    "S_TYPE": S % "type", "S_ELEM": S % "elem", "S_ELEM_T": S % "elem",
    "S_ACTIVE": S % "active", "S_ACTIVE_W": S % "active",
    "A_ACTIVE": S % "active", "P_ACTIVE": S % "active",
    "S_CREW": S % "crew", "S_ENERGY": S % "energy", "S_ENERGY_P": S % "energy",
    "P_ENERGY": S % "energy",
    "S_FACING": S % "facing", "S_FACING_T": S % "facing", "A_FACING": S % "facing",
    "S_STATUS": S % "status", "S_STATUS_T": S % "status", "P_STATUS": S % "status",
    "P_PREV": S % "prev_input", "S_ECNT": S % "energy_counter",
    "P_WCNT": S % "weapon_counter", "P_SCNT": S % "special_counter",
    "S_TURNW": S % "turn_wait", "S_THRUSTW": S % "thrust_wait",
    "S_SHIELD": S % "shield", "P_SHIELD": S % "shield",
    "S_CLOAKED": S % "cloaked", "P_CLOAKED": S % "cloaked",
    "S_GLORY": S % "glory",
    "S_HYPER": S % "hyper", "S_HYPER_W": S % "hyper", "A_HYPER": S % "hyper",
    "S_BOOM": S % "boom", "S_BOOM_W": S % "boom", "A_BOOM": S % "boom",
    "WARP_LIFE": "WARP_LIFE", "WARP_STEP": "WARP_STEP",
    "S_FLEE": S % "flee",
    "P_BOOM": S % "boom",
    "S_FLEETCNT": S % "fleet_count", "S_FLEETNXT": S % "fleet_next",
    # b64_ship_desc
    "D_MAXEN": D % "max_energy", "D_REGEN": D % "energy_regen",
    "D_EWAIT": D % "energy_wait", "D_MAXT": D % "max_thrust",
    "D_INC": D % "thrust_inc", "D_TURNW": D % "turn_wait",
    "D_THRUSTW": D % "thrust_wait", "PD_WWAIT": D % "weapon_wait",
    "PD_SWAIT": D % "special_wait", "PD_WCOST": D % "weapon_cost",
    "PD_SCOST": D % "special_cost", "D_FLAGS": D % "flags",
    # b64_battle
    "SHIPS": B % "ship", "B_PLANET": B % "planet", "B_SFX": B % "sfx",
    "B_FRAME": B % "frame", "B_SEED": B % "seed",
    "EN_SHIPS": B % "ship", "EN_SIZE": "sizeof (b64_ship)", "EN_ELEM": S % "elem",
    "EN_ACTIVE": S % "active", "EN_HYPER": S % "hyper", "EN_BOOM": S % "boom", "B_LINE": B % "line", "B_NLINES": B % "num_lines",
    # race64.h
    "O_TICK": "offsetof (b64_race_ops, tick)",
    "RACE_SLOT1": "RACE_SLOT1",
    # element types, shapes, flags
    "EL_FREE": "EL_FREE", "EL_SHIP": "EL_SHIP", "EL_PLANET": "EL_PLANET",
    "EL_ASTEROID": "EL_ASTEROID", "EL_WEAPON": "EL_WEAPON",
    "EL_FIGHTER": "EL_FIGHTER", "EL_BLAST": "EL_BLAST",
    "T_WEAPON": "EL_WEAPON", "T_FIGHTER": "EL_FIGHTER",
    "SH_ASTEROID": "SH_ASTEROID", "NUM_SHAPES": "SH_BLAST + 1",
    "EF_FINITE": "EF_FINITE",
    "WP_FLAGS": "EF_HOMING | EF_FADE | EF_ACCEL | EF_RACE",
    "WP_MASK": "(1 << EL_WEAPON) | (1 << EL_FIGHTER)",
    "DRAW_MASK": "(1 << EL_ASTEROID) | (1 << EL_WEAPON) | (1 << EL_FIGHTER)"
                 " | (1 << EL_BLAST)",
    "ASTEROID_SPIN": "2 * B64_ASTEROID_FRAMES",
    "SS_AT_MAX": "SS_AT_MAX", "SS_IN_GRAVITY": "SS_IN_GRAVITY",
    "TS_AT_MAX": "SS_AT_MAX", "TS_BEYOND": "SS_BEYOND_MAX",
    "TS_GRAV": "SS_IN_GRAVITY",
    "math_c64.s:IN_LEFT": "B64_LEFT", "math_c64.s:IN_RIGHT": "B64_RIGHT",
    "IN_THRUST": "B64_THRUST", "IN_WEAPON": "B64_WEAPON",
    "IN_SPECIAL": "B64_SPECIAL",
    "keys_c64.s:IN_UP": "IN_UP", "keys_c64.s:IN_DOWN": "IN_DOWN",
    "keys_c64.s:IN_LEFT": "IN_LEFT", "keys_c64.s:IN_RIGHT": "IN_RIGHT",
    "keys_c64.s:IN_FIRE": "IN_FIRE",
    "SFX_FIRE0": "SFX_FIRE0", "SFX_FIRE1": "SFX_FIRE1", "SFX_HIT": "SFX_HIT",
    "SFX_BOOM": "SFX_BOOM", "SFX_SPEC": "SFX_SPECIAL",
    "SFX_DIE0": "SFX_DIE0", "SFX_DIE1": "SFX_DIE0 * 2",
    "SFX_SPEC1": "SFX_SPEC1",
    # sizes and the arena
    "ARENA_H": "B64_ARENA_H", "WORLD_H": "B64_WORLD_H",
    "FRAMES_PER_STEP": "GAME_FRAMES_PER_STEP",
    # colours (render64.h)
    "COL_WHITE": "C_WHITE", "COL_YELLOW": "C_YELLOW", "COL_ORANGE": "C_ORANGE",
    "COL_BLACK": "C_BLACK", "COL_LTBLUE": "C_LTBLUE",
    "CH_BAR0": "CH_BAR0",
    # #defines inside render64.c
    "SPR_BOOM_BLOCK": "=render64.c:SPR_BOOM_BLOCK",
    # the race files (game/races/*_c64.s)
    "androsynth_c64.s:E_TRACK": E % "track_wait",
    "androsynth_c64.s:TRACK_WAIT": "=races/androsynth.c:TRACK_WAIT",
    "chmmr_c64.s:E_HP": E % "hit_points", "perf_c64.s:E_HP": E % "hit_points",
    "chmmr_c64.s:RANGE": "=races/chmmr.c:DEFENSE_RANGE",
    "AST_BLOCK": "=render64.c:SPR_AST_BLOCK",
    "PIC_TOP": "=render64.c:PIC_TOP",
    "PIC_DESC": "=render64.c:PIC_DESC",
    "pic_c64.s:SCREEN_A": "R64_SCREEN_A",
    "HUD_COL": "=render64.c:HUD_COL",
    "DYN_FIRST": "=render64.c:DYN_FIRST",
    "DYN_PER_BUFFER": "=render64.c:DYN_PER_BUFFER",
    "DIGI_BUF": "=render64.c:DIGI_BUF",
    "digi_c64.s:SLOT0": "RACE_SLOT0", "digi_c64.s:SLOT1": "RACE_SLOT1",
    "TAIL_OFF": "RACE_TAIL_OFFSET",
    # the resident block (res64.h): res_c64.s and boot_c64.s
    "RES_BASE": "RES_BASE", "RES_STATE": "RES_STATE", "RES_END": "RES_END",
    "RES_LOW": "RES_LOW",              # (UQM64's; MELEE64's is RES_BASE)
    "RS_DEVICE": "offsetof (res_state, device)",
    "RS_NEXT": "offsetof (res_state, next)",
    "RS_PREV": "offsetof (res_state, prev)",
    "RS_SWITCHES": "offsetof (res_state, switches)",
    "RS_SW_TIME": "offsetof (res_state, sw_time)",
    "RS_FAST": "offsetof (res_state, fast)",
    "PRG_ID_COUNT": "PRG_ID_COUNT",
    "RES_MAGIC0": "RES_MAGIC0", "RES_MAGIC1": "RES_MAGIC1",
    # the hires bitmap and the starmap (bitmap64.h, starmap64.h): bm_c64.s
    "BM_BITMAP": "(unsigned) BM_BITMAP", "BM_SCREEN": "(unsigned) BM_SCREEN",
    "MAP_H": "BM_MAP_H", "PRIO_STAR": "SM_PRIO_STAR",
    "TINY_FIRST": "TINY_FIRST", "TINY_LAST": "TINY_LAST",
    "TINY_HEIGHT": "TINY_HEIGHT",
    # hyperspace (hyper64.h, hyrender64.h, hyrender64.c): hy_c64.s,
    # hyr_c64.s
    "HY_MAX_RADAR": "HY_MAX_RADAR", "STAR_SIZE": "sizeof (star64)",
    "RW": "HR_RADAR_W * 4", "RH": "RADAR_HEIGHT", "RR": "HR_RADAR_H * 8",
    # rand_c64.s: TFB_Random's step, gstate64.c's
    "rand_c64.s:Q": "=gstate64.c:RAND_Q",
    "rand_c64.s:RA": "=gstate64.c:RAND_A",
    "rand_c64.s:RR": "=gstate64.c:RAND_R",
    "NDOTS": "=hyrender64.c:NDOTS", "NEAR": "=hyrender64.c:NEAR",
    "MID": "=hyrender64.c:MID",
    "DOT_WH": "HR_PLAY_W", "DOT_HH": "HR_PLAY_H", "HR_DOT": "HR_DOT",
    "HR_RADAR_COL": "HR_RADAR_COL", "HR_RADAR_ROW": "HR_RADAR_ROW",
    "HR_RADAR_WC": "HR_RADAR_W", "HR_RADAR_HC": "HR_RADAR_H",
    "HV_MSB": "offsetof (hr_vic, msb)", "HV_ON": "offsetof (hr_vic, on)",
    "HV_PTR": "offsetof (hr_vic, ptr)", "HV_COL": "offsetof (hr_vic, col)",
    "HV_EXPX": "offsetof (hr_vic, expx)",
    "HV_EXPY": "offsetof (hr_vic, expy)", "HV_MC": "offsetof (hr_vic, mc)",
    "HV_PRIO": "offsetof (hr_vic, prio)", "HV_BG": "offsetof (hr_vic, bg)",
    "HR_PLAY_WC": "HR_PLAY_COLS", "PLAY_CY": "HR_PLAY_H / 2",
    "RES_GAME": "RES_GAME", "MAX_Y_U": "MAX_Y_UNIVERSE",
    "RES_JMP_LOAD": "RES_JMP_LOAD", "RES_JMP_SWITCH": "RES_JMP_SWITCH",
    "SX_R": "XOFFS / NUM_RADAR_SCREENS", "SY_R": "YOFFS / NUM_RADAR_SCREENS",
    "hy_c64.s:P_COL": "=hyrender64.c:P_COL",
    "hy_c64.s:P_X": "=hyrender64.c:P_X", "hy_c64.s:P_Y": "=hyrender64.c:P_Y",
    # SOLARSYS's panel picture (the file spnl)
    "sspanel_c64.s:PN_CY": "PN_CY", "sspanel_c64.s:PANEL_X": "SSR_PANEL_X",
    "UG_DRIVE": "offsetof (uqm_game, drive_slots)",
    "UG_JET": "offsetof (uqm_game, jet_slots)",
    "UG_MODULE": "offsetof (uqm_game, module_slots)",
    "UG_NESC": "offsetof (uqm_game, n_escorts)",
    "UG_ESCRACE": "offsetof (uqm_game, escort_race)",
    "UG_FUEL": "offsetof (uqm_game, fuel)",
    "UG_CREW": "offsetof (uqm_game, crew_enlisted)",
    "UG_LANDERS": "offsetof (uqm_game, landers)",
    "ssr_c64.s:MAX_LANDERS": "MAX_LANDERS",
    "ssr_c64.s:PN_CY": "PN_CY", "ssr_c64.s:PN_X": "PN_X",
    "ssr_c64.s:C_LAND": "C_WHITE << 4 | C_BLACK",
    "sspanel_c64.s:N_DRIVE": "NUM_DRIVE_SLOTS",
    "sspanel_c64.s:N_JET": "NUM_JET_SLOTS",
    "sspanel_c64.s:N_MODULE": "NUM_MODULE_SLOTS",
    "sspanel_c64.s:P_THRUSTER": "FUSION_THRUSTER",
    "sspanel_c64.s:P_JETS": "TURNING_JETS",
    "sspanel_c64.s:P_EMPTY": "EMPTY_SLOT",
    "sspanel_c64.s:MAX_ESC": "MAX_BUILT_SHIPS",
    "sspanel_c64.s:C_DGREY_BG": "C_WHITE << 4 | C_DGREY",
    "UG_LOG_X": "offsetof (uqm_game, log_x)",
    "UG_LOG_Y": "offsetof (uqm_game, log_y)",
    # the lander's screen (lnddraw64.h): lnd_c64.s
    "LD_CL_N": "LD_CL_N", "LD_CL_DEF": "LD_CL_DEF",
    "lnd_c64.s:COLS": "LD_COLS", "lnd_c64.s:ROWS": "LD_ROWS",
    "VIEW_ROWS": "LD_VIEW_ROWS",
    "OBJ_SIZE": "sizeof (lnd_obj)", "MAX_OBJ": "LND_MAX_OBJ",
    "LND_X": "offsetof (lnd_state, x)", "lnd_c64.s:LND_W": "LND_W",
    "L_GONE": "offsetof (lnd_state, node_gone)",
    "W_N_NODES": "offsetof (lnd_world, n_nodes)",
    "W_NODE": "offsetof (lnd_world, node)", "N_SIZE": "sizeof (lnd_node)",
    "N_SCAN": "offsetof (lnd_node, scan_n)", "N_X": "offsetof (lnd_node, x)",
    "N_Y": "offsetof (lnd_node, y)", "ENERGY_SCAN": "ENERGY_SCAN",
    "lndfind_c64.s:COLS": "LD_COLS", "lndfind_c64.s:ROWS": "LD_ROWS",
    "LD_NODE": "LD_NODE", "LD_NODE_N": "LD_NODE_N",
    "lnd_c64.s:MAP_WIDTH": "MAP_WIDTH",
    "lnd_c64.s:BIOLOGICAL_SCAN": "BIOLOGICAL_SCAN",
    "MAX_NODES": "LND_MAX_NODES",
    "O_X": "offsetof (lnd_obj, x)", "O_Y": "offsetof (lnd_obj, y)",
    "O_VEL": "offsetof (lnd_obj, vel)",
    "lnd_c64.s:V_VEC_H": V % "vector_h",
    "lnd_c64.s:VELOCITY_SCALE": "VELOCITY_SCALE",
    # the sprites (main_lander.c, data/lander64.h): lnd_c64.s
    "lnd_c64.s:L_Y": "offsetof (lnd_state, y)",
    "lnd_c64.s:L_OFFSET": "offsetof (lnd_state, offset)",
    "lnd_c64.s:L_FACING": "offsetof (lnd_state, facing)",
    "lnd_c64.s:L_CREW": "offsetof (lnd_state, crew)",
    "lnd_c64.s:L_SHIELD": "offsetof (lnd_state, shield_hit)",
    "lnd_c64.s:L_DAMAGE": "offsetof (lnd_state, damage)",
    "lnd_c64.s:O_KIND": "offsetof (lnd_obj, kind)",
    "lnd_c64.s:O_FLAGS": "offsetof (lnd_obj, flags)",
    "lnd_c64.s:O_NEXT": "offsetof (lnd_obj, next)",
    "lnd_c64.s:O_HP": "offsetof (lnd_obj, hit_points)",
    "lnd_c64.s:O_FACING": "offsetof (lnd_obj, facing)",
    "lnd_c64.s:O_FRAME": "offsetof (lnd_obj, frame)",
    "lnd_c64.s:O_FLASH": "offsetof (lnd_obj, flash)",
    "lnd_c64.s:O_TYPE": "offsetof (lnd_obj, type)",
    "lnd_c64.s:LND_NONE": "LND_NONE",
    "lnd_c64.s:LF_GONE": "LF_GONE",
    "lnd_c64.s:LK_LIFE": "LK_LIFE",
    "lnd_c64.s:LK_SHOT": "LK_SHOT",
    "lnd_c64.s:LK_QUAKE": "LK_QUAKE",
    "lnd_c64.s:LK_LAVA": "LK_LAVA",
    "lnd_c64.s:LK_LIGHTNING": "LK_LIGHTNING",
    "lnd_c64.s:LK_EXPLOSION": "LK_EXPLOSION",
    "lnd_c64.s:LND_EXPL_FRAME": "LND_EXPL_FRAME",
    "lnd_c64.s:LS_LANDER": "LS_LANDER",
    "lnd_c64.s:LS_LANDER_AX": "LS_LANDER_AX",
    "lnd_c64.s:LS_LANDER_AY": "LS_LANDER_AY",
    "lnd_c64.s:LS_SHOT": "LS_SHOT",
    "lnd_c64.s:LS_SHOT_AX": "LS_SHOT_AX",
    "lnd_c64.s:LS_SHOT_AY": "LS_SHOT_AY",
    "lnd_c64.s:LS_EXPL": "LS_EXPL",
    "lnd_c64.s:LS_EXPL_AX": "LS_EXPL_AX",
    "lnd_c64.s:LS_EXPL_AY": "LS_EXPL_AY",
    "lnd_c64.s:LS_QUAKE": "LS_QUAKE",
    "lnd_c64.s:LS_QUAKE_AX": "LS_QUAKE_AX",
    "lnd_c64.s:LS_QUAKE_AY": "LS_QUAKE_AY",
    "lnd_c64.s:LS_LIGHT": "LS_LIGHT",
    "lnd_c64.s:LS_LIGHT_AX": "LS_LIGHT_AX",
    "lnd_c64.s:LS_LIGHT_AY": "LS_LIGHT_AY",
    "lnd_c64.s:LS_CAN": "LS_CAN",
    "lnd_c64.s:LS_CAN_AX": "LS_CAN_AX",
    "lnd_c64.s:LS_CAN_AY": "LS_CAN_AY",
    "lnd_c64.s:LS_COUNT": "LS_COUNT",
    "lnd_c64.s:SPR_PTR": "=main_lander.c:SPR_PTR",
    "lnd_c64.s:LANDER_SX": "=main_lander.c:LANDER_SX",
    "lnd_c64.s:LANDER_LINE": "=main_lander.c:LANDER_LINE",
    "lnd_c64.s:SP_TOP": "=main_lander.c:TOP_LINE",
    "lnd_c64.s:SP_LAST": "=main_lander.c:LAST_LINE",
    "UG_SEED": "offsetof (uqm_game, seed)",
    # the surface's rows (topo64.c): topo_c64.s
    "topo_c64.s:W": "MAP_WIDTH", "topo_c64.s:H": "MAP_HEIGHT",
    "topo_c64.s:ACC_LO": "0xC000u + TOPO_WORK_A",   # (main_lander.c TOPO_B)
    "topo_c64.s:DITHER": "1 << (6 - 3)", "topo_c64.s:NONE": "=topo64.c:NONE",
    # the IP groups' icons (ipdraw64.h): ssr_c64.s
    "ssr_c64.s:SSR_X0": "SSR_X0", "ssr_c64.s:SS_W": "SS_W",
    "ssr_c64.s:FAR": "=ss64.c:FAR", "ssr_c64.s:BM_HEIGHT": "BM_HEIGHT",
    # the star background's pieces (ssr64.c): ssr_c64.s
    "ssr_c64.s:IPF_JUNK": "IPF_JUNK", "ssr_c64.s:SS_H": "SS_H",
    "ssr_c64.s:C_DGREY": "C_DGREY", "ssr_c64.s:C_GREY": "C_GREY",
}

# the assembler's own: hardware addresses, opcodes, local tuning
OWN = set("""BEQ_PAGE BNE_LAST CHARSET COLRAM CIA_PA CIA_PB CRA2 ICR2 NMIVEC VOL
V3AD V3CTRL V3FHI V3FLO V3PWHI V3PWLO V3SR SID SAVE RESTOR SETLFS SETMSG
SETNAM LOAD READST OPEN CLOSE CHKIN CHKOUT CLRCHN CHRIN lst
STACK_TOP RASTER_LINE MAX_LAG FLIP_TOP HDR GRAV_BOX AST_FIRST
AST_END NUM_SPR STALE ptr zdst zsrc src dst cp lenlo lenhi bitbuf
CHROUT LISTEN SECOND CIOUT UNLSN TALK TKSA ACPTR UNTLK STATUS K_LEN K_SA
K_DEV K_NAME K_ADDR UNP_STREAM UNP_SEGS fptr facc fhdr faon faoff feof fstart
DRV_BASE FL_ENTRY FL_SIG FL_NAME VIA1_PB VIA1_PA VIA1_IER JOB0 JOB0_T JOB0_S
BUF0 HDR_ID DISK_ID JOB_READ JOB_SEEK OK ID_MISMATCH BUSY ATNA
RETRIES DRIVE PORT CIA_ICR ICR_FLAG ATN_NOTE STROBE OK_BELOW DIR_T DIR_S
ALO AHI RES_PRGS pbx pby pty psx psy pts SCREEN COLOR TOP_LINE SPLIT_LINE
PANEL_LINE LINE_TEXT LINE_BOTTOM D018_BMP D018_TEXT BITMAP PIC_SCR COLOUR
LEFT0 LEFT1 CA CB CHALF CNEXT CSPAN F_X0 F_X1L F_X1H F_G0 F_R0 F_Q0 F_G1
F_R1 F_Q1 F_FL NFLD FL81 rptr rcnt ffix fbuf lit CMAX CKEEP CODE_END CHLO CHHI CTRK CSEC
HSEED TOP_END OV_R2 OV_XL OV_XH OV_SA OV_SB OV_A1 OV_B1 OV_T OV_RX OV_SM
OV_C OV_N OV_Q OV_RA OV_RB OV_SIZE BMP SCR LS_LINE LS_CLINE LS_GREY LS_LEN
LS_COL MAXPC ROW""".split())
# (topo_c64.s's fault and crater layouts are topo64.c's own: fault_put,
# its struct crater; checked by make vice-lander's map)

HEADERS = """#include <stddef.h>
#include "game/physics64.h"
#include "game/battle64.h"
#include "game/ships64.h"
#include "game/race64.h"
#include "game/input64.h"
#include "game/render64.h"
#include "game/game64.h"
#include "game/res64.h"
#include "data/font64.h"
#include "game/bitmap64.h"
#include "game/starmap64.h"
#include "data/tiny64.h"
#include "data/stars64.h"
#include "game/gstate64.h"
#include "game/hyper64.h"
#include "game/hyrender64.h"
#include "game/lnddraw64.h"
#include "game/topo64.h"
#include "data/lander64.h"
#include "game/ipdraw64.h"
#include "game/ss64.h"
#include "game/orbsph64.h"
#include "game/sis64.h"
#include "data/sphere64.h"
"""


def number(v):
    v = v.strip()
    if re.fullmatch(r"\$[0-9A-Fa-f]+", v):
        return int(v[1:], 16)
    if re.fullmatch(r"[0-9]+", v):
        return int(v)
    if re.fullmatch(r"[0-9]+ *\+ *[0-9]+", v):
        return sum(int(x) for x in v.split("+"))
    if re.fullmatch(r"(\$[0-9A-Fa-f]+ *\| *)*\$[0-9A-Fa-f]+", v):
        r = 0
        for x in v.split("|"):
            r |= int(x.strip()[1:], 16)
        return r
    return None                     # an expression of other symbols


def cdefine(path, name):
    """a #define of path (a .c file) or of its header, evaluated"""
    for f in (path, path[:-2] + ".h"):
        if not os.path.exists(f):
            continue
        for line in open(f):
            m = re.match(r"\s*#\s*define\s+%s\s+(.+?)\s*(/\*.*)?$" % name,
                         line)
            if m:
                v = re.sub(r"(\d)[uUlL]+\b", r"\1", m.group(1))
                # (names, not a hex literal's digits)
                for other in re.findall(r"(?<![0-9A-Za-z_])[A-Z_][A-Z0-9_]+",
                                        v):
                    v = v.replace(other, str(cdefine(path, other)))
                return int(eval(v))
    return None


def main():
    checks, bad = [], 0
    for path in sorted(glob.glob("game/*.s") + glob.glob("game/races/*.s")):
        f = os.path.basename(path)
        for n, line in enumerate(open(path), 1):
            m = re.match(r"([A-Za-z_][A-Za-z0-9_]*)\s*=\s*([^;]*)", line)
            if not m:
                continue
            name, value = m.group(1), number(m.group(2))
            if value is None:
                continue
            key = f + ":" + name
            expr = TABLE.get(key, TABLE.get(name))
            where = "%s:%d %s = %d" % (path, n, name, value)
            if expr is None:
                if name not in OWN:
                    print("unknown constant (add it to tools/chkasm.py): " + where)
                    bad += 1
                continue
            if expr.startswith("="):
                cf, macro = expr[1:].split(":")
                want = cdefine(os.path.join("game", cf), macro)
                if want != value:
                    print("MISMATCH %s: %s is %s" % (where, expr[1:], want))
                    bad += 1
                continue
            checks.append((where, expr, value))
    # one C file, one typedef per check; cc65 names the failing lines
    src = HEADERS + "".join(
        "typedef char chk_%d[1 / !((long) (%s) - %dL)];  /* %s */\n"
        % (i, e, v, w) for i, (w, e, v) in enumerate(checks))
    with tempfile.TemporaryDirectory() as d:
        c = os.path.join(d, "chkasm.c")
        open(c, "w").write(src)
        r = subprocess.run(["cc65", "-t", "c64", "-I.", "-o",
                            os.path.join(d, "chkasm.s"), c],
                           capture_output=True, text=True)
        first = HEADERS.count("\n") + 1
        if os.environ.get("CHKASM_RAW"):
            print(r.stdout + r.stderr)
        seen = set()
        for line in (r.stdout + r.stderr).splitlines():
            m = re.search(r"chkasm\.c[:(](\d+)", line)
            if m and "rror" in line:
                i = int(m.group(1)) - first
                if i in seen:
                    continue
                seen.add(i)
                if 0 <= i < len(checks):
                    w, e, v = checks[i]
                    print("MISMATCH %s: C says otherwise (%s)" % (w, e))
                    bad += 1
                    continue
            if "rror" in line:
                print(line)
                bad += 1
    print("chkasm: %d constants checked against the C (cc65 layout): %s"
          % (len(checks), "FAILED" if bad else "all match"))
    sys.exit(1 if bad else 0)


main()
