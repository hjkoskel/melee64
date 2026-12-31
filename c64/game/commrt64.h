/*
 *  commrt64.h - the dialogue's runtime (game/commglue64.c) and what it
 *  asks of the program around it: the COMM program on the C64, the
 *  walker on the host (tools/commwalk.c).  C64FULLUQMPORT.md §7.9.
 *
 *  Built with game/commshim on the include path (it is the scripts'
 *  view of the game, comm64.h).
 */
#ifndef COMMRT64_H
#define COMMRT64_H

#include "comm64.h"

#define COMM_MAX_RESPONSES 8        /* comm.c MAX_RESPONSES */
#define COMM_MAX_PHRASES 384        /* zoqfotpik.txt: 337 */

/* The COMM program's memory (C64; tools/mktext.py and tools/mkcomm.py
 * read these lines):
 *
 *   $0801 ..         the program
 *   COMM_SLOT ..     the script's overlay (c<id>: tools/mkcomm.py): its
 *                    header (comm_ovl), code and data, phrase index and
 *                    player part; packed, it loads to end at
 *                    COMM_SLOT_END + COMM_MARGIN (RES_LOW) and unpacks
 *                    in place
 *   COMM_SCREEN      the text screen (VIC bank 3), COMM_CHARS its
 *                    characters (the ROM's lower case set, copied);
 *                    $C400-$C6FF: the loader's save (disk_c64.s)
 *   COMM_TBANK_BUF   a bank of the alien's phrases, tokenized (t<id><b>:
 *                    mktext.py), in the RAM under the I/O: its file
 *                    loads to end at COMM_TLOAD_END and is unpacked there
 *   COMM_PHRASE      the alien's phrase wanted, expanded (in the RAM
 *                    under the KERNAL, TOPBSS after it)
 *   COMM_TEXT_BUF    the lander's reports, the credits and a saved game,
 *                    COMM_BANK bytes, unpacked in place as the overlay;
 *                    or a conversation's portrait (the bitmap, rows
 *                    0-13 to COMM_PHRASE: main_comm.c portrait_show; it
 *                    comes in the script's overlay file)
 */
#define COMM_SLOT 0x7380u
#define COMM_SLOT_END 0xB160u
#define COMM_SCREEN 0xC000u
#define COMM_CHARS 0xC800u
#define COMM_TEXT_BUF 0xE000u
#define COMM_BANK 7680
#define COMM_MARGIN 32
#define COMM_TBANK_BUF 0xD000u
#define COMM_TBANK 4096
#define COMM_PHRASE 0xF180u
#define COMM_PHRASE_MAX 3520
#define COMM_TLOAD_END 0xFF40u
#define COMM_PLAYER_MAX 4096
#define COMM_PLAYER_BANK 0x7F       /* an index entry's: the player part */

/* the auto walk (main_comm.c COMM_AUTO, tools/commwalk.c --auto): each
 * script COMM_AUTO_PASSES times from a new game; the response picked:
 * comm_auto_pick */
#define COMM_AUTO_PASSES 3
#define COMM_AUTO_TURNS 40          /* then the last (the goodbye, most
                                     * often) */
#define comm_auto_pick(turn, pass, n) ((ph_u8) ((n) < 2 ? 0u \
        : (turn) >= COMM_AUTO_TURNS ? (unsigned) (n) - 1u \
        : ((turn) * 7u + 3u + (pass) * 5u) % ((unsigned) (n) - 1u)))

/* the overlay's start (tools/mkcomm.py fills index and player in) */
typedef struct comm_ovl
{
    LOCDATA *(*init) (void);        /* init_<race>_comm                */
    const ph_u8 *index;             /* phrases (word), then each one's
                                     * bank (bit 7: its own clip) and
                                     * offset (word)                    */
    const char *player;             /* the player's phrases            */
    const ph_u8 *ptok, *pend;       /* their tokens, expanded over the
                                     * room from player as it loads     */
    const ph_u8 *tune;              /* the alien's song (music_c64.s;
                                     * C64FULLUQMPORT.md section 7.16), or
                                     * NULL                             */
} comm_ovl;

/* the responses on offer (DoResponsePhrase): ref, function, and the
 * constructed text or NULL (the phrase ref's) */
extern ph_u8 comm_n_resp;
extern RESPONSE_REF comm_resp_ref[COMM_MAX_RESPONSES];
extern RESPONSE_FUNC comm_resp_func[COMM_MAX_RESPONSES];
extern UNICODE *comm_resp_str[COMM_MAX_RESPONSES];

/* a conversation (comm.c HailAlien): loc's script from its start until
 * no response is left, then its post and uninit functions */
void comm_hail (LOCDATA *loc);
/* the encounter without words (the player attacks, InitCommunication):
 * the post and uninit functions */
void comm_no_hail (LOCDATA *loc);

/* the program's part ------------------------------------------------- */

/* phrase index (1..) of the conversation's text: its words, until the
 * next call; comm_joins: does it go on the last subtitle (no voice clip
 * in UQM: SpliceTrack appends it) */
const char *comm_text (COUNT index);
ph_u8 comm_joins (COUNT index);
/* the alien's words: a new subtitle, or more of the last one
 * (comm_say_index: the phrase's index, set just before by the glue, or
 * 0: a string of its own, e.g. a name; main_comm.c's history) */
void comm_say (const char *s, ph_u8 join);
extern COUNT comm_say_index;
/* AlienTalkSegue: what was said so far is shown (and waited for) */
void comm_segue (void);
/* the player picks one of the comm_n_resp responses (shown, then the
 * pick echoed) */
ph_u8 comm_choose (void);
/* the colour map (XFormColorMap) or the talking animation changed */
void comm_colormap (ph_u8 index);

/* the COMM program's screen ($C000, the lower case set: PETSCII text)
 * and keys, for its overlays (game/sbovl64.c): comm_keys gives
 * input64.h's IN_* (the joystick in port 2, the cursor keys, RETURN or
 * SPACE as fire) and IN_BACK (RUN/STOP) */
#define IN_BACK 0x20
void comm_put (ph_u8 x, ph_u8 y, ph_u8 c, ph_u8 col);
void comm_print (ph_u8 x, ph_u8 y, const char *s, ph_u8 col);
void comm_clear (ph_u8 y0, ph_u8 y1);
void comm_rule (ph_u8 y);
ph_u8 comm_keys (void);
void comm_wait_release (void);

/* the starbase's overlay (the file "sb" in COMM_SLOT, game/sbovl64.c:
 * SB_RUN_OUTFIT .. SB_RUN_AUTO) and the ship's menu's ("mn",
 * game/menuovl64.c: SB_RUN_MENU ..): their header's first word, sb_run
 * (what) or menu_run (what), which answers SBR_* */
#define SB_RUN_BASE     0           /* the starbase's menu (UQM's
                                     * picture): Outfit and Shipyard
                                     * there; SBR_TALK, SBR_GAME or
                                     * SBR_BACK (depart)               */
#define SB_RUN_OUTFIT   1
#define SB_RUN_SHIPYARD 2
#define SB_RUN_AUTO     3           /* the check: sb_auto, its CRC in
                                     * g_res.u.camp.name ('S' 'B' lo hi) */
#define SB_RUN_MENU     4           /* the ship's menu (the flight's)   */
#define SB_RUN_GAME     5           /* save, load, quit (the starbase's) */
#define SB_RUN_TITLE    6           /* a new game or a saved one       */
#define SB_RUN_OVER     7           /* the game over, then the title    */
#define SB_AUTO_OPS 400
#define SBR_BACK    0               /* back where it was called         */
#define SBR_DEVICE  1               /* a device's effect: an encounter
                                     * (START_ENCOUNTER; the conversation
                                     * in g_uqm.comm, its ships in
                                     * g_res.u.camp), the flagship gone
                                     * (crew_enlisted ~0), a portal     */
#define SBR_LOADED  2               /* a saved game in g_uqm; the program
                                     * to go on in g_res.u.camp.back   */
#define SBR_NEW     3               /* a new game                      */
#define SBR_MELEE   4               /* SuperMelee: disk 2 in the drive
                                     * (MELEE is on it)                */
#define SBR_TALK    5               /* the starbase's menu: the commander */
#define SBR_GAME    6               /* its Save or Load Game           */
typedef struct sb_ovl
{
    ph_u8 (*run) (ph_u8 what);
} sb_ovl;
ph_u8 menu_run (ph_u8 what);        /* (the overlay's: menuovl64.c)    */

#endif /* COMMRT64_H */
