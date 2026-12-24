/*
 *  commwalk.c - the dialogue scripts on the host (C64FULLUQMPORT.md
 *  §7.9, make commwalk): each of UQM's 27 scripts (as tools/mkcommsrc.sh
 *  copies them, against game/commshim) runs again and again with a
 *  fuzzed game (its states, the SIS, the escorts, where the flagship is)
 *  and random responses, on game/commglue64.c, the C64's runtime.
 *
 *  Checked: every phrase the script says or offers is in its text
 *  (the .txt its LOCDATA names, through uqm.rmp); no more than 8
 *  responses at once; a constructed response fits shared_phrase_buf;
 *  every conversation ends (a walk of more than WALK_TURNS turns
 *  fails).  Reported: the phrases each script reached, of its text.
 *
 *  usage: commwalk UQM_CONTENT_DIR [WALKS [SEED]]
 *         commwalk --texts UQM_CONTENT_DIR
 *         commwalk --auto UQM_CONTENT_DIR
 *  --texts: each script's id (its place in scripts[], the C64's script
 *  number: game/main_comm.c S_*), name and .txt, for tools/mktext.py.
 *  --auto: each script once from a new game, the responses by rule, as
 *  the C64's COMM_AUTO (game/main_comm.c) runs them: each one's
 *  checksum (CRC-16 of all that was said and offered, in PETSCII, and
 *  the picks) and its turns, for make vice-comm.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/commrt64.h"

#define WALK_TURNS 3000

res_state g_res;

/* --- the scripts ----------------------------------------------------- */

typedef LOCDATA *(*init_fn) (void);
#define S(n) LOCDATA *n (void);
S (init_arilou_comm) S (init_blackurq_comm) S (init_chmmr_comm)
S (init_commander_comm) S (init_druuge_comm) S (init_ilwrath_comm)
S (init_melnorme_comm) S (init_mycon_comm) S (init_orz_comm)
S (init_pkunk_comm) S (init_rebel_yehat_comm) S (init_shofixti_comm)
S (init_slyland_comm) S (init_slylandro_comm) S (init_spahome_comm)
S (init_spathi_comm) S (init_starbase_comm) S (init_supox_comm)
S (init_syreen_comm) S (init_talkpet_comm) S (init_thradd_comm)
S (init_umgah_comm) S (init_urquan_comm) S (init_utwig_comm)
S (init_vux_comm) S (init_yehat_comm) S (init_zoqfot_comm)
#undef S

static const struct { const char *name; init_fn init; } scripts[] =
{
    { "arilou", init_arilou_comm }, { "blackurq", init_blackurq_comm },
    { "chmmr", init_chmmr_comm }, { "commander", init_commander_comm },
    { "druuge", init_druuge_comm }, { "ilwrath", init_ilwrath_comm },
    { "melnorme", init_melnorme_comm }, { "mycon", init_mycon_comm },
    { "orz", init_orz_comm }, { "pkunk", init_pkunk_comm },
    { "rebel_yehat", init_rebel_yehat_comm },
    { "shofixti", init_shofixti_comm }, { "slyland", init_slyland_comm },
    { "slylandro", init_slylandro_comm }, { "spahome", init_spahome_comm },
    { "spathi", init_spathi_comm }, { "starbase", init_starbase_comm },
    { "supox", init_supox_comm }, { "syreen", init_syreen_comm },
    { "talkpet", init_talkpet_comm }, { "thradd", init_thradd_comm },
    { "umgah", init_umgah_comm }, { "urquan", init_urquan_comm },
    { "utwig", init_utwig_comm }, { "vux", init_vux_comm },
    { "yehat", init_yehat_comm }, { "zoqfot", init_zoqfot_comm },
};
#define NUM_SCRIPTS ((int) (sizeof scripts / sizeof scripts[0]))

/* --- the text (a .txt: "#(NAME) clip" then its lines) ----------------- */

static char *phrase[COMM_MAX_PHRASES + 1];
static unsigned char has_clip[COMM_MAX_PHRASES + 1];
static unsigned char reached[COMM_MAX_PHRASES + 1];
static int n_phrases;
static const char *cur_script;
static long errors;
static long turns;
static int auto_mode;
static unsigned auto_crc, auto_turn, auto_turns, auto_pass;

/* tools/mktext.py's petscii () */
static unsigned char petscii (unsigned char c)
{
    if (c == '\n')
        return 13;
    if (c == '\t')
        return 32;
    if (c == '`')
        return 39;
    if (c >= 0x61 && c <= 0x7A)
        return (unsigned char) (c - 0x20);
    if (c >= 0x41 && c <= 0x5A)
        return (unsigned char) (c + 0x80);
    return c;
}

/* main_comm.c crc_add, crc_text */
static void crc_add (unsigned char b)
{
    int i;

    auto_crc ^= (unsigned) b << 8;
    for (i = 0; i < 8; ++i)
        auto_crc = (auto_crc & 0x8000 ? auto_crc << 1 ^ 0x1021
                : auto_crc << 1) & 0xFFFF;
}

static void crc_text (const char *s)
{
    while (*s)
        crc_add (petscii ((unsigned char) *s++));
    crc_add (0);
}

static void fail (const char *what, long v)
{
    if (errors < 40)
        fprintf (stderr, "commwalk: %s: %s (%ld)\n", cur_script, what, v);
    ++errors;
}

static void load_text (const char *path)
{
    FILE *f = fopen (path, "rb");
    char line[1024];
    int i;

    for (i = 1; i <= n_phrases; ++i)
        free (phrase[i]);
    n_phrases = 0;
    if (f == NULL)
    {
        fprintf (stderr, "commwalk: no %s\n", path);
        exit (1);
    }
    while (fgets (line, sizeof line, f))
    {
        size_t n = strlen (line);

        while (n && (line[n - 1] == '\n' || line[n - 1] == '\r'))
            line[--n] = '\0';
        if (line[0] == '#' && line[1] == '(')
        {
            const char *e = strchr (line, ')');

            if (n_phrases == COMM_MAX_PHRASES)
            {
                fprintf (stderr, "commwalk: %s: too many phrases\n", path);
                exit (1);
            }
            ++n_phrases;
            phrase[n_phrases] = calloc (1, 1);
            has_clip[n_phrases] = e && strchr (e, '.') != NULL;
        }
        else if (n_phrases)
        {
            char *p = phrase[n_phrases];
            size_t m = strlen (p);

            p = realloc (p, m + n + 2);
            if (m)
                p[m++] = '\n';
            strcpy (p + m, line);
            phrase[n_phrases] = p;
        }
    }
    fclose (f);
    /* (the loader drops the trailing empty lines) */
    for (i = 1; i <= n_phrases; ++i)
    {
        size_t m = strlen (phrase[i]);

        while (m && phrase[i][m - 1] == '\n')
            phrase[i][--m] = '\0';
    }
}

/* the resource (comm.<race>.dialogue) to its file, through uqm.rmp */
static void text_path (const char *content, const char *res, char *out)
{
    char path[512], line[512];
    FILE *f;
    size_t n = strlen (res);

    sprintf (path, "%s/uqm.rmp", content);
    f = fopen (path, "r");
    if (f == NULL)
    {
        fprintf (stderr, "commwalk: no %s\n", path);
        exit (1);
    }
    while (fgets (line, sizeof line, f))
        if (strncmp (line, res, n) == 0 && line[n] == ' ')
        {
            char *p = strchr (line, ':');

            line[strcspn (line, "\r\n")] = '\0';
            sprintf (out, "%s/%s", content, p + 1);
            fclose (f);
            return;
        }
    fclose (f);
    fprintf (stderr, "commwalk: %s not in uqm.rmp\n", res);
    exit (1);
}

/* --- the program's part (commrt64.h) ---------------------------------- */

const char *comm_text (COUNT index)
{
    if (index < 1 || (int) index > n_phrases)
    {
        fail ("phrase out of range", (long) index);
        return "";
    }
    reached[index] = 1;
    return phrase[index];
}

ph_u8 comm_joins (COUNT index)
{
    return (ph_u8) (index >= 1 && (int) index <= n_phrases
            && !has_clip[index]);
}

void comm_say (const char *s, ph_u8 join)
{
    (void) join;
    if (s == NULL)
        fail ("NULL said", 0);
    else if (auto_mode)
        crc_text (s);
}

void comm_segue (void)
{
}

ph_u8 comm_choose (void)
{
    ph_u8 i;

    if (++turns > WALK_TURNS)
    {
        fail ("a conversation without end", turns);
        g_uqm.activity |= CHECK_ABORT;
    }
    for (i = 0; i < comm_n_resp; ++i)
    {
        if (comm_resp_str[i] != NULL)
        {
            if (strlen (comm_resp_str[i]) >= SHARED_PHRASE_BUF)
                fail ("constructed response too long",
                        (long) strlen (comm_resp_str[i]));
        }
        else
            (void) comm_text (comm_resp_ref[i]);
        if (comm_resp_func[i] == NULL)
            fail ("response without function", (long) comm_resp_ref[i]);
    }
    if (auto_mode)
    {
        ph_u8 sel;

        for (i = 0; i < comm_n_resp; ++i)
            crc_text (comm_resp_str[i] ? comm_resp_str[i]
                    : comm_text (comm_resp_ref[i]));
        sel = comm_auto_pick (auto_turn, auto_pass, comm_n_resp);
        auto_turn = (auto_turn + 1) & 0xFFFF;
        auto_turns = (auto_turns + 1) & 0xFFFF;
        crc_add (sel);
        return sel;
    }
    return (ph_u8) (rand () % comm_n_resp);
}

void comm_colormap (ph_u8 index)
{
    (void) index;
}

TimeCount GetTimeCounter (void)
{
    return 0;
}

void SleepThread (TimeCount t)
{
    (void) t;
}

BOOLEAN AnyButtonPress (BOOLEAN check_special)
{
    (void) check_special;
    return (BOOLEAN) (auto_mode ? 0 : rand () & 1);
}

/* --- the fuzzed game -------------------------------------------------- */

/* what the game keeps true of the random state bytes and the scripts
 * count on (a state no game reaches is no test of a script) */
static void fix_states (void)
{
    unsigned r, n = 0;

    if (GET_GAME_STATE (STARBASE_MONTH) == 0
            || GET_GAME_STATE (STARBASE_MONTH) > 12)
        SET_GAME_STATE (STARBASE_MONTH, 1 + rand () % 12);
    if (GET_GAME_STATE (STARBASE_DAY) > 28)
        SET_GAME_STATE (STARBASE_DAY, 1 + rand () % 28);
    /* (melnorm.c: the rainbows sold are of those found) */
    for (r = GET_GAME_STATE (RAINBOW_WORLD0)
            | GET_GAME_STATE (RAINBOW_WORLD1) << 8; r; r >>= 1)
        n += r & 1;
    if (GET_GAME_STATE (MELNORME_RAINBOW_COUNT) > n)
        SET_GAME_STATE (MELNORME_RAINBOW_COUNT, n);
}

static void fuzz (void)
{
    unsigned i;
    static const ph_u16 activity[] =
    {
        IN_HYPERSPACE, IN_INTERPLANETARY, IN_ENCOUNTER, IN_LAST_BATTLE,
        WON_LAST_BATTLE             /* (the end's outtakes) */
    };

    uqm_new_game ();
    if (rand () % 4)
        for (i = 0; i < sizeof g_uqm.state; ++i)
            g_uqm.state[i] = (ph_u8) rand ();
    fix_states ();
    for (i = 0; i < NUM_AVAILABLE_RACES; ++i)
        g_uqm.fleet[i].allied_state = (ph_u8) (rand () % 3);
    g_uqm.activity = activity[rand () % 5];
    g_uqm.res_units = (ph_u32) (rand () % 20000);
    g_uqm.landers = (ph_u8) (rand () % 11);
    g_uqm.element_mass = 0;
    for (i = 0; i < 8; ++i)
    {
        g_uqm.elements[i] = (ph_u16) (rand () % 3 ? 0 : rand () % 300);
        g_uqm.element_mass += g_uqm.elements[i];
    }
    g_uqm.bio_mass = (ph_u16) (rand () % 3 ? 0 : rand () % 500);
    for (i = 0; i < NUM_MODULE_SLOTS; ++i)
        g_uqm.module_slots[i] = (ph_u8) (rand () % 4
                ? rand () % (EMPTY_SLOT + 1) : EMPTY_SLOT + 2);
    for (i = 0; i < NUM_DRIVE_SLOTS; ++i)
        g_uqm.drive_slots[i] = (ph_u8) (rand () % 2 ? FUSION_THRUSTER
                : EMPTY_SLOT);
    for (i = 0; i < NUM_JET_SLOTS; ++i)
        g_uqm.jet_slots[i] = (ph_u8) (rand () % 2 ? TURNING_JETS
                : EMPTY_SLOT + 1);
    /* crew and fuel within the pods and tanks (as the game keeps them:
     * the scripts count on it, druugec.c) */
    g_uqm.crew_enlisted = 0;
    g_uqm.fuel = 0;
    sis_delta ((SIZE) (rand () % 600), (SIZE) (rand () % 30000), 0);
    g_uqm.n_escorts = 0;
    for (i = (unsigned) (rand () % (MAX_BUILT_SHIPS + 1)); i; --i)
        (void) comm_activate ((ph_u8) (rand () % NUM_AVAILABLE_RACES), 1);
    g_res.u.camp.n = (ph_u8) (rand () % 4);
    g_uqm.year_index = (ph_u16) (START_YEAR + rand () % 6);
    g_uqm.month_index = (ph_u8) (1 + rand () % 12);
    g_uqm.day_index = (ph_u8) (1 + rand () % 28);
    g_uqm.seed = (ph_u32) rand ();
    comm_instant_victory = 0;
}

int main (int argc, char **argv)
{
    int walks = argc > 2 ? atoi (argv[2]) : 2000;
    unsigned seed = argc > 3 ? (unsigned) atoi (argv[3]) : 1;
    int s, w, i, got, total = 0, total_got = 0;
    long all_turns = 0;
    char path[600];

    if (argc < 2)
    {
        fprintf (stderr, "usage: commwalk UQM_CONTENT_DIR [WALKS [SEED]]\n"
                "       commwalk --texts UQM_CONTENT_DIR\n");
        return 2;
    }
    if (strcmp (argv[1], "--texts") == 0 && argc == 3)
    {
        for (s = 0; s < NUM_SCRIPTS; ++s)
        {
            uqm_new_game ();
            text_path (argv[2], scripts[s].init ()->ConversationPhrasesRes,
                    path);
            printf ("%d %s %s\n", s, scripts[s].name, path);
        }
        return 0;
    }
    if (strcmp (argv[1], "--auto") == 0 && argc == 3)
    {
        auto_mode = 1;
        for (s = 0; s < NUM_SCRIPTS; ++s)
        {
            LOCDATA *loc;

            cur_script = scripts[s].name;
            uqm_new_game ();
            loc = scripts[s].init ();
            text_path (argv[2], loc->ConversationPhrasesRes, path);
            load_text (path);
            memset (reached, 0, sizeof reached);
            auto_crc = 0xFFFF;
            auto_turns = 0;
            for (auto_pass = 0; auto_pass < COMM_AUTO_PASSES; ++auto_pass)
            {
                uqm_new_game ();
                g_res.u.camp.n = 0;
                if (s == 16)        /* (main_comm.c comm_auto: allied) */
                {
                    SET_GAME_STATE (STARBASE_AVAILABLE, 1);
                    SET_GAME_STATE (STARBASE_MONTH, g_uqm.month_index);
                    SET_GAME_STATE (STARBASE_DAY, g_uqm.day_index);
                }
                auto_turn = 0;
                turns = 0;
                comm_hail (scripts[s].init ());
            }
            for (i = 1, got = 0; i <= n_phrases; ++i)
                got += reached[i];
            printf ("%d %s %04x %u (%d of %d phrases)\n", s, cur_script,
                    auto_crc, auto_turns, got, n_phrases);
        }
        return errors != 0;
    }
    srand (seed);
    for (s = 0; s < NUM_SCRIPTS; ++s)
    {
        LOCDATA *loc;

        cur_script = scripts[s].name;
        uqm_new_game ();
        loc = scripts[s].init ();
        text_path (argv[1], loc->ConversationPhrasesRes, path);
        load_text (path);
        memset (reached, 0, sizeof reached);
        for (w = 0; w < walks; ++w)
        {
            fuzz ();
            loc = scripts[s].init ();
            turns = 0;
            if (rand () % 8 == 0)
                comm_no_hail (loc);
            else
                comm_hail (loc);
            all_turns += turns;
        }
        for (i = 1, got = 0; i <= n_phrases; ++i)
            got += reached[i];
        total += n_phrases;
        total_got += got;
        printf ("%-12s %3d of %3d phrases reached (%s)\n", cur_script, got,
                n_phrases, strrchr (path, '/') + 1);
    }
    printf ("commwalk: %d scripts, %d walks each, %ld turns: %d of %d "
            "phrases reached, %ld errors\n", NUM_SCRIPTS, walks, all_turns,
            total_got, total, errors);
    return errors != 0;
}
