/*
 *  test_ssint.c - game/ss64.c's ss_intersect (a row of the masks at a
 *  time) against UQM's pixel by pixel test (DrawablesIntersect), for
 *  every ship frame, every interplanetary frame and every place where
 *  their boxes overlap; and each row's windows against its pixels.
 *  (make ssintcheck, in make test)
 *
 *  Strict C89.
 */

#include <stdio.h>

long ss_int_check (long *cases, long *touch);

int
main (void)
{
    long cases, touch, bad;

    bad = ss_int_check (&cases, &touch);
    printf ("ssintcheck: %ld places with the boxes overlapping, %ld of them"
            " touching: %ld differences\n", cases, touch, bad);
    return bad != 0;
}
