/* lrep64.h - the lander's discovery reports' place in the files
 * lrep<b> (tools/mklrep.py: generated, do not edit): DISC_*'s
 * bank and the offset of its first string there */
#ifndef LREP64_H
#define LREP64_H

#define LREP_BANKS 3
static const unsigned char lrep_bank[21] = {
    0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 2, 2, 2, 2
};
static const unsigned short lrep_off[21] = {
    0, 0, 4183, 5458, 6175, 6966, 0, 455, 1235, 2048, 2444, 2845, 3677, 4421, 4549, 4937, 5901, 0, 1067, 3187, 4066
};

#endif
