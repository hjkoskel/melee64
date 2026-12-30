/*
 *  test_smsearch.c - the star map's search by name on the host
 *  (game/smsearch64.c): reads the queries of tools/smsearch_oracle.py's
 *  program (a line each: the "next" presses, a tab, the text) and
 *  prints what it prints, from the port's search; make smsearchcheck
 *  compares the two.
 *
 *  Strict C89.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game/starmap64.h"

int
main (void)
{
    char line[512], *text;
    int i, n;

    while (fgets (line, sizeof line, stdin))
    {
        line[strcspn (line, "\n")] = '\0';
        n = atoi (line);
        text = strchr (line, '\t');
        if (!text || strlen (text + 1) >= SS_TEXT_SIZE)
            return 1;
        strcpy (ss_text, text + 1);
        ss_match (1);
        for (i = 0; ; ++i)
        {
            printf ("%d %d %d%c", ss_star (), ss_single_clust,
                    ss_single_match, i < n ? ' ' : '\n');
            if (i == n)
                break;
            ss_match (0);
        }
    }
    return 0;
}
