/* outfit64.h - the outfit screen's pieces (tools/mkoutfit.py,
 * make portraits; game/sbovl64.c outfit_screen): each row's
 * cells, its slot 0's as runs (row, col, cells), a slot k's
 * moved by OD_PITCH * k (the landers: two a pitch, odd and even
 * each its own); the pieces' cells in the RAM under the I/O
 * (the file odicon), each run's bitmap, colours, colour RAM */
#define OD_PITCH 2
#define OD_LANDER_PITCH 5
static const ph_u8 od_mod_runs[] = { 1, 3, 2, 2, 3, 2, 3, 3, 2, 4, 3, 2, 13, 3, 2, 14, 3, 2, 15, 3, 2, 16, 3, 2, 17, 3, 2 };
#define OD_MOD_RUNS 9
#define OD_MOD_SIZE 180
static const ph_u8 od_drive_runs[] = { 6, 5, 2, 7, 5, 2, 10, 5, 2, 20, 5, 2, 21, 5, 2 };
#define OD_DRIVE_RUNS 5
#define OD_DRIVE_SIZE 100
static const ph_u8 od_jet_runs[] = { 5, 12, 1, 11, 11, 2, 19, 11, 2 };
#define OD_JET_RUNS 3
#define OD_JET_SIZE 50
static const ph_u8 od_lander0_runs[] = { 8, 4, 2, 9, 4, 2 };
#define OD_LANDER0_RUNS 2
#define OD_LANDER0_SIZE 40
static const ph_u8 od_lander1_runs[] = { 8, 6, 3, 9, 6, 3 };
#define OD_LANDER1_RUNS 2
#define OD_LANDER1_SIZE 60
/* a module's (3 .. 19, EMPTY_SLOT: od_mod[t - 3], the last) */
static const ph_u16 od_mod[] = { 0xD000, 0xD0B4, 0xD168, 0xD21C, 0xD2D0, 0xD384, 0xD438, 0xD4EC, 0xD5A0, 0xD654, 0xD708, 0xD7BC, 0xD870, 0xD924, 0xD9D8, 0xDA8C, 0xDB40, 0xDBF4 };
#define OD_DRIVE_ON 0xDCA8
#define OD_DRIVE_OFF 0xDD0C
#define OD_JET_ON 0xDD70
#define OD_JET_OFF 0xDDA2
#define OD_LANDER0_ON 0xDDD4
#define OD_LANDER0_OFF 0xDDFC
#define OD_LANDER1_ON 0xDE24
#define OD_LANDER1_OFF 0xDE60
#define OD_MAX_SIZE 180
