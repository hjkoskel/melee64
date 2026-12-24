/* comm64.h - what UQM's dialogue scripts (uqm/src/uqm/comm/<race>/,
 * copied by tools/mkcommsrc.sh) see of the game: their headers
 * (commall.h, uqm/build.h, ...) are this file, from game/commshim/ on
 * the include path (C64FULLUQMPORT.md §7.9).  The scripts compile as they are, for the COMM program's
 * overlays (cc65) and for tools/commwalk (the host).
 *
 * The runtime behind it: game/commglue64.c (phrases, responses, the
 * escorts and the SIS) and the walker's or the COMM program's display.
 */
#ifndef COMM64_H
#define COMM64_H

#include <stddef.h>
#include <string.h>
#include "game/gstate64.h"
#include "game/res64.h"
/* (glibc's string.h brings strings.h, whose guard is also that of the
 * scripts' own strings.h, their phrases) */
#undef _STRINGS_H

/* --- UQM's types ---------------------------------------------------- */

typedef ph_u8 BYTE;
typedef ph_s8 SBYTE;
typedef ph_u16 UWORD;
typedef ph_i16 SWORD;
typedef ph_u16 COUNT;
typedef ph_i16 SIZE;
typedef ph_u32 DWORD;
typedef ph_i32 SDWORD;
typedef ph_u8 BOOLEAN;
typedef char UNICODE;
typedef ph_u16 TimeCount;
typedef const char *RESOURCE;
typedef ph_u8 Color;                /* a C64 colour */
typedef struct { SIZE x, y; } POINT;
#ifndef TRUE
#define TRUE 1
#define FALSE 0
#endif
#define NULL_RESOURCE NULL

#define MAKE_WORD(lo, hi) ((UWORD) ((BYTE) (lo) | ((UWORD) (BYTE) (hi) << 8)))
#define LOWORD(x) ((UWORD) (x))
#define HIWORD(x) ((UWORD) ((DWORD) (x) >> 16))
#define LOBYTE(x) ((BYTE) (x))
#define HIBYTE(x) ((BYTE) ((UWORD) (x) >> 8))
#define LONIBBLE(x) ((BYTE) ((x) & 0x0F))
#define HINIBBLE(x) ((BYTE) ((BYTE) (x) >> 4))
#define MAKE_BYTE(lo, hi) ((BYTE) (((hi) << 4) | ((lo) & 0x0F)))

/* (the C64's: no checks) */
#ifndef assert
#define assert(x) ((void) 0)
#endif

/* --- time ----------------------------------------------------------- */

#define ONE_SECOND 840              /* libs/timelib.h */
TimeCount GetTimeCounter (void);
void SleepThread (TimeCount t);
#define SleepThreadUntil(t) ((void) 0)
#define TaskSwitch() ((void) 0)
/* a key down: skip the rest (the cargo's sale counted down) */
BOOLEAN AnyButtonPress (BOOLEAN check_special);
typedef void (*PVOIDFUNC) (void);

/* --- colours, text ---------------------------------------------------- */

#define WHITE_COLOR_INIT 1
#define BLACK_COLOR_INIT 0
#define UNDEFINED_COLOR_INIT 0
#define WHITE_COLOR 1
#define BLACK_COLOR 0
typedef ph_u8 TEXT_ALIGN;
typedef ph_u8 TEXT_VALIGN;
#define ALIGN_LEFT 0
#define ALIGN_CENTER 1
#define ALIGN_RIGHT 2
#define VALIGN_TOP 0
#define VALIGN_MIDDLE 1
#define VALIGN_BOTTOM 2

/* --- animations (commanim.h) ------------------------------------------ */

#define RANDOM_ANIM (1 << 0)
#define CIRCULAR_ANIM (1 << 1)
#define YOYO_ANIM (1 << 2)
#define ANIM_MASK (RANDOM_ANIM | CIRCULAR_ANIM | YOYO_ANIM)
#define WAIT_TALKING (1 << 3)
#define PAUSE_TALKING (1 << 4)
#define TALK_INTRO (1 << 5)
#define TALK_DONE (1 << 6)
#define ANIM_DISABLED (1 << 7)
#define COLORXFORM_ANIM PAUSE_TALKING
#define ONE_SHOT_ANIM TALK_INTRO

typedef struct
{
    COUNT StartIndex;
    BYTE NumFrames;
    BYTE AnimFlags;
    COUNT BaseFrameRate;
    COUNT RandomFrameRate;
    COUNT BaseRestartRate;
    COUNT RandomRestartRate;
    DWORD BlockMask;
} ANIMATION_DESC;

#define MAX_ANIMATIONS 20

/* the numbers' speech (melnorme, slylandro; globdata.h): unused (no
 * speech) */
typedef struct
{
    int Divider;
    int MaxRemainder;
    COUNT StrIndex;
} SPEECH_DIGITNAME;
typedef struct
{
    int Divider;
    int Subtrahend;
    COUNT *StrDigits;
    SPEECH_DIGITNAME *Names;
    COUNT CommonNameIndex;
} SPEECH_DIGIT;
#define MAX_SPEECH_DIGITS 7
typedef struct
{
    COUNT NumDigits;
    SPEECH_DIGIT Digits[MAX_SPEECH_DIGITS];
} NUMBER_SPEECH_DESC;
typedef const NUMBER_SPEECH_DESC *NUMBER_SPEECH;

typedef ph_u8 LDAS_FLAGS;
#define LDASF_NONE 0
#define LDASF_USE_ALTERNATE (1 << 0)

/* the colour maps: their index (as a pointer: a LOCDATA's fillers
 * initialise it with NULL) */
typedef const char *COLORMAP;
#define SetAbsColorMapIndex(map, i) ((COLORMAP) (size_t) (i))
#define COLORMAP_INDEX(map) ((ph_u8) (size_t) (map))
#define GetColorMapAddress(map) (map)
void XFormColorMap (COLORMAP map, TimeCount t);

typedef struct
{
    void (*init_encounter_func) (void);
    void (*post_encounter_func) (void);
    COUNT (*uninit_encounter_func) (void);

    RESOURCE AlienFrameRes;
    RESOURCE AlienFontRes;
    Color AlienTextFColor, AlienTextBColor;
    POINT AlienTextBaseline;
    COUNT AlienTextWidth;
    TEXT_ALIGN AlienTextAlign;
    TEXT_VALIGN AlienTextValign;
    RESOURCE AlienColorMapRes;
    RESOURCE AlienSongRes;
    RESOURCE AlienAltSongRes;
    LDAS_FLAGS AlienSongFlags;

    RESOURCE ConversationPhrasesRes;

    COUNT NumAnimations;
    ANIMATION_DESC AlienAmbientArray[MAX_ANIMATIONS];
    ANIMATION_DESC AlienTransitionDesc;
    ANIMATION_DESC AlienTalkDesc;

    NUMBER_SPEECH AlienNumberSpeech;

    /* (filled when loaded, in UQM: here the colour map's index) */
    void *AlienFrame;
    void *AlienFont;
    COLORMAP AlienColorMap;
    void *AlienSong;
    void *ConversationPhrases;
} LOCDATA;

extern LOCDATA CommData;

/* --- phrases and responses (commglue.h) ------------------------------ */

typedef COUNT RESPONSE_REF;
typedef void (*RESPONSE_FUNC) (RESPONSE_REF R);
typedef void (*TFB_TrackCB) (void);

/* (UQM's -1000000: an int is 16 bits here) */
enum
{
    GLOBAL_PLAYER_NAME = -3000,
    GLOBAL_SHIP_NAME,
    GLOBAL_ALLIANCE_NAME
};

#define PLAYER_SAID(r, i) ((r) == (i))
#define PHRASE_ENABLED(p) comm_enabled (p)
#define DISABLE_PHRASE(p) comm_disable (p)
#define RESPONSE_TO_REF(R) (R)
#define Response(i, a) DoResponsePhrase ((i), (RESPONSE_FUNC) (a), NULL)
#define NPCPhrase(index) NPCPhrase_cb ((index), NULL)

#define ALLIANCE_NAME_BUFSIZE 64
#define SHARED_PHRASE_BUF 256
extern UNICODE shared_phrase_buf[SHARED_PHRASE_BUF];

ph_u8 comm_enabled (int p);
void comm_disable (int p);
void DoResponsePhrase (RESPONSE_REF R, RESPONSE_FUNC response_func,
        UNICODE *ConstructStr);
void NPCPhrase_cb (int index, TFB_TrackCB cb);
void NPCPhrase_splice (int index);
void NPCNumber (int number, const char *fmt);
void GetAllianceName (UNICODE *buf, RESPONSE_REF name_1);
void construct_response (UNICODE *buf, int R, ...);
#define WAIT_TRACK_ALL ((COUNT) ~0)
void AlienTalkSegue (COUNT wait_track);
void EnableTalkingAnim (BOOLEAN enable);

/* --- the game (globdata.h, sis.h) ----------------------------------- */

#define TEXT_X_OFFS 1               /* comm.h: the text's width (unused) */
#define SIS_SCREEN_WIDTH 242
#define SIS_TEXT_WIDTH (SIS_SCREEN_WIDTH - (TEXT_X_OFFS << 1))
#define FUEL_TANK_CAPACITY (50 * FUEL_TANK_SCALE)
#define HEFUEL_TANK_CAPACITY (100 * FUEL_TANK_SCALE)
#define MODULE_COST_SCALE 50
#define MAX_FUEL_BARS 10
#define FUEL_VOLUME_PER_ROW (HEFUEL_TANK_CAPACITY / MAX_FUEL_BARS)
#define FUEL_RESERVE FUEL_VOLUME_PER_ROW

#undef GLOBAL
#define GLOBAL(f) CG_##f
#define GLOBAL_SIS(f) CS_##f

typedef struct { ph_i16 x, y; } cg_point;
typedef struct { cg_point origin; } cg_stamp;
#define CG_CurrentActivity (g_uqm.activity)
#define CG_GameClock g_uqm
#define CG_CrewCost (g_uqm.crew_cost)
#define CG_ModuleCost (g_uqm.module_cost)
#define CG_ElementWorth comm_element_worth
#define CG_BattleGroupRef (g_uqm.grp_ref)
#define CG_ShipFacing (g_uqm.ship_facing)
#define CG_ip_planet (g_uqm.ip_planet)
#define CG_in_orbit (g_uqm.in_orbit)
#define CG_ip_location (*(cg_point *) &g_uqm.ip_x)
#define CG_ShipStamp (*(cg_stamp *) &g_uqm.ship_x)
#define CG_glob_flags comm_glob_flags
extern const ph_u8 comm_element_worth[];
extern ph_u8 comm_glob_flags;

#define CS_CrewEnlisted (g_uqm.crew_enlisted)
#define CS_FuelOnBoard (g_uqm.fuel)
#define CS_ResUnits (g_uqm.res_units)
#define CS_log_x (g_uqm.log_x)
#define CS_log_y (g_uqm.log_y)
#define CS_DriveSlots (g_uqm.drive_slots)
#define CS_JetSlots (g_uqm.jet_slots)
#define CS_ModuleSlots (g_uqm.module_slots)
#define CS_ShipName comm_ship_name
#define CS_CommanderName comm_commander_name
#define CS_NumLanders (g_uqm.landers)
#define CS_ElementAmounts (g_uqm.elements)
#define CS_TotalElementMass (g_uqm.element_mass)
#define CS_TotalBioMass (g_uqm.bio_mass)
extern const char comm_ship_name[], comm_commander_name[];

/* ActivateStarShip: the escorts' cases here, the fleets' in gstate64.c */
#define REMOVE_BUILT       -3
#define ESCORT_WORTH       -4
#define ESCORTING_FLAGSHIP -7
COUNT comm_activate (ph_u8 which_ship, ph_i16 state);
#define ActivateStarShip(w, s) comm_activate ((ph_u8) (w), (ph_i16) (s))

/* --- the SIS (sis.h, globdata.h, elemdata.h, planets.h) -------------- */

#define NUM_PURCHASE_MODULES 14
#define BOMB_MODULE_0 14
#define BOMB_MODULE_1 15
#define BOMB_MODULE_2 16
#define BOMB_MODULE_3 17
#define BOMB_MODULE_4 18
#define BOMB_MODULE_5 19
#define NUM_MODULES 20
#define NUM_BOMB_MODULES 10
#define STORAGE_BAY_CAPACITY 500
#define BIO_CREDIT_VALUE 2
#define NAME_OFFSET 5               /* build.h */
#define NUM_CAPTAINS_NAMES 16
#ifndef SOL_X
#define SOL_X 1752                  /* hyper.h */
#define SOL_Y 1450
#endif
#define SAFE_X 0                    /* units.h */
#define SAFE_Y 0

enum                                /* elemdata.h */
{
    COMMON = 0, CORROSIVE, BASE_METAL, NOBLE, RARE_EARTH, PRECIOUS,
    RADIOACTIVE, EXOTIC,
    NUM_ELEMENT_CATEGORIES
};
enum                                /* planets.h */
{
    BIOLOGICAL_DISASTER = 0, EARTHQUAKE_DISASTER, LIGHTNING_DISASTER,
    LAVASPOT_DISASTER,
    NUM_LANDER_DISASTERS
};
enum                                /* globdata.h */
{
    PORTAL_SPAWNER_DEVICE = 0, TALKING_PET_DEVICE, UTWIG_BOMB_DEVICE,
    SUN_EFFICIENCY_DEVICE, ROSY_SPHERE_DEVICE, AQUA_HELIX_DEVICE,
    CLEAR_SPINDLE_DEVICE, ULTRON_0_DEVICE, ULTRON_1_DEVICE,
    ULTRON_2_DEVICE, ULTRON_3_DEVICE, MAIDENS_DEVICE,
    UMGAH_HYPERWAVE_DEVICE, BURVIX_HYPERWAVE_DEVICE, DATA_PLATE_1_DEVICE,
    DATA_PLATE_2_DEVICE, DATA_PLATE_3_DEVICE, TAALO_PROTECTOR_DEVICE,
    EGG_CASING0_DEVICE, EGG_CASING1_DEVICE, EGG_CASING2_DEVICE,
    SYREEN_SHUTTLE_DEVICE, VUX_BEAST_DEVICE, DESTRUCT_CODE_DEVICE,
    URQUAN_WARP_DEVICE, ARTIFACT_2_DEVICE, ARTIFACT_3_DEVICE,
    LUNAR_BASE_DEVICE,
    NUM_DEVICES
};

/* the SIS as a whole (melnorm.c's rescue strips a copy, then puts it
 * back: tools/mkcommsrc.sh makes its two assignments these calls) */
typedef struct
{
    ph_u16 CrewEnlisted;
    ph_u32 FuelOnBoard;
    ph_u32 ResUnits;
    ph_u8 NumLanders;
    ph_u8 DriveSlots[NUM_DRIVE_SLOTS];
    ph_u8 JetSlots[NUM_JET_SLOTS];
    ph_u8 ModuleSlots[NUM_MODULE_SLOTS];
    ph_u16 ElementAmounts[NUM_ELEMENT_CATEGORIES];
    ph_u16 TotalElementMass, TotalBioMass;
} SIS_STATE;
void comm_sis_get (SIS_STATE *s);
void comm_sis_put (const SIS_STATE *s);

#define CREW_EXPENSE_THRESHOLD 1000
/* GLOBAL (CurrentActivity)'s flags (globdata.h) */
/* (CHECK_LOAD, CHECK_ABORT as data/plan64.h writes them) */
#define CHECK_LOAD                   4096
#define CHECK_RESTART MAKE_WORD (0, (1 << 5))
#define CHECK_ABORT                  16384
#define CYBORG_ENABLED (1 << 5)

/* the status line (UQM: the date, RU or the Melnorme's credit) */
typedef ph_u8 StatMsgMode;
#define SMM_UNDEFINED 0
#define SMM_DATE 1
#define SMM_RES_UNITS 2
#define SMM_CREDITS 3
#define SMM_DEFAULT SMM_DATE
/* (a function: a statement of its own, or its old mode kept) */
StatMsgMode SetStatusMessageMode (StatMsgMode m);
#define DrawStatusMessage(s) ((void) 0)

/* (the comm intro's fade; the SIS window) */
#define CIM_CROSSFADE_SPACE 0
#define CIM_CROSSFADE_WINDOW 1
#define CIM_CROSSFADE_SCREEN 2
#define CIM_FADE_IN_SCREEN 3
#define SetCommIntroMode(m, t) ((void) 0)
#define DRAW_SIS_DISPLAY 0
#define ClearSISRect(w) ((void) 0)
#define ShowRemainingCapacity() ((void) 0)

/* the escorts: is any there (druugec.c), the npc's (talkpet.c) */
#define GetHeadLink(q) (*(q))
#define CG_built_ship_q (g_uqm.n_escorts)
#define CG_npc_built_ship_q (g_res.u.camp.n)
/* spathic.c: Fwiffo, alone, captains the Eluder */
void SetEscortCrewComplement (COUNT which_ship, COUNT crew_level,
        BYTE captain);
/* slyland.c: the destruct code (the battle won at once) */
#define instantVictory comm_instant_victory
extern BOOLEAN comm_instant_victory;

/* no graphics: the gauges, landers and cargo are redrawn after */
#define LockMutex(m) ((void) 0)
#define UnlockMutex(m) ((void) 0)
#define UNDEFINED_DELTA 0x7FFF
#define DeltaSISGauges(c, f, r) sis_delta ((c), (f), (r))
void sis_delta (ph_i16 crew, ph_i16 fuel, ph_i16 ru);   /* game/sis64.c */
#define DrawLanders() ((void) 0)
#define DrawCargoStrings(a, b) ((void) 0)

#endif /* COMM64_H */
