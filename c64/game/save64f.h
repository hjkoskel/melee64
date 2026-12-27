/*
 *  save64f.h - the game state's fields in order (X-macros): what a
 *  saved game holds, byte for byte as the C64 keeps it (cc65: no
 *  padding, little-endian).  game/save64.c's host serializer walks
 *  these lists; tools/svoff.c compiles their offsetof with cc65, and
 *  test_save --offsets checks the two agree.  Keep each list in its
 *  struct's order (game/gstate64.h, game/physics64.h, data/stars64.h).
 *
 *  X (field, kind): kind U8, S8, U16, S16, U32, S32 (one value), B
 *  (bytes: an array of ph_u8, ph_s8 or char), U16A, U32A (arrays), or
 *  a struct's own list (EV, FLEET, VEL, STAR, ENC: one, or an array).
 */

#ifndef SAVE64F_H
#define SAVE64F_H

#define SV_EV64 \
    X (day_index, U8) X (month_index, U8) X (year_index, U16) \
    X (func_index, U8)

#define SV_FLEET64 \
    X (actual_strength, U16) X (known_strength, U16) X (loc_x, S16) \
    X (loc_y, S16) X (known_x, S16) X (known_y, S16) X (dest_x, S16) \
    X (dest_y, S16) X (allied_state, U8) X (days_left, U8) \
    X (growth, U8) X (growth_fract, U8) X (growth_err_term, U8) \
    X (func_index, U8)

#define SV_VELOCITY \
    X (travel_angle, U8) X (vector_w, S16) X (vector_h, S16) \
    X (fract_w, S16) X (fract_h, S16) X (error_w, U16) X (error_h, U16) \
    X (incr_w, U16) X (incr_h, U16)

#define SV_STAR64 \
    X (x, U16) X (y, U16) X (type, U8) X (index, U8) X (prefix, U8) \
    X (postfix, U8)

#define SV_ENC64 \
    X (origin_x, S16) X (origin_y, S16) X (radius, U16) X (star_x, S16) \
    X (star_y, S16) X (log_x, S32) X (log_y, S32) \
    X (transition_state, S16) X (type, U8) X (index, U8) X (crew, B)

#define SV_GAME \
    X (day_index, U8) X (month_index, U8) X (year_index, U16) \
    X (tick_count, S16) X (day_in_ticks, S16) \
    X (n_events, U8) X (ev_held, U8) X (events, EV) \
    X (fleet, FLEET) X (state, B) \
    X (activity, U16) X (star_index, U8) X (crew_cost, U8) \
    X (fuel_cost, U8) X (crew_enlisted, U16) X (fuel, U32) \
    X (log_x, S32) X (log_y, S32) X (autopilot_x, S16) \
    X (autopilot_y, S16) X (hyper_checks, U8) \
    X (velocity, VEL) X (ship_facing, U8) X (drive_slots, B) \
    X (jet_slots, B) X (module_slots, B) X (cur_star, U16) \
    X (hyper_entry, U8) X (seed, U32) \
    X (fuel_ticks, U8) X (hyper_dx, U16) X (hyper_dy, U16) \
    X (hyper_extra, U16) X (portal_x, S16) X (portal_y, S16) \
    X (hy_facing, U8) X (hy_status, U8) X (hy_turn_wait, U8) \
    X (hy_thrust_wait, U8) X (hy_special, U8) X (hy_flags, U8) \
    X (hy_rx, S8) X (hy_ry, S8) \
    X (ip_x, S16) X (ip_y, S16) X (ip_planet, U8) X (in_orbit, U8) \
    X (ship_x, S16) X (ship_y, S16) \
    X (star, STAR) X (star_rainbow, U8) X (star_pre, B) X (star_name, B) \
    X (n_enc, U8) X (enc, ENC) \
    X (grp_ref, U16) X (grp_def_len, U16) X (grp_star, U16) \
    X (grp_day, U8) X (grp_month, U8) X (grp_year, U16) \
    X (grp_last_enc, U8) X (grp_list, U8) X (grp_list_n, U8) \
    X (grp_used, U16) X (grp_pool, B) \
    X (n_escorts, U8) X (escort_race, B) X (escort_crew, B) \
    X (res_units, U32) \
    X (landers, U8) X (elements, U16A) X (element_mass, U16) \
    X (bio_mass, U16) X (module_cost, B) \
    X (comm, U8) X (comm_step, U8) X (comm_resume, U8) \
    X (taken_star, U16) X (taken_planet, U8) X (taken_orbit, U8) \
    X (taken, U32A) \
    X (ship_name, NAME) X (captain_name, NAME)

#endif /* SAVE64F_H */
