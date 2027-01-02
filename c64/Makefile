# MELEE64 - C64 (PAL) port of UQM Super Melee.
#
#   make            host tests + C64 build (melee64.prg)
#   make test       host unit tests + host game run (fake VIC-II)
#   make prg        C64 program: melee64.prg (cc65)
#   make d64        disk image melee64.d64 (needs VICE's c1541)
#   make run        run in VICE (x64sc -pal)
#   make vice-test  headless VICE run: boots the PRG, dumps a screenshot
#   make vice-bench benchmark battle in VICE: speed per phase, and the sim
#                   checksum must equal the host build's
#   make vice-fps   the same without the phase timers (release frame rate)
#   make vice-rchk  the same with a render hash, compared with the host build
#   make vice-race  battles of the race code ships, loaded from disk:
#                   the sim checksum compared with the host build
#   make gfx        regenerate data/gfx64.h from ../uqm (needs Pillow)
#   make font       regenerate data/font64.h
#   make music      regenerate data/music/ (battle music, ditties) from the
#                   MODs in rawmusic/ and dittys/
#   make clean
#
# All game code is strict C89: gcc -std=c89 -pedantic-errors and cc65.

CC       ?= cc
C89FLAGS  = -std=c89 -pedantic-errors -Wall -Wextra -O2 -I.
PYTHON   ?= python3
UQM       = ../uqm/content/base

GAME_SRC  = game/battle64.c game/physics64.c game/weapons64.c game/ai64.c \
            game/ships64.c game/menu64.c game/render64.c game/sound64.c \
            game/game64.c game/race64.c game/music64.c game/text64.c
# race code (race64.h): linked in on the host, overlays on the C64
RACE_SRC  = $(sort $(wildcard game/races/*.c))
GAME_HDR  = $(wildcard game/*.h) display.h data/font64.h data/gfx64.h \
            $(wildcard data/music/*.h)

HOST_SRC  = $(GAME_SRC) $(RACE_SRC) game/input_host.c display_host.c vicii.c
C64_SRC   = $(GAME_SRC) game/input_c64.c display_c64.c game/main_c64.c \
            game/render_c64.s game/move_c64.s game/coll_c64.s \
            game/math_c64.s game/sqrt_c64.s game/phys_c64.s \
            game/stack_c64.s game/irq_c64.s \
            game/disk_c64.s \
            game/music_c64.s game/keys_c64.s game/sound_c64.s \
            game/digi_c64.s game/pic_c64.s game/text_c64.s
# benchmark build only: the phase timer
PERF_SRC  = game/perf_c64.s

# cc65: program from $0801 up to $C000 (VIC bank 3 lives at $C000-$FFFF,
# see game/render64.h), extra BSS under the KERNAL: melee64.cfg.
CL65FLAGS = -t c64 -C melee64.cfg -Ors -I.
# cl65 that fails on an assembler or linker warning (tools/cl65.sh)
CL65      = sh tools/cl65.sh

all: test prg prgs

# --- host ---------------------------------------------------------------

test: viciitest test_physics test_menu test_fuzz test_camp test_starbase \
      test_sbui test_save svoff.s test_ship test_lander game_main_host \
      c64check chkasm uqm-test unlzbcheck scalecheck lndcheck ovalcheck \
      smsearchcheck ssintcheck
	./viciitest
	./test_physics
	./test_menu
	./test_fuzz 2000 3000
	./test_camp 400 3000
	./test_camp --samatra 40 3000
	./test_starbase 2000 300
	./test_sbui
	./test_save
	./test_save --offsets svoff.s
	./test_ship
	./test_lander --story
	./game_main_host 300

# random battles, every step checked (test_fuzz.c); FUZZ="battles steps
# first-seed" for a longer run, e.g. make fuzz FUZZ="20000 3000 1"
FUZZ ?= 20000 3000 1
fuzz: test_fuzz
	./test_fuzz $(FUZZ)

# the assembler's constants against the C structs (tools/chkasm.py)
chkasm:
	$(PYTHON) tools/chkasm.py

# the host programs with AddressSanitizer and UndefinedBehaviorSanitizer
# (gcc / clang): memory errors and undefined behaviour in the C, the
# race code included, over the tests, the benchmarks and random battles
SAN_DIR   = san
SANFLAGS  = -std=c89 -I. -g -O1 -fsanitize=address,undefined \
            -fno-sanitize-recover=undefined
sanitize:
	@mkdir -p $(SAN_DIR)
	$(CC) $(SANFLAGS) -o $(SAN_DIR)/test_physics test_physics.c $(SIM_SRC)
	$(CC) $(SANFLAGS) -o $(SAN_DIR)/test_menu test_menu.c game/menu64.c game/ships64.c
	$(CC) $(SANFLAGS) -o $(SAN_DIR)/test_fuzz test_fuzz.c $(SIM_SRC)
	$(CC) $(SANFLAGS) -o $(SAN_DIR)/viciitest viciitest.c vicii.c
	$(CC) $(SANFLAGS) -o $(SAN_DIR)/game_main_host game/main_host.c $(HOST_SRC)
	$(SAN_DIR)/test_physics
	$(SAN_DIR)/test_menu
	$(SAN_DIR)/viciitest
	$(SAN_DIR)/test_fuzz 3000 3000
	$(SAN_DIR)/game_main_host 300
	$(SAN_DIR)/game_main_host bench
	$(SAN_DIR)/game_main_host bench race1
	$(SAN_DIR)/game_main_host bench race2
	$(SAN_DIR)/game_main_host races
	$(CC) $(SANFLAGS) -o $(SAN_DIR)/test_starmap test_starmap.c \
	    game/smtest64.c game/starmap64.c game/smsearch64.c game/stars64.c \
	    game/bitmap64.c $(GSTATE_SRC)
	$(SAN_DIR)/test_starmap
	$(CC) $(SANFLAGS) -o $(SAN_DIR)/test_hyper $(HYTEST_SRC)
	$(SAN_DIR)/test_hyper
	$(CC) $(SANFLAGS) -I$(EV_DIR) -o $(SAN_DIR)/evport $(EV_PORT_SRC)
	$(MAKE) --no-print-directory $(EV_BINS)
	for s in $(EV_BINS); do $(SAN_DIR)/evport $$s -q || exit 1; done
	@echo "sanitize: no memory errors or undefined behaviour found"

viciitest: viciitest.c vicii.c vicii.h
	$(CC) $(C89FLAGS) -o $@ viciitest.c vicii.c

SIM_SRC   = game/battle64.c game/physics64.c game/weapons64.c game/ai64.c \
            game/ships64.c game/race64.c $(RACE_SRC)

test_physics: test_physics.c $(SIM_SRC) $(GAME_HDR)
	$(CC) $(C89FLAGS) -o $@ test_physics.c $(SIM_SRC)

test_fuzz: test_fuzz.c $(SIM_SRC) $(GAME_HDR)
	$(CC) $(C89FLAGS) -o $@ test_fuzz.c $(SIM_SRC)

# campaign battles (game/camp64.h): the end's bookkeeping
CAMP_SRC  = game/camp64.c game/campovl64.c game/gstate64.c
test_camp: test_camp.c $(SIM_SRC) $(CAMP_SRC) $(GAME_HDR)
	$(CC) $(C89FLAGS) -DUQM_WARP -o $@ test_camp.c $(SIM_SRC) $(CAMP_SRC)
# the starbase's rules (game/sb64.c): random games and operations
SB_SRC = game/sb64.c game/sis64.c
test_starbase: test_starbase.c $(SB_SRC) $(GSTATE_SRC) $(GAME_HDR)
	$(CC) $(C89FLAGS) -o $@ test_starbase.c $(SB_SRC) $(GSTATE_SRC)
# the saved games (game/save64.c): the host's packing against cc65's
# layout of uqm_game (svoff.s: tools/svoff.c's offsets, compiled by
# cc65), round trips, the checks against damage
test_save: test_save.c game/save64.c game/worlds64.c game/wlplay64.c game/wlsave64.c \
           game/stars64.c $(GSTATE_SRC) \
           $(GAME_HDR) game/save64.h game/save64f.h
	$(CC) $(SANFLAGS) -pedantic-errors -Wall -Wextra -o $@ test_save.c \
	    game/save64.c game/worlds64.c game/wlplay64.c game/wlsave64.c \
	    game/stars64.c $(GSTATE_SRC)
# the devices in their story situations, the roster (game/ship64.c)
test_ship: test_ship.c game/ship64.c game/sis64.c $(GSTATE_SRC) $(GAME_HDR) \
           game/ship64.h
	$(CC) $(SANFLAGS) -pedantic-errors -Wall -Wextra -o $@ test_ship.c \
	    game/ship64.c game/sis64.c $(GSTATE_SRC)
svoff.s: tools/svoff.c game/save64f.h $(GAME_HDR)
	cc65 -t c64 -I. -o $@ tools/svoff.c
# the starbase's screens (game/sbovl64.c, SB_HOST): scripted keys
# (and the ship's menu: game/menuovl64.c, its rules and saved games)
MENU_SRC = game/menuovl64.c game/ship64.c game/save64.c game/worlds64.c \
           game/wlplay64.c game/wlsave64.c game/ovlui64.c \
           game/campadd64.c
MENU_HDR = game/ship64.h game/save64.h game/save64f.h
test_sbui: test_sbui.c game/sbovl64.c $(MENU_SRC) $(SB_SRC) $(GSTATE_SRC) \
           $(GAME_HDR) $(MENU_HDR) game/commrt64.h game/commshim/comm64.h \
           data/outfit64.h
	$(CC) $(SANFLAGS) -pedantic-errors -Wall -Wextra -DSB_HOST \
	    -Igame/commshim -Igame -o $@ test_sbui.c game/sbovl64.c \
	    $(MENU_SRC) $(SB_SRC) $(GSTATE_SRC)

test_menu: test_menu.c game/menu64.c game/ships64.c game/menu64.h game/ships64.h
	$(CC) $(C89FLAGS) -o $@ test_menu.c game/menu64.c game/ships64.c

game_main_host: game/main_host.c $(HOST_SRC) $(GAME_HDR) vicii.h
	$(CC) $(C89FLAGS) -o $@ game/main_host.c $(HOST_SRC)

# dev viewers for converted sprites (fake VIC-II)
test_pipeline: test_pipeline.c display_host.c vicii.c data/ship_human_cruiser.h
	$(CC) $(C89FLAGS) -o $@ test_pipeline.c display_host.c vicii.c
vicshow: vicshow.c display_host.c vicii.c data/frames_human.h data/frames_asteroid.h
	$(CC) $(C89FLAGS) -o $@ vicshow.c display_host.c vicii.c
vicdump: vicdump.c display_host.c vicii.c
	$(CC) $(C89FLAGS) -o $@ vicdump.c display_host.c vicii.c

# every game source must also compile with cc65
c64check:
	@for f in $(GAME_SRC) $(RACE_SRC) game/input_c64.c display_c64.c game/main_c64.c \
	          $(GSTATE_SRC) game/starmap64.c game/smsearch64.c game/bitmap64.c \
	          game/smtest64.c \
	          game/main_starmap.c; do \
	    cc65 -t c64 -O -I. -o /dev/null $$f || exit 1; done; \
	 echo "cc65 (C64) portability check: OK"

# --- C64 ----------------------------------------------------------------

prg: melee64.prg

melee64.prg: $(C64_SRC) $(GAME_HDR) melee64.cfg
	$(CL65) $(CL65FLAGS) -m melee64.map -Ln melee64.lbl -o $@ $(C64_SRC)
	@rm -f game/*.o *.o
	@$(PYTHON) tools/prginfo.py melee64.prg melee64.map

# benchmark build: a fixed CPU-vs-CPU battle, then a results screen
# (frames per step, cost per phase, simulation checksum)
melee64_perf.prg: $(C64_SRC) $(PERF_SRC) $(GAME_HDR) melee64.cfg
	$(CL65) $(CL65FLAGS) -m melee64_perf.map -Ln melee64_perf.lbl -DMELEE64_PERF \
	    -o $@ $(C64_SRC) $(PERF_SRC)
	@rm -f game/*.o *.o

# the race code overlays (race64.h), linked against the BATTLE program
OVL_DEP   = $(RACE_SRC) $(wildcard game/races/*_c64.s) ovl.cfg tools/mkovl.sh \
            game/campovl64.c
ovl: battle.prg $(OVL_DEP)
	sh tools/mkovl.sh battle.lbl ovl
# disk 2's SuperMelee's (battle_u)
ovlu: battle_u.prg $(OVL_DEP)
	sh tools/mkovl.sh battle_u.lbl ovlu
# the campaign's BATTLE's (UQM64): with the campaign overlay "camp"
ovlc: battlec.prg $(OVL_DEP) tools/mkreloc.py $(wildcard data/ships/s*.spr)
	sh tools/mkovl.sh battlec.lbl ovlc
	$(PYTHON) tools/mkreloc.py ovlc data/ships $(UQM)/ships  # (S<nn>: no R<nn>B)
	@touch $@                   # (a directory: its files rewritten)

# the game, then per ship its sprites (S<nn>) and race code (R<nn>A/B)
# the release program packed (tools/pack.py: 151 -> 89 blocks, so it
# loads in about 60% of the time); it unpacks itself when RUN
melee64p.prg: melee64.prg tools/pack.py tools/unpack_c64.s
	$(PYTHON) tools/pack.py melee64.prg $@

# the unpacker checked on the C64 (VICE): a test build unpacks the
# program and saves it back to its disk, to compare (tools/packtest.sh)
vice-pack: melee64.prg
	sh tools/packtest.sh melee64.prg

# the release disk: the boot file as "melee64" (packed), the mode
# programs, then the ships' files
MODE_PRGS = melee=melee.pk battle=battle.pk
d64: prgs bootp.prg ovl
	MODE_PRGS="$(MODE_PRGS)" sh tools/mkd64.sh bootp.prg
	$(PYTHON) tools/chkdata.py melee64.d64 ovl $(MODE_PRGS)

# the sound files and the disk (tools/chkdata.py; d64 runs it)
chkdata:
	$(PYTHON) tools/chkdata.py melee64.d64 ovl $(MODE_PRGS)

# the disk, not the prg alone: the ships load from it
run: d64
	x64sc -pal -autostart melee64.d64

# a benchmark build's disk: the prg (packed, as on the release disk: it
# would not fit unpacked beside the pictures), the ships and its own
# overlays (linked against its labels)
BENCH_D64 = sh tools/mkovl.sh $(1).lbl ovl_$(1) >/dev/null && \
	    $(PYTHON) tools/pack.py $(1).prg $(1)p.prg >/dev/null && \
	    sh tools/mkd64.sh $(1)p.prg ovl_$(1) $(1).d64 >/dev/null

# run the benchmark in VICE, compare its checksum with the host build
vice-bench: melee64_perf.prg game_main_host $(OVL_DEP)
	$(call BENCH_D64,melee64_perf)
	sh tools/vicebench.sh melee64_perf.prg melee64_perf.lbl bench melee64_perf.d64

# the benchmark battle with the render check (slow: hashes 5 KB per step);
# without the loading screens' pictures (no room beside the check; the
# battle screen clears what one leaves, so the hashes are the same)
RCHK_SRC = $(filter-out game/pic_c64.s,$(C64_SRC))
melee64_rchk.prg: $(C64_SRC) $(PERF_SRC) $(GAME_HDR) melee64.cfg
	$(CL65) $(CL65FLAGS) -m melee64_rchk.map -Ln melee64_rchk.lbl -DMELEE64_PERF \
	    -DMELEE64_RCHK -o $@ $(RCHK_SRC) $(PERF_SRC)
	@rm -f game/*.o *.o

# the benchmark battle without the phase timers: release frame rate
melee64_fps.prg: $(C64_SRC) $(PERF_SRC) $(GAME_HDR) melee64.cfg
	$(CL65) $(CL65FLAGS) -m melee64_fps.map -Ln melee64_fps.lbl -DMELEE64_PERF \
	    -DMELEE64_FPS -o $@ $(C64_SRC) $(PERF_SRC)
	@rm -f game/*.o *.o

vice-fps: melee64_fps.prg game_main_host $(OVL_DEP)
	$(call BENCH_D64,melee64_fps)
	sh tools/vicebench.sh melee64_fps.prg melee64_fps.lbl bench melee64_fps.d64

vice-rchk: melee64_rchk.prg game_main_host $(OVL_DEP)
	$(call BENCH_D64,melee64_rchk)
	sh tools/vicebench.sh melee64_rchk.prg melee64_rchk.lbl bench melee64_rchk.d64

# the race code benchmarks: CPU-vs-CPU battles of race code ships (two
# fleet sets, MELEE64_RBENCH=1/2) loaded from a disk of their own, with
# overlays linked against that build; the checksum at the end of the
# battle must equal the host build's (game_main_host bench race<n>)
melee64_rbench1.prg melee64_rbench2.prg: $(C64_SRC) $(PERF_SRC) $(GAME_HDR) melee64.cfg
	$(CL65) $(CL65FLAGS) -m $(@:.prg=.map) -Ln $(@:.prg=.lbl) -DMELEE64_PERF \
	    -DMELEE64_FPS -DMELEE64_RBENCH=$(subst .prg,,$(subst melee64_rbench,,$@)) \
	    -o $@ $(C64_SRC) $(PERF_SRC)
	@rm -f game/*.o *.o

# the race benchmarks with the render check (slow: ~30 min per battle);
# a mismatch names the first traced step whose render hash differs
melee64_rchk_race1.prg melee64_rchk_race2.prg: $(C64_SRC) $(PERF_SRC) $(GAME_HDR) melee64.cfg
	$(CL65) $(CL65FLAGS) -m $(@:.prg=.map) -Ln $(@:.prg=.lbl) -DMELEE64_PERF \
	    -DMELEE64_FPS -DMELEE64_RCHK \
	    -DMELEE64_RBENCH=$(subst .prg,,$(subst melee64_rchk_race,,$@)) \
	    -o $@ $(RCHK_SRC) $(PERF_SRC)
	@rm -f game/*.o *.o

vice-race-rchk: melee64_rchk_race1.prg melee64_rchk_race2.prg game_main_host $(OVL_DEP)
	$(call BENCH_D64,melee64_rchk_race1)
	VB_TRIES=1800 sh tools/vicebench.sh melee64_rchk_race1.prg melee64_rchk_race1.lbl "bench race1" melee64_rchk_race1.d64
	$(call BENCH_D64,melee64_rchk_race2)
	VB_TRIES=1800 sh tools/vicebench.sh melee64_rchk_race2.prg melee64_rchk_race2.lbl "bench race2" melee64_rchk_race2.d64

vice-race: melee64_rbench1.prg melee64_rbench2.prg game_main_host $(OVL_DEP)
	$(call BENCH_D64,melee64_rbench1)
	sh tools/vicebench.sh melee64_rbench1.prg melee64_rbench1.lbl "bench race1" melee64_rbench1.d64
	$(call BENCH_D64,melee64_rbench2)
	sh tools/vicebench.sh melee64_rbench2.prg melee64_rbench2.lbl "bench race2" melee64_rbench2.d64

# Boots the PRG in a real (emulated) PAL C64 and saves a screenshot after
# ~25 emulated seconds.  No window needed beyond VICE's own.
vice-test: melee64.prg
	x64sc -pal -default -warp -silent +sound -autostartprgmode 1 \
	    -limitcycles 25000000 -exitscreenshot vice_menu.png \
	    -autostart melee64.prg || true
	@ls -l vice_menu.png

# --- mode programs (C64FULLUQMPORT.md section 5) -------------------------
#
# The release disk holds separate programs instead of one: the boot file
# (boot.prg, on the disk as "melee64") installs the resident block
# (game/res64.h, res.bin) and starts MELEE (the SuperMelee menu), which
# switches to BATTLE for each battle, and back.  Both are packed to load
# just below the resident block (tools/pack.py --stream).
#
#   make prgs       the resident block, the boot file and the programs,
#                   with each program's free RAM
RES_BASE    = 0xB200
PRG_FLAGS   = -t c64 -C prg.cfg -Ors -I.
# UQM64's programs end below its worlds' list (game/res64.h RES_LOW)
RES_LOW     = 0xB180
# UQM64: the resident block's loader blinks the border (game/res_c64.s);
# disk_c64.s puts the border back after a program's own load
LD_BLINK    = --asm-define LD_BLINK
UQM_PRG_FLAGS = $(PRG_FLAGS) -Wl -D,__HIMEM__=$(RES_LOW) $(LD_BLINK)
# assembled and linked with ld65 alone (no C library), failing on a warning
ASLINK      = sh tools/aslink.sh
PRG_ASM     = game/crt0_prg.s game/stack_c64.s game/irq_c64.s \
              game/music_c64.s game/keys_c64.s game/text_c64.s
MELEE_SRC   = game/menu64.c game/ships64.c game/text64.c game/game64.c \
              game/input_c64.c display_c64.c game/main_c64.c $(PRG_ASM)
BATTLE_SRC  = game/crt0_prg.s $(filter-out game/menu64.c,$(C64_SRC))
# UQM64's BATTLE (battlec): SuperMelee's and the campaign's battles
# (UQM_CAMP: game/camp64.c, the overlay "camp" from game/campovl64.c)
# (no ship pictures while a ship loads: data/pics is MELEE64's only)
BATTLEC_SRC = $(filter-out game/pic_c64.s,$(BATTLE_SRC)) game/camp64.c \
              game/reloc_c64.s

prgs: boot.prg melee.pk battle.pk battlec.pk

res.bin: game/res_c64.s game/unpack.inc res.cfg tools/aslink.sh
	$(ASLINK) res.cfg $@ game/res_c64.s -D RES_PRGS=2
resuqm.bin: game/res_c64.s game/unlzb.inc res.cfg tools/aslink.sh
	$(ASLINK) res.cfg $@ game/res_c64.s

# the switch's unpacker (game/unlzb.inc) on the host, in a 6502 emulator:
# UQM64's mode programs unpacked as the switch does, against
# tools/lzb.py's decode, and its cycles per byte (tools/unlzbcheck.py)
UNLZB_PKS = hyper.pk solarsys.pk orbit.pk lander.pk comm.pk battlec.pk \
            slides.pk
unlzb_host.bin: tools/unlzb_host.s game/unlzb.inc res.cfg tools/aslink.sh
	$(ASLINK) res.cfg $@ tools/unlzb_host.s
unlzbcheck: unlzb_host.bin $(UNLZB_PKS) tools/unlzbcheck.py tools/m6502.py \
            tools/lzb.py
	$(PYTHON) tools/unlzbcheck.py unlzb_host.bin $(UNLZB_PKS)

# SOLARSYS's ss_scale7 (game/scale_c64.s) in the 6502 emulator against
# ss64.c's ss_scale, every value at every shift (tools/scalecheck.py)
scale_host.bin: tools/scale_host.s game/scale_c64.s res.cfg tools/aslink.sh
	$(ASLINK) res.cfg $@ tools/scale_host.s
scalecheck: scale_host.bin tools/scalecheck.py tools/m6502.py
	$(PYTHON) tools/scalecheck.py scale_host.bin

# the lander's assembler (game/lnd_c64.s) in the 6502 emulator against
# what it is to do (tools/lndcheck.py)
lnd_host.bin: tools/lnd_host.s tools/lnd_host.cfg game/lnd_c64.s
	ca65 -t c64 -o lnd_host.o tools/lnd_host.s
	ca65 -t c64 -o lnd_host_l.o game/lnd_c64.s
	ld65 -C tools/lnd_host.cfg -Ln lnd_host.lbl -o $@ \
	    lnd_host.o lnd_host_l.o
	@rm -f lnd_host.o lnd_host_l.o
lndcheck: lnd_host.bin tools/lndcheck.py tools/m6502.py
	$(PYTHON) tools/lndcheck.py lnd_host.bin lnd_host.lbl

# bitmap64.c's ovals (game/bm_c64.s: a large oval walked only where it may
# show) in the 6502 emulator against the whole walk (tools/ovalcheck.py)
oval_host.bin: tools/oval_host.s tools/oval_host.cfg game/bm_c64.s game/sqrt_c64.s
	ca65 -t c64 -o oval_host.o tools/oval_host.s
	ca65 -t c64 -D NO_STARMAP -D NO_LINES -o oval_host_b.o game/bm_c64.s
	ca65 -t c64 -o oval_host_s.o game/sqrt_c64.s
	ld65 -C tools/oval_host.cfg -Ln oval_host.lbl -o $@ \
	    oval_host.o oval_host_b.o oval_host_s.o c64.lib
	@rm -f oval_host.o oval_host_b.o oval_host_s.o
ovalcheck: oval_host.bin tools/ovalcheck.py tools/m6502.py
	$(PYTHON) tools/ovalcheck.py oval_host.bin

drive.bin: game/drive.s drive.cfg tools/aslink.sh
	$(ASLINK) drive.cfg $@ game/drive.s -D DRIVE=1541
drive81.bin: game/drive.s game/hseed.inc drive.cfg tools/aslink.sh
	$(ASLINK) drive.cfg $@ game/drive.s -D DRIVE=1581

boot.prg: game/boot_c64.s res.bin drive.bin boot.cfg tools/aslink.sh
	$(ASLINK) boot.cfg $@ game/boot_c64.s -D FIRST_PRG=0 -D DRIVE=1541

# the boot file as it goes on the disk: packed (a self-unpacking program)
bootp.prg: boot.prg tools/pack.py tools/unpack_c64.s game/unpack.inc
	$(PYTHON) tools/pack.py boot.prg $@

melee.prg: $(MELEE_SRC) $(GAME_HDR) prg.cfg
	$(CL65) $(PRG_FLAGS) -DPRG_MELEE --asm-define NO_BATTLE -m melee.map \
	    -Ln melee.lbl -o $@ $(MELEE_SRC)
	@rm -f game/*.o *.o
	@$(PYTHON) tools/prginfo.py $@ melee.map $(RES_BASE)

# UQM64's SuperMelee (C64FULLUQMPORT.md section 7.1): MELEE's menu with
# a way back to the title (UQM_MELEE), on disk 2 (uqm64s.d81) with
# MELEE64's BATTLE, both packed for UQM64's resident block (lzb)
melee_u.prg: $(MELEE_SRC) game/disk_c64.s $(GAME_HDR) prg.cfg
	$(CL65) $(UQM_PRG_FLAGS) -DPRG_MELEE -DUQM_MELEE --asm-define NO_BATTLE \
	    --asm-define RESIDENT -m melee_u.map -Ln melee_u.lbl -o $@ \
	    $(MELEE_SRC) game/disk_c64.s
	@$(PYTHON) tools/prginfo.py $@ melee_u.map $(RES_LOW)
# (MELEE64's BATTLE with the ships' warp in, B64_WARP (UQM_WARP): it
# ends below RES_LOW too, as checked; its race overlays ovlu/)
battle_u.prg: $(BATTLE_SRC) $(GAME_HDR) prg.cfg
	$(CL65) $(PRG_FLAGS) -DPRG_BATTLE -DUQM_WARP --asm-define RESIDENT \
	    --asm-define WARP -m battle_u.map -Ln battle_u.lbl \
	    -o $@ $(BATTLE_SRC)
	@rm -f game/*.o *.o
	@$(PYTHON) tools/prginfo.py $@ battle_u.map $(RES_LOW)
battle_u.pk: battle_u.prg tools/pack.py tools/lzb.py
	$(PYTHON) tools/pack.py --stream $(RES_LOW) --hi --ent --lzb $< $@

battle.prg: $(BATTLE_SRC) $(GAME_HDR) prg.cfg
	$(CL65) $(PRG_FLAGS) -DPRG_BATTLE --asm-define RESIDENT -m battle.map \
	    -Ln battle.lbl \
	    -o $@ $(BATTLE_SRC)
	@rm -f game/*.o *.o
	@$(PYTHON) tools/prginfo.py $@ battle.map $(RES_BASE)
battlec.prg: $(BATTLEC_SRC) $(GAME_HDR) prg.cfg
	$(CL65) $(UQM_PRG_FLAGS) -DPRG_BATTLE -DUQM_CAMP --asm-define RESIDENT \
	    --asm-define WARP --asm-define UQM_CAMP -m battlec.map -Ln battlec.lbl \
	    -o $@ $(BATTLEC_SRC)
	@rm -f game/*.o *.o
	@$(PYTHON) tools/prginfo.py $@ battlec.map $(RES_LOW)

# the switch test: PRG_AUTOTEST builds of both programs (no player: CPU
# battles of 100 steps), their overlays and a disk of their own; VICE
# with a 1541's true drive emulation reports each switch's time
# (tools/viceswitch.sh)
melee_t.prg: $(MELEE_SRC) $(GAME_HDR) prg.cfg
	$(CL65) $(PRG_FLAGS) -DPRG_MELEE -DPRG_AUTOTEST --asm-define NO_BATTLE \
	    -m melee_t.map -Ln melee_t.lbl -o $@ $(MELEE_SRC)
	@rm -f game/*.o *.o
# (no loading pictures, MELEE64_NOPIC: with them the disk was a block
# over a D64's 664; they load in BATTLE, after the switch that is timed)
battle_t.prg: $(BATTLE_SRC) $(GAME_HDR) prg.cfg
	$(CL65) $(PRG_FLAGS) -DPRG_BATTLE -DPRG_AUTOTEST -DMELEE64_NOPIC \
	    --asm-define RESIDENT -m battle_t.map \
	    -Ln battle_t.lbl -o $@ $(BATTLE_SRC)
	@rm -f game/*.o *.o
melee64_switch.d64: bootp.prg melee_t.pk battle_t.pk $(OVL_DEP)
	sh tools/mkovl.sh battle_t.lbl ovl_switch >/dev/null
	MODE_PRGS="melee=melee_t.pk battle=battle_t.pk" NO_PICS=1 \
	    sh tools/mkd64.sh bootp.prg ovl_switch $@ >/dev/null
# SW_LIMIT_S: the slowest switch allowed.  Measured (phase 0, 1541,
# fast loader, unpacking while loading): MELEE 25 blocks 5-7 s, BATTLE 81
# blocks 10.2 s; C64FULLUQMPORT.md section 4 has what brings them under 5.
vice-switch: melee64_switch.d64
	SW_LIMIT_S=11 sh tools/viceswitch.sh melee64_switch.d64

# the same with the KERNAL's LOAD (no 1541: VICE's virtual drive, as an
# SD2IEC or another drive would be): the fallback must work too
vice-switch-kernal: melee64_switch.d64
	SW_LIMIT_S=11 sh tools/viceswitch.sh melee64_switch.d64 +drive8truedrive -trapdevice8

# a mode program packed for the resident block's switch: MELEE64's in the
# bit format (res.bin), UQM64's in tools/lzb.py's byte format (resuqm.bin:
# about 5 times faster to unpack), to end at RES_LOW
MELEE_PKS = melee.pk battle.pk melee_t.pk battle_t.pk
$(MELEE_PKS): %.pk: %.prg tools/pack.py tools/unpack_c64.s game/unpack.inc
	$(PYTHON) tools/pack.py --stream $(RES_BASE) --hi --ent $< $@
%.pk: %.prg tools/pack.py tools/lzb.py
	$(PYTHON) tools/pack.py --stream $(RES_LOW) --hi --ent --spr --top --lzb $< $@

# --- UQM64 (C64FULLUQMPORT.md): the full game ----------------------------
#
#   make uqm64          uqm64.d81 (the full game's format, section 4): the
#                       boot, which starts STARMAP, and the programs so far
#   make run-uqm64      ... in VICE (1581)
#   make uqm-test       host (part of make test): the port's events give
#                       the hashes evcheck recorded; the starmap renders
#   make evcheck        host: the port's events against UQM's own clock.c
#                       and gameev.c, every day (tools/evoracle; needs
#                       ../uqm)
#   make vice-ev        C64: the port's events against the host's
#   make vice-starmap   C64: the starmap's renders against the host's
#                       (-prof: and the cycles of sm_draw's parts)
#   make uqm-data       data/state64.h, stars64.h, plan64.h, fleet64.h,
#                       tiny64.h anew from ../uqm
UQM_DIR     = ../uqm
UQM_ASM     = game/crt0_prg.s game/stack_c64.s game/irq_c64.s \
              game/music_c64.s game/keys_c64.s game/kbd_c64.s game/bm_c64.s \
              game/rand_c64.s game/sqrt_c64.s
GSTATE_SRC  = game/gstate64.c game/gnew64.c game/clock64.c game/gameev64.c \
              game/gameevr64.c
# the solar systems' generators (tools/sysoracle checks them)
SYS_SRC     = game/sysgen64.c game/sysspec64.c game/plan64.c game/grp64.c
UQM_DATA    = data/state64.h data/stars64.h data/fleet64.h data/tiny64.h \
              data/plan64.h
STARMAP_SRC = game/main_starmap.c game/starmap64.c game/smsearch64.c game/stars64.c \
              game/bitmap64.c game/input_c64.c $(GSTATE_SRC) $(UQM_ASM)

starmap.prg: $(STARMAP_SRC) $(GAME_HDR) $(UQM_DATA) prg.cfg
	$(CL65) $(UQM_PRG_FLAGS) -DPRG_STARMAP --asm-define NO_BATTLE \
	    -m starmap.map -Ln starmap.lbl -o $@ $(STARMAP_SRC)
	@rm -f game/*.o *.o
	@$(PYTHON) tools/prginfo.py $@ starmap.map $(RES_LOW)

# the render check (SM_RCHK: game/smtest64.c instead of the player)
starmap_t.prg: $(STARMAP_SRC) game/smtest64.c $(GAME_HDR) $(UQM_DATA) prg.cfg
	$(CL65) $(UQM_PRG_FLAGS) -DPRG_STARMAP -DSM_RCHK --asm-define NO_BATTLE \
	    -m starmap_t.map -Ln starmap_t.lbl -o $@ $(STARMAP_SRC) \
	    game/smtest64.c
	@rm -f game/*.o *.o

# ... with SM_PROF: the cycles of sm_draw's parts too (vice-starmap-prof)
starmap_p.prg: $(STARMAP_SRC) game/smtest64.c $(GAME_HDR) $(UQM_DATA) prg.cfg
	$(CL65) $(UQM_PRG_FLAGS) -DPRG_STARMAP -DSM_RCHK -DSM_PROF \
	    --asm-define NO_BATTLE -m starmap_p.map -Ln starmap_p.lbl -o $@ \
	    $(STARMAP_SRC) game/smtest64.c
	@rm -f game/*.o *.o

# SOLARSYS (C64FULLUQMPORT.md §7.6): a solar system's flight.  The
# physics in C (PH_C), as HYPER's.  No star table (STARS64_CUR): the
# system's star comes in the game state (HYPER's uqm_set_star).  The
# orbit is ORBIT's (SS_FLIGHT: the generators' flight parts alone).
# The special systems' generators are overlays (SS_OVL_MAIN;
# ssovl/ssfl1..6, tools/mkssovl.sh), loaded into $C800-$CAFF when a
# system needs one ($C400: the flagship's sprites, the check's record
# instead; $CB00-$CFFF: the IP groups' arrays, prg.cfg SSRAM); the loader
# (RESIDENT) saves its 768 bytes at the bitmap's start (DISK_SAVE),
# which the new system's view draws over
SS_SRC      = game/ss64.c game/ipgrp64.c game/ssr64.c game/ipdraw64.c game/ip64.c \
              game/grpinit64.c $(SYS_SRC)
# (the battles: not in the trip, SS_TRIP, it has no room)
SS_CAMP     = game/campcall64.c game/campsys64.c
SOLARSYS_SRC = game/main_solarsys.c $(SS_SRC) game/physics64.c \
              $(SS_CAMP) \
              game/bitmap64.c game/input_c64.c \
              $(filter-out game/gnew64.c,$(GSTATE_SRC)) \
              game/crt0_prg.s game/stack_c64.s game/irq_c64.s \
              game/keys_c64.s game/bm_c64.s game/rand_c64.s \
              game/phys_c64.s game/disk_c64.s game/io_c64.s game/sqrt_c64.s \
              game/sine_c64.s game/scale_c64.s game/ssr_c64.s
SS_DATA     = $(UQM_DATA) data/ip64.h data/ipicon64.h data/ssstar64.h
# (IP64_MASK_IO, PLAN64_IO, IO_STAGE: the masks and the planet data in
# the RAM under the I/O, prg.cfg IODATA; the file's part for it:
# solarsys*.prg.hi.  The entry code: ENTRY, solarsys*.prg.ent)
SS_FLAGS    = -DPRG_SOLARSYS -DPH_C -DPH_SINE_ASM -DSTARS64_CUR -DSS_FLIGHT \
              -DIP64_MASK_IO -DPLAN64_IO -DRAND_FAST
SS_ASBASE   = --asm-define BM_XOR --asm-define NO_BATTLE --asm-define NO_STARMAP --asm-define NO_LINES \
              --asm-define RESIDENT --asm-define DISK_SAVE=0xE000
SS_ASFLAGS  = $(SS_ASBASE) --asm-define NO_MUSIC
# the game's SOLARSYS plays UQM's space tune (C64FULLUQMPORT.md section
# 7.16): the player (MUS_LITE) and the tune in the program (its check's
# build, solarsys_t, has none: SS_ASFLAGS)
SS_MUS      = game/music_c64.s game/ssmus_c64.s
SS_MUSFLAGS = $(SS_ASBASE) -DMUS_MODE --asm-define MUS_MODE --asm-define MUS_LITE
SS_MUSDEP   = $(SS_MUS) game/music64.h uqmmusic/stamp
SS_IOFLAGS  = --asm-define IO_STAGE
# (SOLARSYS's and ORBIT's: TFB_Random without the division,
# game/rand_c64.s; SS_FLAGS and OR_FLAGS have its -DRAND_FAST)
SS_RAND     = --asm-define RAND_FAST --asm-define RAND_SHIFT
SS_OVL_DEP  = game/sysspec64.c game/sysgen64.h game/ssovl_c64.s ssovl.cfg \
              tools/mkssovl.sh tools/mksyms.py

# The rare game events (game/gameevr64.c: the missions, the Kohr-Ah's
# frenzy, ...) in HYPER and SOLARSYS: a file loaded into a slot when one
# falls due (gameev64.c GEV_LOAD, tools/mkgev.sh), which leaves the
# programs room.  HYPER's slot: after its code under the KERNAL (hyper.cfg
# GEVSLOT, GEV_HY_SIZE bytes); SOLARSYS's: its bitmap after the loader's
# save, which it draws anew after.  The checks' builds (hyper_t,
# solarsys_t) keep them linked.
GEV_HY_SIZE  = 0x0E50                # (gevh: 3639; 0E80 until HYPER's
                                     # stub_message went under the KERNAL)
GEV_HY_FLAGS = -DGEV_LOAD --asm-define GEV_SIZE=$(GEV_HY_SIZE) \
               --asm-include-dir game $(HY_MUSFLAGS)
# HYPER's music (C64FULLUQMPORT.md section 7.16): no room in the program,
# so the player and UQM's tune (hyperspace's, QuasiSpace's) are a file
# in the same slot (game/hymusovl_c64.s, tools/mkhymus.sh; main_hyper.c
# mus_load loads it again after an event's file)
HY_MUSFLAGS  = -DHY_MUSIC --asm-define HY_MUSIC
HY_MUSDEP    = game/hymusovl_c64.s game/music_c64.s ssovl.cfg \
               tools/mkhymus.sh tools/gevpack.py tools/lzb.py uqmmusic/stamp
GEV_SS_SIZE  = 0x1C40
GEV_SS_FLAGS = -DGEV_LOAD --asm-define GEV_SLOT=0xE300 \
               --asm-define GEV_SIZE=$(GEV_SS_SIZE) --asm-include-dir game \
               $(PN_FLAGS)
# the game's SOLARSYS's panel as UQM's status panel (ipdraw64.h
# SS_PANEL): its picture the file spnl (game/sspanel_c64.s,
# tools/mkspnl.sh, data/panel64.inc from tools/mkpanel.py), in the
# events' slot's first PN_SIZE bytes (below the picture's first panel
# byte, $EC40: ipdraw64.h PN_CY 9, PN_X)
PN_SIZE      = 0x0938
PN_FLAGS     = -DSS_PANEL --asm-define PN_SIZE=$(PN_SIZE)
PN_DEP       = game/sspanel_c64.s game/pnovl_c64.s data/panel64.inc ssovl.cfg \
               tools/mkspnl.sh tools/mksyms.py tools/gevpack.py tools/lzb.py
data/panel64.inc: tools/mkpanel.py
	$(PYTHON) tools/mkpanel.py $(UQM_DIR)/content/base $@
GEV_DEP      = game/gameevr64.c game/gevovl_c64.s ssovl.cfg tools/mkgev.sh \
               tools/mksyms.py tools/gevpack.py tools/lzb.py
# SOLARSYS's sources with the slot instead of the events
GEV_SS_SRC   = $(filter-out game/gameevr64.c,$(SOLARSYS_SRC)) game/gev_c64.s
solarsys.prg: $(GEV_SS_SRC) game/unlzb.inc $(GAME_HDR) $(SS_DATA) prg.cfg $(SS_MUSDEP)
	$(CL65) $(UQM_PRG_FLAGS) $(SS_FLAGS) -DSS_OVL_MAIN $(SS_MUSFLAGS) $(SS_RAND) $(SS_IOFLAGS) \
	    $(GEV_SS_FLAGS) -m solarsys.map -Ln solarsys.lbl -o $@ $(GEV_SS_SRC) $(SS_MUS)
	@rm -f game/*.o *.o
	@$(PYTHON) tools/prginfo.py $@ solarsys.map $(RES_LOW)
# its overlays, linked against its labels
ssovl/ssfl1: solarsys.prg $(SS_OVL_DEP)
	sh tools/mkssovl.sh solarsys.lbl ssovl ssfl 0xC800 0x300 $(SS_FLAGS)
gev/gevs: solarsys.prg $(GEV_DEP)
	sh tools/mkgev.sh solarsys.lbl $@ $(GEV_SS_SIZE) $(SS_FLAGS)
gev/spnl: solarsys.prg $(PN_DEP)
	sh tools/mkspnl.sh solarsys.lbl $@ $(PN_SIZE)

# the flight check (SS_RCHK: game/sstest64.c instead of the player;
# SS_NO_EVENTS: the game's events do nothing, as test_solarsys's: they
# are vice-ev's, and the program has no room for them)
solarsys_t.prg: $(SOLARSYS_SRC) game/sstest64.c $(GAME_HDR) $(SS_DATA) \
                prg.cfg
	$(CL65) $(UQM_PRG_FLAGS) $(SS_FLAGS) -DSS_OVL_MAIN -DSS_RCHK -DSS_NO_EVENTS $(SS_XFLAGS) \
	    $(SS_ASFLAGS) $(SS_RAND) $(SS_IOFLAGS) -m solarsys_t.map -Ln solarsys_t.lbl -o $@ $(SOLARSYS_SRC) \
	    game/sstest64.c game/gnew64.c
	@rm -f game/*.o *.o
	@$(PYTHON) tools/prginfo.py $@ solarsys_t.map $(RES_LOW)
# its entry code again for each system it visits (game/sstest64.c: the
# flight's drawing takes its RAM): a PRG for disk_load
solarsys_t.ent.prg: solarsys_t.prg
	$(PYTHON) -c "import sys; d = open('solarsys_t.prg.ent', 'rb').read(); \
	    open('$@', 'wb').write(bytes([0, 0xE3]) + d)"
ssovl_t/ssfl1: solarsys_t.prg $(SS_OVL_DEP)
	sh tools/mkssovl.sh solarsys_t.lbl ssovl_t ssfl 0xC800 0x300 $(SS_FLAGS)

# ORBIT (C64FULLUQMPORT.md §7.6): the orbit of the world SOLARSYS left,
# its conversations, the planet report (later the scans, the lander).
# The whole generators: overlays orovl/ssgen1..6 in $C400-$CFFF
OR_SRC      = game/orbit64.c game/orbr64.c game/side64.c game/ipdraw64.c game/ip64.c \
              $(SYS_SRC)
ORBIT_SRC   = game/main_orbit.c game/worlds64.c game/wlplay64.c $(OR_SRC) game/physics64.c game/bitmap64.c \
              game/input_c64.c game/campcall64.c game/campsys64.c \
              $(filter-out game/gnew64.c,$(GSTATE_SRC)) \
              game/crt0_prg.s game/stack_c64.s game/irq_c64.s \
              game/keys_c64.s game/kbd_c64.s game/bm_c64.s game/rand_c64.s \
              game/phys_c64.s game/disk_c64.s game/io_c64.s game/sqrt_c64.s \
              game/orbtick_c64.s game/ls_c64.s
# (as SOLARSYS's: the planet data under the I/O, the file's part
# orbit*.prg.hi; no masks: the turning planet, game/orbsph64.h)
OR_FLAGS    = -DPRG_ORBIT -DPH_C -DSTARS64_CUR -DIP64_MASK_IO -DPLAN64_IO \
              -DRAND_FAST
OR_ASFLAGS  = --asm-define IO_NO_MASK --asm-define NO_OVAL $(SS_RAND) \
              --asm-define LSM_ORBIT
# cc65's run-time routines the overlays (orbtopo, orbsph) take from the
# program's labels: linked into it although its own code no longer calls
# them (C64FULLUQMPORT.md section 5.6)
OR_LDFLAGS  = -Wl --force-import,toslong,--force-import,tossubeax,--force-import,mulax6

# its music (C64FULLUQMPORT.md section 7.16): the player (MUS_LITE) and
# the orbit's tune, as long as fits (tools/mkmusic.py orbit_o), in the
# program
OR_MUS      = game/music_c64.s game/orbmus_c64.s
# the game's ORBIT and the trip's: the clock and the events a file, gevo
# (game/orbclk64.c: ORBIT moves the clock once in a game); ORB_GEV= keeps
# them in the program (as the check's, orbit_t)
ORB_GEV    ?= -DORB_GEV
ORBIT_GSRC  = $(if $(ORB_GEV),$(filter-out game/gameev64.c game/gameevr64.c,$(ORBIT_SRC)),$(ORBIT_SRC))
orbit.prg: $(ORBIT_SRC) $(GAME_HDR) $(SS_DATA) prg.cfg $(OR_MUS) \
           game/music64.h uqmmusic/stamp data/halo64.h
	$(CL65) $(UQM_PRG_FLAGS) $(OR_FLAGS) $(ORB_GEV) -DSS_OVL_MAIN $(SS_ASBASE) $(MUS_MODE) \
	    --asm-define MUS_LITE $(SS_IOFLAGS) $(OR_ASFLAGS) -DOR_GLOW --asm-define OR_GLOW \
	    $(OR_LDFLAGS) -m orbit.map -Ln orbit.lbl -o $@ $(ORBIT_GSRC) $(OR_MUS)
	@rm -f game/*.o *.o
	@$(PYTHON) tools/prginfo.py $@ orbit.map $(RES_LOW)
orovl/ssgen1: orbit.prg $(SS_OVL_DEP)
	sh tools/mkssovl.sh orbit.lbl orovl ssgen 0xC400 0xC00 $(OR_FLAGS)

# the turning planet's overlays (game/orbsph64.h, orbovl.cfg), linked
# against a program's labels: $(1) the program; $(1)ovl/orbtopo (the half
# map: game/topo64.c, its own TFB_Random with the table) and orbsph
define orb_ovl
	mkdir -p $(1)ovl
	$(PYTHON) tools/mksyms.py $(1).lbl $(1)ovl/syms.s _TFB_Random _tfb_step _tfb_init
	ca65 -t c64 -o $(1)ovl/syms.o $(1)ovl/syms.s
	ca65 -t c64 -o $(1)ovl/thdr.o game/orbovl_c64.s
	ca65 -t c64 -D SPH -o $(1)ovl/shdr.o game/orbovl_c64.s
	cc65 -t c64 -Ors -I. -DPRG_ORBIT -o $(1)ovl/otopo.s game/orbtopo64.c
	ca65 -t c64 -o $(1)ovl/otopo.o $(1)ovl/otopo.s
	cc65 -t c64 -Ors -I. -DPRG_ORBIT -o $(1)ovl/topo.s game/topo64.c
	ca65 -t c64 -o $(1)ovl/topo.o $(1)ovl/topo.s
	ca65 -t c64 -D TOPO_HALF -o $(1)ovl/topoa.o game/topo_c64.s
	ca65 -t c64 -D RAND_FAST -D RAND_TAB=0xE000 -D RAND_FUSED -o $(1)ovl/rand.o game/rand_c64.s
	ca65 -t c64 -o $(1)ovl/otopoa.o game/orbtopo_c64.s
	ld65 -C orbovl.cfg -m $(1)ovl/orbtopo.map -o $(1)ovl/orbtopo.raw \
	    $(1)ovl/thdr.o $(1)ovl/otopo.o $(1)ovl/otopoa.o $(1)ovl/topo.o \
	    $(1)ovl/topoa.o $(1)ovl/rand.o $(1)ovl/syms.o c64.lib
	$(PYTHON) tools/omain.py $(1).map
	cc65 -t c64 -Ors -I. -DPRG_ORBIT -o $(1)ovl/osph.s game/orbsph64.c
	ca65 -t c64 -o $(1)ovl/osph.o $(1)ovl/osph.s
	ca65 -t c64 -o $(1)ovl/orend.o game/orbrend_c64.s
	ca65 -t c64 -o $(1)ovl/osphr.o game/orbsphr_c64.s
	ld65 -C orbsph.cfg -m $(1)ovl/orbsph.map -o $(1)ovl/orbsph.raw \
	    $(1)ovl/shdr.o $(1)ovl/osph.o $(1)ovl/osphr.o $(1)ovl/orend.o \
	    $(1)ovl/syms.o c64.lib
	ca65 -t c64 -I game -o $(1)ovl/topunp.o game/topunp_c64.s
	ld65 -C orbunp.cfg -o $(1)ovl/orbunp.bin $(1)ovl/topunp.o $(1)ovl/syms.o
	$(PYTHON) tools/toppack.py --stub $(1)ovl/orbunp.bin $(1)ovl/orbtopo.raw \
	    $(1)ovl/orbtopo
	$(PYTHON) tools/toppack.py --stub $(1)ovl/orbunp.bin $(1)ovl/orbsph.raw \
	    $(1)ovl/orbsph
endef
# ORBIT's file gevo (ORB_GEV: game/orbclk64.c, the clock and the
# events, at ORB_OVL_AT, packed as orbtopo): $(1) the program, $(2) its
# C defines
define orb_gevo
	cc65 -t c64 -Ors -I. $(2) -DORB_GEV_OVL -o $(1)ovl/oclk.s game/orbclk64.c
	ca65 -t c64 -o $(1)ovl/oclk.o $(1)ovl/oclk.s
	cc65 -t c64 -Ors -I. $(2) -DORB_GEV_OVL -o $(1)ovl/clock.s game/clock64.c
	ca65 -t c64 -o $(1)ovl/clock.o $(1)ovl/clock.s
	cc65 -t c64 -Ors -I. $(2) -DORB_GEV_OVL -o $(1)ovl/gev.s game/gameev64.c
	ca65 -t c64 -o $(1)ovl/gev.o $(1)ovl/gev.s
	cc65 -t c64 -Ors -I. $(2) -DORB_GEV_OVL -o $(1)ovl/gevr.s game/gameevr64.c
	ca65 -t c64 -o $(1)ovl/gevr.o $(1)ovl/gevr.s
	ca65 -t c64 -D CLK -o $(1)ovl/chdr.o game/orbovl_c64.s
	$(PYTHON) tools/mksyms.py $(1).lbl $(1)ovl/csyms.s _MoveGameClockDays
	ca65 -t c64 -o $(1)ovl/csyms.o $(1)ovl/csyms.s
	ld65 -C orbovl.cfg -m $(1)ovl/gevo.map -o $(1)ovl/gevo.raw \
	    $(1)ovl/chdr.o $(1)ovl/oclk.o $(1)ovl/clock.o $(1)ovl/gev.o \
	    $(1)ovl/gevr.o $(1)ovl/csyms.o c64.lib
	$(PYTHON) tools/toppack.py --stub $(1)ovl/orbunp.bin $(1)ovl/gevo.raw \
	    $(1)ovl/gevo
endef
ORB_GEV_DEP = game/orbclk64.c game/clock64.c game/gameev64.c game/gameevr64.c \
              game/gstate64.h data/stars64.h
ORB_OVL_DEP = game/orbtopo64.c game/orbtopo_c64.s game/orbsph64.c game/orbsph64.h \
              tools/omain.py \
              game/topunp_c64.s game/unlzb.inc orbunp.cfg tools/toppack.py \
              tools/lzb.py \
              game/orbsphr_c64.s \
              game/orbovl_c64.s game/orbrend_c64.s game/topo64.c \
              game/topo64.h game/topo_c64.s game/rand_c64.s orbovl.cfg \
              orbsph.cfg \
              data/sphere64.h data/lander64.h data/plan64.h
orbitovl/orbtopo: orbit.prg $(ORB_OVL_DEP) $(ORB_GEV_DEP)
	$(call orb_ovl,orbit)
	$(if $(ORB_GEV),$(call orb_gevo,orbit,$(OR_FLAGS) $(ORB_GEV) -DSS_OVL_MAIN))
orbit_tovl/orbtopo: orbit_t.prg $(ORB_OVL_DEP)
	$(call orb_ovl,orbit_t)
orbit_tripovl/orbtopo: orbit_trip.prg $(ORB_OVL_DEP) $(ORB_GEV_DEP)
	$(call orb_ovl,orbit_trip)
	$(if $(ORB_GEV),$(call orb_gevo,orbit_trip,$(OR_FLAGS) $(ORB_GEV) -DSS_OVL_MAIN -DOR_TRIP))

# the orbit check (OR_RCHK: game/ortest64.c instead of the player; no
# rare events, gameevr64.c: it moves no clock, and orbtopo's sorted
# faults need the main RAM, orbtopo.cfg)
orbit_t.prg: $(ORBIT_SRC) game/ortest64.c $(GAME_HDR) $(SS_DATA) prg.cfg
	$(CL65) $(UQM_PRG_FLAGS) $(OR_FLAGS) -DSS_OVL_MAIN -DOR_RCHK $(SS_ASFLAGS) $(SS_IOFLAGS) $(OR_ASFLAGS) \
	    $(OR_LDFLAGS) -m orbit_t.map -Ln orbit_t.lbl -o $@ \
	    $(filter-out game/gameevr64.c,$(ORBIT_SRC)) \
	    game/ortest64.c game/gnew64.c
	@rm -f game/*.o *.o
	@$(PYTHON) tools/prginfo.py $@ orbit_t.map $(RES_LOW)
orovl_t/ssgen1: orbit_t.prg $(SS_OVL_DEP)
	sh tools/mkssovl.sh orbit_t.lbl orovl_t ssgen 0xC400 0xC00 $(OR_FLAGS)

# LANDER (C64FULLUQMPORT.md §7.8): the lander on the surface of the world
# ORBIT dispatched it to.  The map's generator is the overlay lndtopo
# ($E000, lndovl.cfg: run once at the start, its work below it); the
# sprites the file lndspr: two parts, for $D000 (under the I/O) and $E000
# (tools/toppack.py: two segments of one packed stream)
LND_PRG_SRC = game/main_lander.c game/worlds64.c game/wlplay64.c game/lander64.c game/lndpick64.c \
              game/lnddraw64.c \
              game/physics64.c game/input_c64.c game/gstate64.c \
              game/crt0_prg.s game/stack_c64.s game/irq_c64.s \
              game/lnd_c64.s game/lndfind_c64.s game/keys_c64.s \
              game/kbd_c64.s \
              game/rand_c64.s game/phys_c64.s game/disk_c64.s \
              game/sqrt_c64.s game/topunp_c64.s game/ls_c64.s
LND_HDR     = $(LANDER_DEP) game/topo64.h data/plan64.h
LND_FLAGS   = -DPRG_LANDER -DPH_C -DLNDSPR_AT=0xD000 -DRAND_FAST \
              --asm-define RAND_FAST --asm-define RAND_FUSED \
              --asm-define NO_BATTLE $(NO_MUS) \
              --asm-define RESIDENT --asm-include-dir game \
              --asm-define LSM_LANDER
# the game's LANDER plays music (MUS_MODE, C64FULLUQMPORT.md section
# 7.16); the checks' builds have none (NO_MUSIC)
NO_MUS      = --asm-define NO_MUSIC
MUS_MODE    = -DMUS_MODE --asm-define MUS_MODE

# its music and sound effects (C64FULLUQMPORT.md section 7.16): the
# player (MUS_LITE), the effects' code and table at $0610 (SFX_HIGH),
# up to $06FF (the LOWBSS below it: C64FULLUQMPORT.md section 5.6)
LND_MUS     = $(MUS_MODE) --asm-define MUS_LITE --asm-define MUS_SFX \
              --asm-define SFX_HIGH --asm-define SFX_EVENTS \
              -Wl -D,__SFX_RUN__=0x0610,-D,__SFX_SIZE__=0x00F0
lander.prg: NO_MUS =
lander.prg: $(LND_PRG_SRC) $(LND_HDR) $(GAME_HDR) prg.cfg \
            game/music_c64.s game/lndmus_c64.s game/music64.h uqmmusic/stamp
	$(CL65) $(UQM_PRG_FLAGS) $(LND_FLAGS) $(LND_MUS) -m lander.map \
	    -Ln lander.lbl -o $@ $(LND_PRG_SRC) game/music_c64.s \
	    game/lndmus_c64.s
	@rm -f game/*.o *.o
	@$(PYTHON) tools/prginfo.py $@ lander.map $(RES_LOW)
# the check (LND_RCHK: game/lndauto64.c plays the hand-over lndho)
lander_t.prg: $(LND_PRG_SRC) game/lndauto64.c $(LND_HDR) $(GAME_HDR) prg.cfg
	$(CL65) $(UQM_PRG_FLAGS) $(LND_FLAGS) -DLND_RCHK --asm-define LND_RCHK \
	    $(LND_XFLAGS) -m lander_t.map \
	    -Ln lander_t.lbl -o $@ $(LND_PRG_SRC) game/lndauto64.c
	@rm -f game/*.o *.o
	@$(PYTHON) tools/prginfo.py $@ lander_t.map $(RES_LOW)
# the trip's (LND_TRIP: game/lndauto64.c plays, then ORBIT; vice-trip)
lander_trip.prg: $(LND_PRG_SRC) game/lndauto64.c $(LND_HDR) $(GAME_HDR) \
                 prg.cfg
	$(CL65) $(UQM_PRG_FLAGS) $(LND_FLAGS) -DLND_TRIP -m lander_trip.map \
	    -Ln lander_trip.lbl -o $@ $(LND_PRG_SRC) game/lndauto64.c
	@rm -f game/*.o *.o
	@$(PYTHON) tools/prginfo.py $@ lander_trip.map $(RES_LOW)
# the overlay, linked against a program's labels: $(1) the program
define lnd_ovl
	mkdir -p $(1)ovl
	$(PYTHON) tools/mksyms.py $(1).lbl $(1)ovl/syms.s _topo_generate
	ca65 -t c64 -o $(1)ovl/syms.o $(1)ovl/syms.s
	ca65 -t c64 -o $(1)ovl/hdr.o game/lndovl_c64.s
	cc65 -t c64 -Ors -I. -DPRG_LANDER -o $(1)ovl/topo.s game/topo64.c
	ca65 -t c64 -o $(1)ovl/topo.o $(1)ovl/topo.s
	ca65 -t c64 -o $(1)ovl/topoa.o game/topo_c64.s
	ld65 -C lndovl.cfg -m $(1)ovl/topo.map -o $@ $(1)ovl/hdr.o \
	    $(1)ovl/topo.o $(1)ovl/topoa.o $(1)ovl/syms.o c64.lib
	@ls -l $@
endef
lndtopo.prg: lander.prg game/topo64.c game/topo64.h game/topo_c64.s \
             game/lndovl_c64.s \
             lndovl.cfg data/plan64.h
	$(call lnd_ovl,lander)
lndtopo_t.prg: lander_t.prg game/topo64.c game/topo64.h game/topo_c64.s \
               game/lndovl_c64.s lndovl.cfg data/plan64.h
	$(call lnd_ovl,lander_t)
lndtopo_trip.prg: lander_trip.prg game/topo64.c game/topo64.h game/topo_c64.s \
                  game/lndovl_c64.s lndovl.cfg data/plan64.h
	$(call lnd_ovl,lander_trip)
lndtopo_m.prg: lander_m.prg game/topo64.c game/topo64.h game/topo_c64.s \
               game/lndovl_c64.s lndovl.cfg data/plan64.h
	$(call lnd_ovl,lander_m)
lndsp1.prg: data/lndspr.bin
	$(PYTHON) -c "d = open('data/lndspr.bin', 'rb').read(); \
	    open('$@', 'wb').write(bytes([0, 0xD0]) + d[:4096])"
lndspr.prg: data/lndspr.bin
	$(PYTHON) -c "d = open('data/lndspr.bin', 'rb').read(); \
	    open('$@', 'wb').write(bytes([0, 0xE0]) + d[4096:])"
# LANDER's own files on the disks packed (lndtopo*, lndspr): its
# unpacker at $FE00 (game/topunp_c64.s) unpacks each after its load
%.lz: %.prg tools/toppack.py tools/lzb.py
	$(PYTHON) tools/toppack.py $< $@
lndspr.lz: lndsp1.prg lndspr.prg tools/toppack.py tools/lzb.py
	$(PYTHON) tools/toppack.py lndsp1.prg lndspr.prg $@

# HYPER (C64FULLUQMPORT.md §7.3, §7.4): hyperspace and QuasiSpace.  The
# physics in C (PH_C): math_c64.s would bring MELEE's battle with it
#
# The program is bigger than the room below the resident block: hyper.cfg
# links two more parts for $E000, the sprites (hyper.prg.spr: a segment of
# the packed program, tools/pack.py --spr, unpacked there by the switch;
# hr_setup copies them away) and the modules of HYPER_HI (hyhi, a file
# HYPER loads there after: their code and constants run there).  NO_BATTLE: no digitized sounds; RESIDENT: the resident
# block's loader (disk_c64.s); DISK_SAVE: the loader's save area is the
# blank screen ($C400 holds sprites)
HYPER_HI    = game/gameev64.c game/gameevr64.c game/gstate64.c game/gnew64.c
# (the campaign's battles: not in the checks, HY_RCHK)
HY_CAMP     = game/campcall64.c game/campadd64.c
HYPER_SRC   = game/main_hyper.c game/hyper64.c game/hyrender64.c \
              $(HY_CAMP) \
              game/stars64.c game/physics64.c game/input_c64.c \
              $(filter-out $(HYPER_HI),$(GSTATE_SRC)) \
              game/crt0_prg.s game/stack_c64.s game/irq_c64.s \
              game/keys_c64.s game/kbd_c64.s \
              game/disk_c64.s game/hyaddr_c64.s game/hyr_c64.s \
              game/hy_c64.s game/sqrt_c64.s game/phys_c64.s game/rand_c64.s
HYPER_DATA  = $(UQM_DATA) data/hyper64.h
HYPER_FLAGS = -t c64 -C hyper.cfg -Ors -I. -DPRG_HYPER -DPH_C $(LD_BLINK) \
              --asm-define NO_BATTLE --asm-define NO_MUSIC \
              --asm-define RESIDENT --asm-define RAND_HI \
              --asm-define DISK_SAVE=0xC000

gev/gevh: hyper.prg $(GEV_DEP)
	sh tools/mkgev.sh hyper.lbl $@ $(GEV_HY_SIZE) -DPRG_HYPER -DPH_C
gev/hymus: hyper.prg $(HY_MUSDEP)
	sh tools/mkhymus.sh hyper.lbl $@ $(GEV_HY_SIZE)
gev/qumus: hyper.prg $(HY_MUSDEP)
	sh tools/mkhymus.sh hyper.lbl $@ $(GEV_HY_SIZE) -D QUASI

# $(1): the program, $(2): extra C flags, $(3): extra sources
define hyper_link
	@rm -f hyhi_*.o
	for f in $(if $(findstring GEV_LOAD,$(2)),$(filter-out game/gameevr64.c,$(HYPER_HI)),$(HYPER_HI)); do \
	    c=HICODE; r=HIRODATA; \
	    if [ $$f = game/gnew64.c ]; then c=HINEWCODE; r=HINEWRO; fi; \
	    $(CL65) $(HYPER_FLAGS) $(2) --code-name $$c --rodata-name $$r \
	        -c -o hyhi_$$(basename $$f .c).o $$f \
	        || exit 1; done
	$(CL65) $(HYPER_FLAGS) $(2) -m $(1).map -Ln $(1).lbl -o $(1).prg \
	    $(if $(findstring HY_RCHK,$(2)),$(filter-out $(HY_CAMP),$(HYPER_SRC)),$(HYPER_SRC)) \
	    $(3) hyhi_*.o
	@rm -f game/*.o *.o
	mv hyhi.bin $(1)_hi.prg
	@$(PYTHON) tools/prginfo.py $(1).prg $(1).map $(RES_LOW)
	@$(PYTHON) tools/prginfo.py --hi $(1)_hi.prg
endef

# (the rare game events are a file, gev/gevh: GEV_LOAD below)
hyper.prg: $(HYPER_SRC) $(HYPER_HI) game/gev_c64.s game/unlzb.inc $(GAME_HDR) \
           $(HYPER_DATA) hyper.cfg
	$(call hyper_link,hyper,$(GEV_HY_FLAGS),game/gev_c64.s)
hyper_hi.prg: hyper.prg

# the simulation check (HY_RCHK: game/hytest64.c instead of the player)
hyper_t.prg: $(HYPER_SRC) $(HYPER_HI) game/hytest64.c $(GAME_HDR) \
             $(HYPER_DATA) hyper.cfg
	$(call hyper_link,hyper_t,-DHY_RCHK -DSTARS64_NO_NAMES $(HY_XFLAGS),game/hytest64.c)
hyper_t_hi.prg: hyper_t.prg

# the boot that starts HYPER (PRG_ID_HYPER), packed; and one that starts
# STARMAP (PRG_ID_STARMAP) for the starmap's checks.  UQM64's disks are
# D81s: their boots have the 1581's fast loader (MELEE64's D64, the
# 1541's).
uqmboot.prg: game/boot_c64.s resuqm.bin drive81.bin boot.cfg tools/aslink.sh
	$(ASLINK) boot.cfg $@ game/boot_c64.s -D FIRST_PRG=3 -D DRIVE=1581 -D UQM=1
uqmbootp.prg: uqmboot.prg tools/pack.py tools/unpack_c64.s game/unpack.inc
	$(PYTHON) tools/pack.py uqmboot.prg $@
uqmbsm.prg: game/boot_c64.s resuqm.bin drive81.bin boot.cfg tools/aslink.sh
	$(ASLINK) boot.cfg $@ game/boot_c64.s -D FIRST_PRG=2 -D DRIVE=1581 -D UQM=1
uqmbsmp.prg: uqmbsm.prg tools/pack.py tools/unpack_c64.s game/unpack.inc
	$(PYTHON) tools/pack.py uqmbsm.prg $@
# ... SOLARSYS's and ORBIT's for their checks
uqmbss.prg: game/boot_c64.s resuqm.bin drive81.bin boot.cfg tools/aslink.sh
	$(ASLINK) boot.cfg $@ game/boot_c64.s -D FIRST_PRG=4 -D DRIVE=1581 -D UQM=1
uqmbor.prg: game/boot_c64.s resuqm.bin drive81.bin boot.cfg tools/aslink.sh
	$(ASLINK) boot.cfg $@ game/boot_c64.s -D FIRST_PRG=5 -D DRIVE=1581 -D UQM=1
uqmbcm.prg: game/boot_c64.s resuqm.bin drive81.bin boot.cfg tools/aslink.sh
	$(ASLINK) boot.cfg $@ game/boot_c64.s -D FIRST_PRG=6 -D DRIVE=1581 -D UQM=1
uqmbcmp.prg: uqmbcm.prg tools/pack.py tools/unpack_c64.s game/unpack.inc
	$(PYTHON) tools/pack.py uqmbcm.prg $@
uqmbssp.prg: uqmbss.prg tools/pack.py tools/unpack_c64.s game/unpack.inc
	$(PYTHON) tools/pack.py uqmbss.prg $@
uqmborp.prg: uqmbor.prg tools/pack.py tools/unpack_c64.s game/unpack.inc
	$(PYTHON) tools/pack.py uqmbor.prg $@

# the special-generator overlays: SOLARSYS's flight parts, ORBIT's whole
SS_OVLS  = $(foreach g,1 2 3 4 5 6,ssfl$(g)=ssovl/ssfl$(g))
OR_OVLS  = $(foreach g,1 2 3 4 5 6,ssgen$(g)=orovl/ssgen$(g))
UQM_PRGS = hyper=hyper.pk hyhi=hyper_hi.prg \
           gevh=gev/gevh hymus=gev/hymus qumus=gev/qumus gevs=gev/gevs \
           spnl=gev/spnl \
           starmap=starmap.pk solarsys=solarsys.pk orbit=orbit.pk \
           $(SS_OVLS) $(OR_OVLS) orbtopo=orbitovl/orbtopo \
           orbsph=orbitovl/orbsph $(if $(ORB_GEV),gevo=orbitovl/gevo) \
           lander=lander.pk lndtopo=lndtopo.lz \
           lndspr=lndspr.lz slides=slides.pk
# (and BATTLE: battlec, the campaign's battles, with all 26 ships' files
# and the campaign overlay, ovlc/: tools/mkd81.sh BATTLE_OVL; COMM, the
# dialogue, with its scripts' overlays, commovl/, and its text, commtext/)
# (the game boots COMM: its title, a new game or a saved one; the
# checks' copy, uqm64_v.d81, boots HYPER: a new game at once)
UQM_DISK_DEP = hyper.pk hyper_hi.prg gev/gevh gev/gevs gev/spnl gev/hymus gev/qumus starmap.pk \
           solarsys.pk ssovl/ssfl1 orbit.pk orovl/ssgen1 orbitovl/orbtopo \
           battlec.pk ovlc \
           comm.pk commovl/stamp commovl/sb commovl/mn commtext/stamp sbpic ydpic ydicon ydtune odpic odicon \
           lander.pk lndtopo.lz lndspr.lz lrep/stamp \
           slides.pk tools/mkd81.sh
# (the credits, lrep/credits: on disk 2, uqm64s.d81)
LREP_DISK = $(foreach f,$(wildcard lrep/lrep?),$(notdir $(f))=$(f))
UQM_DISK = $(UQM_PRGS) $(LREP_DISK) \
	    battle=battlec.pk comm=comm.pk sb=commovl/sb sbpic=sbpic ydpic=ydpic ydicon=ydicon ydtune=ydtune odpic=odpic odicon=odicon mn=commovl/mn \
	    $(foreach f,$(wildcard commovl/c??),$(notdir $(f))=$(f)) \
	    $(foreach f,$(wildcard commtext/t???),$(notdir $(f))=$(f))
uqm64.d81: uqmbcmp.prg $(UQM_DISK_DEP)
	BATTLE_OVL=ovlc sh tools/mkd81.sh $@ uqmbcmp.prg $(UQM_DISK)
uqm64_v.d81: uqmbootp.prg $(UQM_DISK_DEP)
	BATTLE_OVL=ovlc sh tools/mkd81.sh $@ uqmbootp.prg $(UQM_DISK)
uqm64: uqm64.d81
uqm64_t.d81: uqmbsmp.prg starmap_t.pk tools/mkd81.sh
	sh tools/mkd81.sh $@ uqmbsmp.prg starmap=starmap_t.pk
uqm64_p.d81: uqmbsmp.prg starmap_p.pk tools/mkd81.sh
	sh tools/mkd81.sh $@ uqmbsmp.prg starmap=starmap_p.pk
uqm64_h.d81: uqmbootp.prg hyper_t.pk hyper_t_hi.prg \
             tools/mkd81.sh
	sh tools/mkd81.sh $@ uqmbootp.prg hyper=hyper_t.pk \
	    hyhi=hyper_t_hi.prg

# the trip (vice-trip): a new game from the boot, SOLARSYS (SS_TRIP)
# flying to the Moon by itself, ORBIT (OR_TRIP) not waiting, out of Sol
solarsys_trip.prg: $(GEV_SS_SRC) game/sstrip64.c $(GAME_HDR) $(SS_DATA) \
                   prg.cfg $(SS_MUSDEP)
	$(CL65) $(UQM_PRG_FLAGS) $(SS_FLAGS) -DSS_OVL_MAIN -DSS_TRIP $(SS_MUSFLAGS) $(SS_RAND) $(SS_IOFLAGS) \
	    $(GEV_SS_FLAGS) -m solarsys_trip.map -Ln solarsys_trip.lbl -o $@ \
	    $(filter-out $(SS_CAMP),$(GEV_SS_SRC)) game/sstrip64.c $(SS_MUS)
	@rm -f game/*.o *.o
	@$(PYTHON) tools/prginfo.py $@ solarsys_trip.map $(RES_LOW)
ssovl_trip/ssfl1: solarsys_trip.prg $(SS_OVL_DEP)
	sh tools/mkssovl.sh solarsys_trip.lbl ssovl_trip ssfl 0xC800 0x300 $(SS_FLAGS)
gev/gevs_trip: solarsys_trip.prg $(GEV_DEP)
	sh tools/mkgev.sh solarsys_trip.lbl $@ $(GEV_SS_SIZE) $(SS_FLAGS) -DSS_TRIP
gev/spnl_trip: solarsys_trip.prg $(PN_DEP)
	sh tools/mkspnl.sh solarsys_trip.lbl $@ $(PN_SIZE)
orbit_trip.prg: $(ORBIT_SRC) $(GAME_HDR) $(SS_DATA) prg.cfg
	$(CL65) $(UQM_PRG_FLAGS) $(OR_FLAGS) $(ORB_GEV) -DSS_OVL_MAIN -DOR_TRIP $(SS_ASFLAGS) $(SS_IOFLAGS) $(OR_ASFLAGS) \
	    $(OR_LDFLAGS) -m orbit_trip.map -Ln orbit_trip.lbl -o $@ $(ORBIT_GSRC)
	@rm -f game/*.o *.o
	@$(PYTHON) tools/prginfo.py $@ orbit_trip.map $(RES_LOW)
orovl_trip/ssgen1: orbit_trip.prg $(SS_OVL_DEP)
	sh tools/mkssovl.sh orbit_trip.lbl orovl_trip ssgen 0xC400 0xC00 $(OR_FLAGS)
# (ORBIT's trip build lands: LANDER's plays)
LND_TRIP_FILES = lander_trip.pk lndtopo_trip.lz lndspr.lz
LND_TRIP_DISK = lander=lander_trip.pk lndtopo=lndtopo_trip.lz \
                lndspr=lndspr.lz
uqm64_trip.d81: uqmbootp.prg hyper.pk hyper_hi.prg gev/gevh gev/hymus gev/qumus \
                solarsys_trip.pk ssovl_trip/ssfl1 gev/gevs_trip gev/spnl_trip orbit_trip.pk \
                orovl_trip/ssgen1 orbit_tripovl/orbtopo $(LND_TRIP_FILES) \
                tools/mkd81.sh
	sh tools/mkd81.sh $@ uqmbootp.prg hyper=hyper.pk \
	    hyhi=hyper_hi.prg gevh=gev/gevh hymus=gev/hymus qumus=gev/qumus gevs=gev/gevs_trip \
	    spnl=gev/spnl_trip \
	    solarsys=solarsys_trip.pk orbit=orbit_trip.pk \
	    $(subst ssovl/,ssovl_trip/,$(SS_OVLS)) \
	    $(subst orovl/,orovl_trip/,$(OR_OVLS)) \
	    orbtopo=orbit_tripovl/orbtopo orbsph=orbit_tripovl/orbsph \
	    $(if $(ORB_GEV),gevo=orbit_tripovl/gevo) \
	    $(LND_TRIP_DISK)
vice-trip: uqm64_trip.d81
	sh tools/vicetrip.sh uqm64_trip.d81
# SOLARSYS's panel picture (the file spnl) on the C64 against
# tools/pncheck.py's model of it, in the trip's flight
vice-panel: uqm64_trip.d81 data/panel64.inc tools/pncheck.py
	$(PYTHON) tools/pncheck.py uqm64_trip.d81 solarsys_trip.lbl
# the same with the KERNAL's LOAD (VICE's virtual drive: no fast loader,
# as with an SD2IEC or another drive): the fallback must work too
vice-trip-kernal: uqm64_trip.d81
	TRIP_VICE="+drive8truedrive -trapdevice8" sh tools/vicetrip.sh uqm64_trip.d81

# the vertical slice (vice-slice, Phase 6's exit): the game's disk with
# SOLARSYS flying by itself (SS_TRIP TRIP_SLICE) and ORBIT not waiting
# (OR_TRIP, COMM with no player): a new game, Sol, the starbase (its
# menu: the outfit's and the shipyard's check), out of Sol, hyperspace
# by the autopilot to Sol's neighbour, into it, out, back to Sol
# (tools/viceslice.py)
solarsys_slice.prg: $(GEV_SS_SRC) game/sstrip64.c $(GAME_HDR) $(SS_DATA) \
                    prg.cfg $(SS_MUSDEP)
	$(CL65) $(UQM_PRG_FLAGS) $(SS_FLAGS) -DSS_OVL_MAIN -DSS_TRIP -DTRIP_SLICE \
	    $(SS_MUSFLAGS) $(SS_RAND) $(SS_IOFLAGS) $(GEV_SS_FLAGS) \
	    -m solarsys_slice.map -Ln solarsys_slice.lbl -o $@ \
	    $(filter-out $(SS_CAMP),$(GEV_SS_SRC)) game/sstrip64.c $(SS_MUS)
	@rm -f game/*.o *.o
	@$(PYTHON) tools/prginfo.py $@ solarsys_slice.map $(RES_LOW)
ssovl_slice/ssfl1: solarsys_slice.prg $(SS_OVL_DEP)
	sh tools/mkssovl.sh solarsys_slice.lbl ssovl_slice ssfl 0xC800 0x300 $(SS_FLAGS)
gev/gevs_slice: solarsys_slice.prg $(GEV_DEP)
	sh tools/mkgev.sh solarsys_slice.lbl $@ $(GEV_SS_SIZE) $(SS_FLAGS) \
	    -DSS_TRIP -DTRIP_SLICE
gev/spnl_slice: solarsys_slice.prg $(PN_DEP)
	sh tools/mkspnl.sh solarsys_slice.lbl $@ $(PN_SIZE)
uqm64_slice.d81: uqmbootp.prg hyper.pk hyper_hi.prg gev/gevh gev/hymus gev/qumus \
                 starmap.pk solarsys_slice.pk ssovl_slice/ssfl1 gev/gevs_slice gev/spnl_slice \
                 orbit_trip.pk orovl_trip/ssgen1 battlec.pk ovlc comm.pk \
                 commovl/stamp commovl/sb commovl/mn commtext/stamp sbpic ydpic ydicon ydtune odpic odicon $(LND_TRIP_FILES) \
                 lrep/stamp tools/mkd81.sh
	BATTLE_OVL=ovlc sh tools/mkd81.sh $@ uqmbootp.prg hyper=hyper.pk \
	    hyhi=hyper_hi.prg starmap=starmap.pk \
	    gevh=gev/gevh hymus=gev/hymus qumus=gev/qumus gevs=gev/gevs_slice \
	    spnl=gev/spnl_slice \
	    solarsys=solarsys_slice.pk orbit=orbit_trip.pk \
	    $(subst ssovl/,ssovl_slice/,$(SS_OVLS)) \
	    $(subst orovl/,orovl_trip/,$(OR_OVLS)) \
	    battle=battlec.pk comm=comm.pk sb=commovl/sb sbpic=sbpic ydpic=ydpic ydicon=ydicon ydtune=ydtune odpic=odpic odicon=odicon mn=commovl/mn $(LND_TRIP_DISK) \
	    $(LREP_DISK) \
	    $(foreach f,$(wildcard commovl/c??),$(notdir $(f))=$(f)) \
	    $(foreach f,$(wildcard commtext/t???),$(notdir $(f))=$(f))
vice-slice: uqm64_slice.d81 test_starbase
	$(PYTHON) tools/viceslice.py uqm64_slice.d81 slice.png

# a campaign battle (vice-camp): the game's disk; SOLARSYS stopped in its
# flight, an encounter set up over the monitor (RBF_AUTO: no player),
# BATTLE, back (tools/vicecamp.py)
vice-camp: uqm64_v.d81 test_starbase
	$(PYTHON) tools/vicecamp.py uqm64_v.d81 solarsys.lbl
	$(PYTHON) tools/vicecamp.py --solo uqm64_v.d81 solarsys.lbl
	$(PYTHON) tools/vicecamp.py --talk uqm64_v.d81 solarsys.lbl
	$(PYTHON) tools/vicecamp.py --flee uqm64_v.d81 solarsys.lbl SHOT_flee.png
	$(PYTHON) tools/vicecamp.py --history uqm64_v.d81 solarsys.lbl
	$(PYTHON) tools/vicecamp.py --starbase uqm64_v.d81 solarsys.lbl
	$(PYTHON) tools/vicecamp.py --outfit uqm64_v.d81 solarsys.lbl
	$(PYTHON) tools/vicecamp.py --orbit uqm64_v.d81 solarsys.lbl SHOT_orbit.png

# the ship's menu and the saved games (vice-save): the game's disk with
# a saved game (test_save -w), loaded from the title, saved again from
# HYPER's menu, the Portal Spawner used (tools/vicesave.py)
vice-save: uqm64.d81 test_save
	$(PYTHON) tools/vicesave.py uqm64.d81 comm.lbl hyper.lbl save.png
# SuperMelee from the title (tools/vicemelee.py): disk 2 asked for, MELEE
# and a CPU battle from it, back to the title on disk 1
vice-melee: uqm64.d81 uqm64s.d81
	$(PYTHON) tools/vicemelee.py uqm64.d81 uqm64s.d81 comm.lbl \
	    melee_u.lbl battle_u.lbl
# COMM's reports and the end (tools/viceend.py): Phase 9
vice-end: uqm64.d81 uqm64s.d81 test_save
	$(PYTHON) tools/viceend.py uqm64.d81 uqm64s.d81 comm.lbl end.png

# the last battle (tools/vicesam.py): COMM's Sa-Matra, its parts on the
# screen, the generators gone, the flagship (the bomb) in the gate: won,
# ORBIT's end
vice-samatra: uqm64.d81 uqm64s.d81 test_save
	$(PYTHON) tools/vicesam.py uqm64.d81 uqm64s.d81 comm.lbl battlec.lbl sam.png

# a playthrough (tools/viceplay.py, Phase 9's exit): the release disks
# and a blank save disk in one VICE, from the title to the end's title,
# the game carried through: the intro, the starbase's opening (Mercury's
# radioactives, the Moon base, the Ilwrath, the alliance), Fwiffo on
# Pluto, a save, hyperspace, the load, then (a debug jump) the Sa-Matra,
# the ending, the credits, the title
vice-play: uqm64.d81 uqm64s.d81 test_save
	$(PYTHON) tools/viceplay.py uqm64.d81 uqm64s.d81 play

# the playthrough recorded as a video with its sound, to look over
# (tools/vicerec.py: Xvfb, ffmpeg, a PulseAudio null sink; at the C64's
# pace, 20 to 30 minutes): PLAY_VIDEO, its subtitles (.srt) beside it
PLAY_VIDEO ?= uqm64_play.mp4
vice-record: uqm64.d81 uqm64s.d81 test_save
	$(PYTHON) tools/vicerec.py $(PLAY_VIDEO) -- \
	    $(PYTHON) tools/viceplay.py uqm64.d81 uqm64s.d81 rec

# the rare game events' files (tools/vicegev.py): a saved game in HYPER,
# then one in Sol's system, the Yehat's rebellion due the next day: the
# file loaded, the event run, the screen drawn again
vice-gev: uqm64.d81 test_save
	$(PYTHON) tools/vicegev.py uqm64.d81 comm.lbl hyper.lbl solarsys.lbl

# the intro (tools/viceslides.py): New Game, the story disk asked for and
# put in, the intro's pictures and subtitles, the game's disk again, HYPER
vice-slides: uqm64.d81 uqm64s.d81
	$(PYTHON) tools/viceslides.py uqm64.d81 uqm64s.d81 comm.lbl slides.lbl \
	    slides.png
	$(PYTHON) tools/viceslides.py --final uqm64.d81 uqm64s.d81 comm.lbl \
	    slides.lbl final.png

# the flight's and the orbit's checks (vice-solarsys, vice-orbit)
uqm64_s.d81: uqmbssp.prg solarsys_t.pk solarsys_t.ent.prg ssovl_t/ssfl1 \
             tools/mkd81.sh
	sh tools/mkd81.sh $@ uqmbssp.prg solarsys=solarsys_t.pk \
	    ssent=solarsys_t.ent.prg \
	    $(subst ssovl/,ssovl_t/,$(SS_OVLS))
# the lander's check disk: its boot starts LANDER (PRG_ID_LANDER), the
# check's (LND_RCHK), with the hand-over of a world from test_lander
LND_WORLD = 14 1 2
uqmbld.prg: game/boot_c64.s resuqm.bin drive81.bin boot.cfg tools/aslink.sh
	$(ASLINK) boot.cfg $@ game/boot_c64.s -D FIRST_PRG=7 -D DRIVE=1581 -D UQM=1
uqmbldp.prg: uqmbld.prg tools/pack.py tools/unpack_c64.s game/unpack.inc
	$(PYTHON) tools/pack.py uqmbld.prg $@
# (made each time: the world LND_WORLD's, make vice-lander LND_WORLD=...)
.PHONY: savedit saveditcheck saveditui vice-savedit manual-shots
.PHONY: hseed vice-trip-kernal unlzbcheck scalecheck lndcheck ovalcheck portraits commdict
.PHONY: lndho.prg
lndho.prg: test_lander
	./test_lander -w $(LND_WORLD) -o $@ > /dev/null
uqm64_l.d81: uqmbldp.prg lander_t.pk lndtopo_t.lz lndspr.lz \
             lndho.prg tools/mkd81.sh
	sh tools/mkd81.sh $@ uqmbldp.prg lander=lander_t.pk \
	    lndtopo=lndtopo_t.lz lndspr=lndspr.lz \
	    lndho=lndho.prg
vice-lander: uqm64_l.d81 test_lander
	$(PYTHON) tools/vicelander.py uqm64_l.d81 lander_t.lbl ./test_lander \
	    $(LND_WORLD) SHOT_lander.png

# the game's LANDER with its music (tools/vicelndmus.py: the check's
# boot, the hand-over put in by the monitor)
lander_m.prg: NO_MUS =
lander_m.prg: $(LND_PRG_SRC) $(LND_HDR) $(GAME_HDR) prg.cfg \
              game/music_c64.s game/lndmus_c64.s game/music64.h uqmmusic/stamp
	$(CL65) $(UQM_PRG_FLAGS) $(LND_FLAGS) $(LND_MUS) -DLND_MUSCHK \
	    -m lander_m.map -Ln lander_m.lbl -o $@ $(LND_PRG_SRC) \
	    game/music_c64.s game/lndmus_c64.s
	@rm -f game/*.o *.o
	@$(PYTHON) tools/prginfo.py $@ lander_m.map $(RES_LOW)
uqm64_lm.d81: uqmbldp.prg lander_m.pk lndtopo_m.lz lndspr.lz \
              lndho.prg tools/mkd81.sh
	sh tools/mkd81.sh $@ uqmbldp.prg lander=lander_m.pk \
	    lndtopo=lndtopo_m.lz lndspr=lndspr.lz \
	    lndho=lndho.prg
vice-lndmus: uqm64_lm.d81
	$(PYTHON) tools/vicelndmus.py uqm64_lm.d81 lander_m.lbl
# every world type's landing (tools/vicelandall.sh: the check disk made
# again for each world)
vice-lander-all: test_lander
	PYTHON=$(PYTHON) sh tools/vicelandall.sh

uqm64_o.d81: uqmborp.prg orbit_t.pk orovl_t/ssgen1 orbit_tovl/orbtopo \
             tools/mkd81.sh
	sh tools/mkd81.sh $@ uqmborp.prg orbit=orbit_t.pk \
	    $(subst orovl/,orovl_t/,$(OR_OVLS)) \
	    orbtopo=orbit_tovl/orbtopo orbsph=orbit_tovl/orbsph

# the dialogue's check (make vice-comm): COMM_AUTO's program, its
# overlays and the text
uqm64_c.d81: uqmbcmp.prg comm_t.pk commovl_t/stamp commtext/stamp \
             tools/mkd81.sh
	sh tools/mkd81.sh $@ uqmbcmp.prg comm=comm_t.pk \
	    $(foreach f,$(wildcard commovl_t/c??),$(notdir $(f))=$(f)) \
	    $(foreach f,$(wildcard commtext/t???),$(notdir $(f))=$(f))

# C64: each dialogue script by rule (COMM_AUTO), against the host's
vice-comm: uqm64_c.d81 test_commwalk
	$(PYTHON) tools/vicecomm.py uqm64_c.d81 comm_t.lbl ./test_commwalk \
	    $(UQM_DIR)/content

run-uqm64: uqm64.d81
	x64sc -pal -drive8type 1581 -autostart uqm64.d81

# a blank save disk (C64FULLUQMPORT.md section 7.14: the saved games on a
# disk of their own): made once, never again (no prerequisites; `make
# clean' leaves it), as it holds the player's games
uqm64sv.d81:
	c1541 -format "uqm64 saves,sv" d81 $@ >/dev/null

# the save disk editor (savedit/: a web page, vanilla HTML, JS and CSS):
# its layout and names (savedit/layout.js) from the port's sources:
# svlayout prints the block's layout (checked against save64.c's walk)
# and the stars, mksvlayout.py adds the story flags (UQM's comments),
# the values' names, each field's explanation and test_save's games.
# saveditcheck: its code against the C's and c1541's; saveditui: its
# page used in a headless Chromium; vice-savedit: the disk that page
# made loaded by the game
svlayout: tools/svlayout.c game/save64.c game/worlds64.c game/wlplay64.c game/wlsave64.c \
           game/stars64.c $(GSTATE_SRC) \
          $(GAME_HDR) game/save64.h game/save64f.h
	$(CC) $(SANFLAGS) -pedantic-errors -Wall -Wextra -o $@ \
	    tools/svlayout.c game/save64.c game/worlds64.c game/wlplay64.c game/wlsave64.c \
           game/stars64.c $(GSTATE_SRC)
SAVEDIT_JS = savedit/d81.js savedit/savefmt.js savedit/app.js
savedit/layout.js: svlayout test_save tools/mksvlayout.py data/state64.h \
                   $(UQM_DIR)/src/uqm/globdata.h data/fleet64.h \
                   data/plan64.h game/res64.h game/sbovl64.c \
                   game/menuovl64.c
	./svlayout > svlayout.json
	./test_save -w hyper svt_hyper.prg svt_ix.prg > /dev/null
	./test_save -w sol svt_sol.prg svt_ix.prg > /dev/null
	./test_save -w samatra svt_samatra.prg svt_ix.prg > /dev/null
	$(PYTHON) tools/mksvlayout.py svlayout.json \
	    $(UQM_DIR)/src/uqm/globdata.h $@ hyper=svt_hyper.prg \
	    sol=svt_sol.prg samatra=svt_samatra.prg
	rm -f svlayout.json svt_hyper.prg svt_sol.prg svt_samatra.prg \
	    svt_ix.prg
savedit: savedit/layout.js
saveditcheck: savedit/layout.js svlayout test_save $(SAVEDIT_JS)
	node tools/saveditcheck.js ./svlayout ./test_save
saveditui: savedit/layout.js $(SAVEDIT_JS) savedit/index.html \
           savedit/savedit.css
	node tools/saveditui.js savedit_ui.d81 savedit.png
vice-savedit: uqm64.d81 saveditui
	$(PYTHON) tools/vicesavedit.py uqm64.d81 savedit_ui.d81 comm.lbl

# the user manual's screenshots (usermanual/img, usermanual/README.md):
# the game played in VICE, the save disk editor in headless Chromium
# (usermanual/tools/mkshots.py; SESSIONS="hyper starbase" for some)
manual-shots: uqm64.d81 uqm64s.d81 test_save savedit/layout.js
	$(PYTHON) usermanual/tools/mkshots.py $(SESSIONS)

# the event oracle (tools/evoracle/evside.h)
EV_DIR      = tools/evoracle
EV_SCEN     = quiet story frenzy
EV_BINS     = $(EV_SCEN:%=ev_%.bin)
EV_PORT_SRC = $(EV_DIR)/evhost.c $(EV_DIR)/evrun.c $(EV_DIR)/evport.c \
              $(GSTATE_SRC)
EV_DEP      = $(EV_DIR)/evside.h $(EV_DIR)/evact.inc game/gstate64.h \
              $(UQM_DATA)

ev_%.bin: $(EV_DIR)/scen/%.txt $(EV_DIR)/evscen.py $(EV_DIR)/evside.h \
          data/stars64.h
	$(PYTHON) $(EV_DIR)/evscen.py $@ $<
evport: $(EV_PORT_SRC) $(EV_DEP)
	$(CC) $(C89FLAGS) -I$(EV_DIR) -o $@ $(EV_PORT_SRC)
evuqm: $(EV_DIR)/evhost.c $(EV_DIR)/evrun.c $(EV_DIR)/evuqm.c \
       $(EV_DIR)/evfleet.c $(EV_DEP)
	$(CC) -w -O1 -I$(EV_DIR)/stub -I$(UQM_DIR)/src -I$(UQM_DIR)/src/uqm \
	    -I. -I$(EV_DIR) -o $@ $(EV_DIR)/evhost.c $(EV_DIR)/evrun.c \
	    $(EV_DIR)/evuqm.c $(EV_DIR)/evfleet.c $(UQM_DIR)/src/uqm/clock.c \
	    $(UQM_DIR)/src/uqm/gameev.c $(UQM_DIR)/src/uqm/displist.c \
	    $(UQM_DIR)/src/libs/math/sqrt.c \
	    $(UQM_DIR)/src/libs/math/random.c

# the solar system oracle (tools/sysoracle/sysside.h)
SYS_DIR      = tools/sysoracle
SYS_PORT_SRC = $(SYS_DIR)/sysrun.c $(SYS_DIR)/sysport.c $(EV_DIR)/evrun.c \
               $(EV_DIR)/evport.c $(GSTATE_SRC) $(SYS_SRC) \
               game/physics64.c game/stars64.c \
               game/ss64.c game/ipgrp64.c game/grpinit64.c game/ip64.c game/ipdraw64.c \
               game/bitmap64.c game/side64.c
SYS_DEP      = $(SYS_DIR)/sysside.h game/sysgen64.h game/side64.h $(EV_DEP)
UQM_GEN      = $(UQM_DIR)/src/uqm/planets/generate

sysport: $(SYS_PORT_SRC) $(SYS_DEP)
	$(CC) $(C89FLAGS) -I$(EV_DIR) -I$(SYS_DIR) -o $@ $(SYS_PORT_SRC)
# lander.c's CreatureData alone (lander.c needs the graphics)
sys_creature.c: $(UQM_DIR)/src/uqm/planets/lander.c
	{ echo '#include "planets/lifeform.h"'; \
	  sed -n '/^const LIFEFORM_DESC CreatureData\[\] =/,/^};/p' $<; } > $@
sysuqm: $(SYS_DIR)/sysrun.c $(SYS_DIR)/sysuqm.c $(EV_DIR)/evrun.c \
        $(EV_DIR)/evuqm.c $(EV_DIR)/evfleet.c $(SYS_DIR)/syscrew.c $(SYS_DEP) \
        sys_creature.c
	$(CC) -w -O1 -I$(EV_DIR)/stub -I$(UQM_DIR)/src -I$(UQM_DIR)/src/uqm \
	    -I. -I$(EV_DIR) -I$(SYS_DIR) \
	    -DUQM_CONTENT=\"$(UQM_DIR)/content\" -o $@ \
	    $(SYS_DIR)/sysrun.c $(SYS_DIR)/sysuqm.c $(EV_DIR)/evrun.c \
	    $(EV_DIR)/evuqm.c $(EV_DIR)/evfleet.c $(UQM_DIR)/src/uqm/clock.c \
	    $(UQM_DIR)/src/uqm/gameev.c $(UQM_DIR)/src/uqm/displist.c \
	    $(UQM_DIR)/src/libs/math/sqrt.c $(UQM_DIR)/src/libs/math/random.c \
	    $(UQM_DIR)/src/uqm/plandata.c $(UQM_DIR)/src/uqm/trans.c \
	    $(UQM_DIR)/src/uqm/gendef.c $(UQM_DIR)/src/uqm/planets/orbits.c \
	    $(UQM_DIR)/src/uqm/planets/calc.c \
	    $(UQM_DIR)/src/uqm/planets/surface.c $(UQM_GEN)/*.c \
	    $(UQM_DIR)/src/uqm/grpinfo.c $(UQM_DIR)/src/uqm/state.c \
	    $(UQM_DIR)/src/uqm/ipdisp.c $(UQM_DIR)/src/uqm/velocity.c \
	    $(SYS_DIR)/syscrew.c sys_creature.c

# every star's system the same on both sides, in a new game, at the end
# of each event scenario and in random states (rN: the new game's with
# the game state, the fleets and the nodes taken from seed N), the
# conversations' ships destroyed (k) or not (s); the diff shows the
# first difference, the CRCs go to $(SYS_DIR)/expect.txt
SYS_FUZZ = 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16
SYS_RUNS = new $(EV_SCEN) $(SYS_FUZZ:%=r%)
syscheck: sysuqm sysport $(EV_BINS)
	@rm -f sys_pool.txt
	@for m in k s; do for s in $(SYS_RUNS); do \
	    a=; [ $$m = s ] && a=-s; \
	    case $$s in new) b= ;; r*) b="-r $${s#r}" ;; *) b=ev_$$s.bin ;; esac; \
	    ./sysuqm -p -g $$a $$b > sys_$$s$$m.uqm 2>/dev/null; \
	    ./sysport -p -g $$a $$b > sys_$$s$$m.port 2>>sys_pool.txt; \
	    diff sys_$$s$$m.uqm sys_$$s$$m.port | head -20; \
	    cmp -s sys_$$s$$m.uqm sys_$$s$$m.port || exit 1; \
	    echo "$$s $$m $$(tail -1 sys_$$s$$m.port)"; \
	 done; done > sys_now.txt
	@mv sys_now.txt $(SYS_DIR)/expect.txt
	@cat $(SYS_DIR)/expect.txt
	@sort -n -k 6 sys_pool.txt | tail -1
	@echo "syscheck: the port's solar systems and IP groups are UQM's ($(words $(SYS_RUNS)) states x 2)"

# the map oracle (tools/topocheck/topocheck.c): every world landed on,
# its elevation map by game/topo64.c and by UQM's own code, cell by cell
TOPO_DIR     = tools/topocheck
TOPO_PORT_SRC = $(TOPO_DIR)/topocheck.c $(EV_DIR)/evrun.c $(EV_DIR)/evport.c \
               $(GSTATE_SRC) $(SYS_SRC) game/physics64.c game/stars64.c \
               game/ss64.c game/ipgrp64.c game/grpinit64.c game/ip64.c \
               game/ipdraw64.c game/bitmap64.c game/side64.c game/topo64.c
TOPO_RENAME  = -DTFB_Random=uqm_random -DTFB_SeedRandom=uqm_seed_random
# plangen.c's generating functions (plangen.c needs the graphics)
topo_plangen.c: $(UQM_DIR)/src/uqm/planets/plangen.c
	{ for f in DitherMap MakeCrater ValidateMap; do \
	    echo 'static void'; sed -n "/^$$f (/,/^}/p" $<; done; } > $@
topouqm.o: $(TOPO_DIR)/topouqm.c topo_plangen.c
	$(CC) -w -O2 $(TOPO_RENAME) -I$(EV_DIR)/stub -I$(UQM_DIR)/src \
	    -I$(UQM_DIR)/src/uqm -I. -c -o $@ $<
TOPO_UQM_LIB = $(UQM_DIR)/src/uqm/planets/gentopo.c \
               $(UQM_DIR)/src/libs/math/random.c $(UQM_DIR)/src/uqm/plandata.c
TOPO_UQM_FLAGS = -w -O2 $(TOPO_RENAME) -I$(EV_DIR)/stub -I$(UQM_DIR)/src \
               -I$(UQM_DIR)/src/uqm
topouqm_obj/gentopo.o: $(UQM_DIR)/src/uqm/planets/gentopo.c
	mkdir -p topouqm_obj
	$(CC) $(TOPO_UQM_FLAGS) -c -o $@ $<
topouqm_obj/random.o: $(UQM_DIR)/src/libs/math/random.c
	mkdir -p topouqm_obj
	$(CC) $(TOPO_UQM_FLAGS) -c -o $@ $<
topouqm_obj/plandata.o: $(UQM_DIR)/src/uqm/plandata.c
	mkdir -p topouqm_obj
	$(CC) $(TOPO_UQM_FLAGS) -c -o $@ $<
topouqm_lib.o: topouqm_obj/gentopo.o topouqm_obj/random.o topouqm_obj/plandata.o
	ld -r -o $@ $^
topocheck: $(TOPO_PORT_SRC) topouqm.o topouqm_lib.o $(SYS_DEP) game/topo64.h
	$(CC) $(C89FLAGS) -O2 -I$(EV_DIR) -o $@ $(TOPO_PORT_SRC) topouqm.o \
	    topouqm_lib.o
topo-check: topocheck
	./topocheck
# ORBIT's turning planet on the host (tools/orbcheck: the overlays' C and
# a model of the turn's code; -p a picture)
ORB_PORT_SRC = tools/orbcheck/orbcheck.c $(EV_DIR)/evrun.c $(EV_DIR)/evport.c \
               $(GSTATE_SRC) $(SYS_SRC) game/physics64.c game/stars64.c \
               game/ss64.c game/ipgrp64.c game/grpinit64.c game/ip64.c \
               game/ipdraw64.c game/bitmap64.c game/side64.c game/topo64.c \
               game/orbtopo64.c game/orbsph64.c tools/orbcheck/orbmodel.c
orbcheck: $(ORB_PORT_SRC) $(SYS_DEP) game/topo64.h game/orbsph64.h \
          tools/orbcheck/orbmodel.h \
          data/sphere64.h data/lander64.h
	$(CC) $(C89FLAGS) -O2 -I$(EV_DIR) -o $@ $(ORB_PORT_SRC)
data/sphere64.h: tools/mksphere.py
	$(PYTHON) tools/mksphere.py $@
# each world type's elevations (tools/mklander.py's colours; in git: UQM's
# sources needed to make it again, make topo-hist)
topo-hist: topocheck
	./topocheck -h > $(TOPO_DIR)/hist.txt

# the lander's rules on the host (test_lander.c): a landing on each type
LANDER_SRC   = game/lander64.c game/lndpick64.c game/lndauto64.c \
               game/lnddraw64.c
LANDER_DEP   = game/lander64.h game/lndauto64.h game/lnddraw64.h \
               data/lander64.h data/finds64.h
# the special finds' symbols on the surface (tools/mkfinds.py: after
# UQM's pictures, content/base/lander/energy)
# ORBIT's shield glow (game/orbr64.c orbr_halo; the game's ORBIT alone:
# OR_GLOW)
data/halo64.h: tools/mkhalo.py
	$(PYTHON) tools/mkhalo.py $@

data/finds64.h: data/finds64.txt tools/mkfinds.py
	$(PYTHON) tools/mkfinds.py data/finds64.txt $@
test_lander: test_lander.c $(LANDER_SRC) $(LANDER_DEP) $(TOPO_PORT_SRC) \
             $(SYS_DEP)
	$(CC) $(SANFLAGS) -I$(EV_DIR) -o $@ test_lander.c $(LANDER_SRC) \
	    $(filter-out $(TOPO_DIR)/topocheck.c,$(TOPO_PORT_SRC))

# the generator on the C64 (tools/vicesys.sh): a new game's 502 systems,
# every world, both modes, as the host's; and the cycles they take.  The
# game state at $C000 (no resident block here), the program below it with
# a 1.5 KB C stack; no IP groups (game/grp64.c: they change no world, as
# the host's sysport built with -DSYS_NO_GROUPS shows; the C64's groups
# are checked by vice-solarsys)
SYSTEST_SRC = $(SYS_DIR)/systest64.c $(SYS_DIR)/sysport.c $(EV_DIR)/evrun.c \
              $(EV_DIR)/evport.c $(GSTATE_SRC) \
              $(filter-out game/grp64.c,$(SYS_SRC)) game/physics64.c \
              game/stars64.c game/phys_c64.s game/rand_c64.s game/sqrt_c64.s
systest.prg: $(SYSTEST_SRC) $(SYS_DEP)
	$(CL65) -t c64 -Ors -I. -I$(EV_DIR) -I$(SYS_DIR) -DSTARS64_NO_NAMES \
	    -DPH_C -DSYS_NO_GROUPS -DSYS_NO_SIDE -DUQM_GAME_AT=0xC000 \
	    -Wl -D,__HIMEM__=0xC000 -Wl -D,__STACKSIZE__=0x600 \
	    -m systest.map -Ln systest.lbl -o $@ $(SYSTEST_SRC)
	@rm -f game/*.o $(SYS_DIR)/*.o $(EV_DIR)/*.o
vice-sys: systest.prg sysport
	sh tools/vicesys.sh systest.prg ./sysport

# game/rand_c64.s against TFB_Random's C, edge seeds and 40000 others
randtest: $(SYS_DIR)/randtest64.c
	$(CC) $(C89FLAGS) -o $@ $<
randtest.prg: $(SYS_DIR)/randtest64.c game/rand_c64.s
	$(CL65) -t c64 -Ors -o $@ $^
	@rm -f game/*.o $(SYS_DIR)/*.o
# (and RAND_FAST's, LANDER's)
randtestf.prg: $(SYS_DIR)/randtest64.c game/rand_c64.s
	$(CL65) -t c64 -Ors -DRAND_FAST --asm-define RAND_FAST -o $@ $^
	@rm -f game/*.o $(SYS_DIR)/*.o
# (and RAND_FUSED's TFB_Random, LANDER's)
randtestu.prg: $(SYS_DIR)/randtest64.c game/rand_c64.s
	$(CL65) -t c64 -Ors -DRAND_FAST -DRAND_FUSED --asm-define RAND_FAST \
	    --asm-define RAND_FUSED -o $@ $^
	@rm -f game/*.o $(SYS_DIR)/*.o
# (and RAND_SHIFT's, SOLARSYS's)
randtests.prg: $(SYS_DIR)/randtest64.c game/rand_c64.s
	$(CL65) -t c64 -Ors -DRAND_FAST --asm-define RAND_FAST \
	    --asm-define RAND_SHIFT -o $@ $^
	@rm -f game/*.o $(SYS_DIR)/*.o
vice-rand: randtest.prg randtestf.prg randtests.prg randtestu.prg randtest
	sh tools/vicerand.sh randtest.prg ./randtest
	sh tools/vicerand.sh randtestf.prg ./randtest
	sh tools/vicerand.sh randtests.prg ./randtest
	sh tools/vicerand.sh randtestu.prg ./randtest

# every day of every scenario the same on both sides (the diff shows the
# first difference); the hashes go to $(EV_DIR)/expect.txt
evcheck: evuqm evport $(EV_BINS)
	@for s in $(EV_SCEN); do \
	    ./evuqm ev_$$s.bin > ev_$$s.uqm; ./evport ev_$$s.bin > ev_$$s.port; \
	    diff ev_$$s.uqm ev_$$s.port | head -20; \
	    cmp -s ev_$$s.uqm ev_$$s.port || exit 1; \
	    echo "$$s $$(tail -1 ev_$$s.port)"; \
	 done > ev_now.txt
	@mv ev_now.txt $(EV_DIR)/expect.txt
	@cat $(EV_DIR)/expect.txt
	@echo "evcheck: the port's events are UQM's, every day"

# without ../uqm: the port still gives the hashes evcheck recorded
evexpect: evport $(EV_BINS)
	@for s in $(EV_SCEN); do \
	    echo "$$s $$(./evport ev_$$s.bin -q)"; done > ev_now.txt
	@cmp ev_now.txt $(EV_DIR)/expect.txt
	@echo "evexpect: the events give the hashes evcheck recorded"

evscen.h: $(EV_SCEN:%=$(EV_DIR)/scen/%.txt) $(EV_DIR)/evscen.py
	$(PYTHON) $(EV_DIR)/evscen.py --header $@ \
	    $(EV_SCEN:%=$(EV_DIR)/scen/%.txt)
evtest.prg: $(EV_DIR)/evc64.c $(EV_DIR)/fletch_c64.s game/rand_c64.s \
            $(EV_PORT_SRC) evscen.h \
            $(EV_DEP)
	$(CL65) -t c64 -Ors -I. -I$(EV_DIR) -DEV_TIMING \
	    -Wl -D,__HIMEM__=0xB6E0 -m evtest.map -Ln evtest.lbl -o $@ \
	    $(EV_DIR)/evc64.c $(EV_DIR)/evrun.c $(EV_DIR)/evport.c \
	    $(EV_DIR)/fletch_c64.s game/rand_c64.s game/sqrt_c64.s $(GSTATE_SRC)
	@rm -f game/*.o *.o $(EV_DIR)/*.o
vice-ev: evtest.prg evport $(EV_BINS)
	sh $(EV_DIR)/vice-ev.sh evtest.prg evtest.lbl ./evport $(EV_BINS)

test_starmap: test_starmap.c game/smtest64.c game/starmap64.c \
              game/smsearch64.c game/stars64.c game/bitmap64.c $(GSTATE_SRC) \
              $(GAME_HDR) $(UQM_DATA)
	$(CC) $(C89FLAGS) -o $@ test_starmap.c game/smtest64.c \
	    game/starmap64.c game/smsearch64.c game/stars64.c game/bitmap64.c \
	    $(GSTATE_SRC)

# the star map's search by name (game/smsearch64.c) against UQM's own
# (pstarmap.c's functions, cut by tools/smsearch_oracle.py): every
# star's name typed, and random text, each with 12 "next" presses
test_smsearch: test_smsearch.c game/smsearch64.c game/starmap64.h \
               data/stars64.h $(GAME_HDR)
	$(CC) $(C89FLAGS) -o $@ test_smsearch.c game/smsearch64.c \
	    game/stars64.c $(GSTATE_SRC)
smsearch_uqm: tools/smsearch_oracle.py data/stars64.h game/starmap64.h
	$(PYTHON) tools/smsearch_oracle.py $(UQM_DIR) smsearch_uqm.c
	$(CC) -std=gnu99 -O2 -w -I. -o $@ smsearch_uqm.c
smsearchcheck: test_smsearch smsearch_uqm tools/smsearch_queries.py
	$(PYTHON) tools/smsearch_queries.py data/stars64.h > smsearch_q.txt
	./smsearch_uqm < smsearch_q.txt > smsearch_uqm.txt
	./test_smsearch < smsearch_q.txt > smsearch_c64.txt
	cmp smsearch_uqm.txt smsearch_c64.txt
	@echo "smsearchcheck: $$(wc -l < smsearch_q.txt) queries, the port's search is UQM's"
vice-starmap: uqm64_t.d81 test_starmap
	sh tools/vicesm.sh uqm64_t.d81 starmap_t.lbl ./test_starmap
vice-starmap-prof: uqm64_p.d81 test_starmap
	sh tools/vicesm.sh uqm64_p.d81 starmap_p.lbl ./test_starmap

HYTEST_SRC  = test_hyper.c game/hytest64.c game/hyper64.c game/hyrender64.c \
              game/stars64.c game/physics64.c $(GSTATE_SRC)
test_hyper: $(HYTEST_SRC) $(GAME_HDR) $(HYPER_DATA)
	$(CC) $(C89FLAGS) -o $@ $(HYTEST_SRC)
vice-hyper: uqm64_h.d81 test_hyper
	sh tools/vicehy.sh uqm64_h.d81 hyper_t.lbl ./test_hyper

# Phase 2's exit criterion: the speed of the flight from Sol to a star
# (the to_star segment's frames alone, HY_SEGT=1); its checks as above.
# (main_hyper.c touched: the build with the flag, then without it again)
vice-hyper-speed: test_hyper
	touch game/main_hyper.c
	$(MAKE) uqm64_h.d81 HY_XFLAGS=-DHY_SEGT=1
	sh tools/vicehy.sh uqm64_h.d81 hyper_t.lbl ./test_hyper
	touch game/main_hyper.c

# a sampling profile of the check's segment HY_SEG (default 1, to_star)
HY_SEG ?= 1
vice-hyper-prof:
	sh tools/hyprof.sh $(HY_SEG)

SSTEST_C    = game/ip64.c game/ipdraw64.c game/bitmap64.c game/stars64.c \
              game/physics64.c $(SYS_SRC) $(GSTATE_SRC)
SSTEST_SRC  = test_solarsys.c game/sstest64.c game/ss64.c game/ipgrp64.c game/ssr64.c \
              game/grpinit64.c $(SSTEST_C)
ORTEST_SRC  = test_orbit.c game/ortest64.c game/orbit64.c game/orbr64.c game/side64.c \
              game/campsys64.c game/campcall64.c \
              game/topo64.c game/orbtopo64.c game/orbsph64.c \
              tools/orbcheck/orbmodel.c $(SSTEST_C)
test_solarsys: $(SSTEST_SRC) $(GAME_HDR) $(SS_DATA)
	$(CC) $(C89FLAGS) -DSS_NO_EVENTS -o $@ $(SSTEST_SRC)
test_orbit: $(ORTEST_SRC) $(GAME_HDR) $(SS_DATA) game/orbsph64.h \
            tools/orbcheck/orbmodel.h data/sphere64.h data/lander64.h
	$(CC) $(C89FLAGS) -o $@ $(ORTEST_SRC)
SCTEST_SRC  = test_ssscale.c game/ss64.c game/ipgrp64.c game/grpinit64.c $(SSTEST_C)
SITEST_SRC  = test_ssint.c game/ss64.c game/ipgrp64.c game/grpinit64.c $(SSTEST_C)
# ss64.c's ss_intersect against UQM's pixel test, everywhere (test_ssint.c)
test_ssint: $(SITEST_SRC) $(GAME_HDR) $(SS_DATA)
	$(CC) $(C89FLAGS) -DSS_INT_CHECK -o $@ $(SITEST_SRC)
ssintcheck: test_ssint
	./test_ssint
test_ssscale: $(SCTEST_SRC) $(GAME_HDR) $(SS_DATA)
	$(CC) $(C89FLAGS) -o $@ $(SCTEST_SRC)
vice-solarsys: uqm64_s.d81 test_solarsys
	SS_ADDR=c400 sh tools/vicess.sh ss uqm64_s.d81 solarsys_t.lbl ./test_solarsys
vice-orbit: uqm64_o.d81 test_orbit
	sh tools/vicess.sh or uqm64_o.d81 orbit_t.lbl ./test_orbit

uqm-test: evexpect test_starmap test_hyper test_solarsys test_orbit \
          test_ssscale
	./test_ssscale
	./test_starmap
	./test_hyper
	./test_solarsys | tail -1
	./test_orbit | tail -1

# --- the dialogue (Phase 5, C64FULLUQMPORT.md section 7.9) ---------------
#
#   make commwalk       host: each of UQM's 27 dialogue scripts (copied
#                       from ../uqm into commsrc/ by tools/mkcommsrc.sh,
#                       built against game/commshim) walked with fuzzed
#                       games and random responses on the C64's runtime
#                       (game/commglue64.c), under the sanitizers:
#                       every phrase in its text, every talk ends
COMM_HDR    = game/commrt64.h game/commshim/comm64.h
COMM_SHIM   = -Igame/commshim -I.
COMMWALK_N  = 2000
commsrc/stamp: tools/mkcommsrc.sh
	rm -rf commsrc
	sh tools/mkcommsrc.sh $(UQM_DIR)/src/uqm/comm commsrc
	@touch $@
# (the scripts are UQM's C99; built in commsrc/, one object each)
commsrc/scripts.a: commsrc/stamp $(COMM_HDR) game/gstate64.h data/state64.h
	rm -f commsrc/*.o $@
	cd commsrc && $(CC) -std=gnu99 -w -g -O1 \
	    -fsanitize=address,undefined -fno-sanitize-recover=undefined \
	    -I../game/commshim -I.. -c */*.c
	ar rcs $@ commsrc/*.o
test_commwalk: tools/commwalk.c game/commglue64.c game/sis64.c $(GSTATE_SRC) \
               commsrc/scripts.a $(COMM_HDR) $(GAME_HDR)
	$(CC) $(SANFLAGS) -pedantic-errors -Wall -Wextra $(COMM_SHIM) -o $@ \
	    tools/commwalk.c game/commglue64.c game/sis64.c $(GSTATE_SRC) commsrc/scripts.a
commwalk: test_commwalk
	ASAN_OPTIONS=detect_leaks=0 ./test_commwalk $(UQM_DIR)/content \
	    $(COMMWALK_N)

# the COMM program (game/main_comm.c): text mode, the script an overlay
# (commovl/c<id>: tools/mkcomm.py), the alien's words in banks
# (commtext/t<id><b>: tools/mktext.py); comm_t (COMM_AUTO): every
# script by rule, its checksums against the host's (make vice-comm)
COMM_PRG_SRC = game/main_comm.c game/commglue64.c game/sis64.c game/campcall64.c \
              game/campadd64.c game/input_c64.c game/dsave_c64.s \
              $(filter-out game/gnew64.c,$(GSTATE_SRC)) \
              game/crt0_prg.s game/stack_c64.s game/irq_c64.s \
              game/keys_c64.s game/kbd_c64.s game/rand_c64.s \
              game/disk_c64.s game/sqrt_c64.s game/unpk_c64.s \
              game/ctext_c64.s
COMM_FLAGS  = -DPRG_COMM $(COMM_SHIM) --asm-include-dir game \
              --asm-define NO_BATTLE $(LD_BLINK) \
              --asm-define RESIDENT --asm-define COMM_SPLIT
# its music (C64FULLUQMPORT.md section 7.16): the player's code at
# $CC00 (prg.cfg MUSRAM: its font's reversed half), with the starbase's
# tune; the aliens' songs in the scripts' overlays (tools/mkcomm.py)
COMM_MUS    = game/music_c64.s game/commmus_c64.s
comm.prg: $(COMM_PRG_SRC) $(COMM_HDR) $(GAME_HDR) $(UQM_DATA) prg.cfg \
          drive81.bin data/lrep64.h data/commdict64.h $(COMM_MUS) \
          game/music64.h uqmmusic/stamp
	$(CL65) $(PRG_FLAGS) $(COMM_FLAGS) $(MUS_MODE) --asm-define MUS_LITE \
	    --asm-define MUS_HIGH --asm-define MUS_SFX --asm-define SFX_HIGH \
	    -Wl -D,__HIMEM__=0x7380 \
	    -m comm.map -Ln comm.lbl -o $@ $(COMM_PRG_SRC) $(COMM_MUS)
	@rm -f game/*.o *.o
	@$(PYTHON) tools/prginfo.py $@ comm.map 0x7380
comm_t.prg: $(COMM_PRG_SRC) game/gnew64.c $(COMM_HDR) $(GAME_HDR) \
            $(UQM_DATA) prg.cfg drive81.bin data/commdict64.h
	$(CL65) $(PRG_FLAGS) $(COMM_FLAGS) --asm-define NO_MUSIC -DCOMM_AUTO \
	    -Wl -D,__HIMEM__=0x7380 \
	    -m comm_t.map -Ln comm_t.lbl -o $@ $(COMM_PRG_SRC) game/gnew64.c
	@rm -f game/*.o *.o
	@$(PYTHON) tools/prginfo.py $@ comm_t.map 0x7380
# the SLIDES program (game/main_slides.c): the intro and the ending's
# slides, from the story disk (uqm64s.d81); the loader's save area
# (DISK_SAVE) after its font
SLIDES_SRC  = game/main_slides.c game/slides_c64.s game/input_c64.c \
              game/music_c64.s game/slmus_c64.s \
              game/crt0_prg.s game/stack_c64.s game/keys_c64.s \
              game/kbd_c64.s game/disk_c64.s
SLIDES_FLAGS = -DPRG_SLIDES --asm-include-dir game \
              --asm-define NO_BATTLE --asm-define NO_MUSIC \
              --asm-define RESIDENT --asm-define DISK_SAVE=0xCC00
slides.prg: $(SLIDES_SRC) game/res64.h game/input64.h data/slides64.h \
            game/music64.h uqmmusic/stamp prg.cfg
	$(CL65) $(UQM_PRG_FLAGS) $(SLIDES_FLAGS) -m slides.map -Ln slides.lbl \
	    -o $@ $(SLIDES_SRC)
	@rm -f game/*.o *.o
	@$(PYTHON) tools/prginfo.py $@ slides.map $(RES_LOW)
# UQM's music for the game's programs (tools/mkmusic.py, from ../uqm):
# uqmmusic/<name>.bin; make sids: each as a PSID too, uqmmusic/<name>.sid
# (VICE's vsid plays them)
uqmmusic/stamp: tools/mkmusic.py tools/mod2sid.py
	$(PYTHON) tools/mkmusic.py $(UQM_DIR)/content/base uqmmusic
	@touch $@
sids: uqmmusic/stamp game/music_c64.s
	$(PYTHON) tools/mkmusic.py $(UQM_DIR)/content/base uqmmusic --sid
# the presentations (from ../uqm; needs Pillow; data/slides is kept)
slides:
	$(PYTHON) tools/mkslides.py $(UQM_DIR)/content/base data/slides \
	    data/slides64.h
# the story disk: the presentations (SLIDES asks for it), and SuperMelee
# (the title asks for it): MELEE (melee_u), MELEE64's BATTLE with its
# ships, race overlays (ovl/) and loading pictures (data/pics)
uqm64s.d81: $(wildcard data/slides/s*) melee_u.pk battle_u.pk ovlu \
            $(wildcard data/pics/p??) lrep/stamp
	c1541 -format "uqm64 story,u7" d81 $@ >/dev/null
	for f in data/slides/s*; do \
	    c1541 $@ -write $$f $$(basename $$f) >/dev/null; done
	c1541 $@ -write melee_u.pk melee -write battle_u.pk battle >/dev/null
	c1541 $@ -write lrep/credits credits >/dev/null   # (COMM's end)
	for f in data/ships/s*.spr; do \
	    c1541 $@ -write $$f $$(basename $$f .spr) >/dev/null; done
	for f in data/digi/d?? data/digi/e?? data/pics/p??; do \
	    c1541 $@ -write $$f $$(basename $$f) >/dev/null; done
	for f in ovlu/R??A ovlu/R??B; do \
	    c1541 $@ -write $$f \
	    $$(basename $$f | tr '[:upper:]' '[:lower:]') >/dev/null; done
	c1541 $@ -list 2>/dev/null | tail -1
	$(PYTHON) tools/chkhash.py $@ >/dev/null

# a new seed for the 1581 directory cache's name hashes (game/hseed.inc),
# when a disk's check above finds two names sharing one
hseed: uqm64.d81 uqm64s.d81
	$(PYTHON) tools/chkhash.py --pick uqm64.d81 uqm64s.d81

# the lander's reports (from ../uqm): lrep/lrep<b> and their index,
# data/lrep64.h (in git)
lrep/stamp: tools/mklrep.py tools/mktext.py tools/pack.py game/commrt64.h \
            data/plan64.h
	$(PYTHON) tools/mklrep.py $(UQM_DIR)/src $(UQM_DIR)/content lrep \
	    data/lrep64.h
	@touch $@
# the text (from ../uqm; slow: some 45 s)
commtext/stamp: tools/mktext.py tools/pack.py game/commrt64.h \
                data/commdict64.h | test_commwalk
	rm -rf commtext
	./test_commwalk --texts $(UQM_DIR)/content | $(PYTHON) tools/mktext.py commtext
	@touch $@
# the dialogue's portraits, data/portraits/v<id> (in git; in the scripts'
# overlay files), from ../uqm with mc64convert (Go; tools/mkportrait/go.mod
# names its copy); a sheet of them all, portraits.png; and the starbase's
# picture, data/portraits/starbase.raw (in git: sbpic below), its preview
# sbpic.png
portraits:
	cd tools/mkportrait && GOFLAGS=-mod=mod go build -o ../../mkportrait .
	$(PYTHON) tools/mkportraits.py $(UQM_DIR)/content/base ./mkportrait \
	    data/portraits portraits.png
	./mkportrait -cols 40 -rows 25 $(UQM_DIR)/content/base/ui/starbase-000.png \
	    data/portraits/starbase.raw sbpic.png
	./mkportrait -cols 40 -rows 22 -stretch \
	    $(UQM_DIR)/content/base/ui/shipyard-000.png \
	    data/portraits/shipyard.raw ydpic.png
	$(PYTHON) tools/mkyardicons.py $(UQM_DIR)/content/base ./mkportrait \
	    data/portraits/yardicons.raw ydicon.png
	$(PYTHON) tools/mkoutfit.py $(UQM_DIR)/content/base ./mkportrait \
	    data/portraits/outfit.raw data/portraits/outfitpieces.bin \
	    data/outfit64.h odpic.png
# the starbase's pictures (game/sbovl64.c pic_load): its menu's, the
# shipyard's hangar and its ships' icons, the outfit's blueprint and its
# pieces
sbpic: data/portraits/starbase.raw tools/mksbpic.py tools/pack.py
	$(PYTHON) tools/mksbpic.py --under 12 21 0 19 data/portraits/starbase.raw $@
ydpic: data/portraits/shipyard.raw tools/mksbpic.py tools/pack.py
	$(PYTHON) tools/mksbpic.py data/portraits/shipyard.raw $@
ydicon: data/portraits/yardicons.raw tools/mkydicon.py tools/pack.py
	$(PYTHON) tools/mkydicon.py data/portraits/yardicons.raw $@
odpic: data/portraits/outfit.raw tools/mksbpic.py tools/pack.py
	$(PYTHON) tools/mksbpic.py data/portraits/outfit.raw $@
odicon: data/portraits/outfitpieces.bin tools/mkydicon.py tools/pack.py
	$(PYTHON) tools/mkydicon.py --plain data/portraits/outfitpieces.bin $@
# the shipyard's tune, for COMM's font's RAM ($C800) while the hangar shows
ydtune: uqmmusic/stamp
	$(PYTHON) -c "d = open('uqmmusic/shipyard_s.bin', 'rb').read(); \
	    assert len(d) <= 0x400; open('$@', 'wb').write(bytes([0, 0xC8]) + d)"
# the dialogue's dictionary, data/commdict64.h (in git), made again from
# the text (slow: some minutes)
commdict: test_commwalk
	rm -rf commtext
	./test_commwalk --texts $(UQM_DIR)/content | \
	    $(PYTHON) tools/mktext.py --dict commtext
	@touch commtext/stamp
commovl/stamp: comm.prg commtext/stamp commsrc/stamp tools/mkcomm.py \
               commovl.cfg tools/mksyms.py $(wildcard data/portraits/v??) \
               tools/mod2sid.py
	./test_commwalk --texts $(UQM_DIR)/content | \
	    $(PYTHON) tools/mkcomm.py comm.lbl commtext commovl data/portraits \
	    --music $(UQM_DIR)/content/base
	@touch $@
# the starbase's overlay (outfit, shipyard): commovl/sb
SBOVL_SRC = game/sbovl64.c game/sb64.c game/ovlui64.c game/sbmus_c64.s
commovl/sb: comm.prg $(SBOVL_SRC) game/sb64.h game/sis64.h uqmmusic/stamp \
            data/outfit64.h \
            $(COMM_HDR) \
            tools/mkcomm.py commovl.cfg tools/mksyms.py
	$(PYTHON) tools/mkcomm.py --sb comm.lbl commovl $(SBOVL_SRC)
# the ship's menu's (devices, cargo, roster, save and load, the title,
# the game over): commovl/mn
MNOVL_SRC = game/menuovl64.c game/ship64.c game/save64.c game/worlds64.c \
            game/wlsave64.c game/ovlui64.c
commovl/mn: comm.prg $(MNOVL_SRC) $(MENU_HDR) game/sis64.h $(COMM_HDR) \
            tools/mkcomm.py commovl.cfg tools/mksyms.py
	$(PYTHON) tools/mkcomm.py --mn comm.lbl commovl $(MNOVL_SRC)
commovl_t/stamp: comm_t.prg commtext/stamp commsrc/stamp tools/mkcomm.py \
                 commovl.cfg tools/mksyms.py
	./test_commwalk --texts $(UQM_DIR)/content | \
	    $(PYTHON) tools/mkcomm.py comm_t.lbl commtext commovl_t
	@touch $@

uqm-data:
	$(PYTHON) tools/mkstate.py $(UQM_DIR) data/state64.h --check
	$(PYTHON) tools/mkstars.py $(UQM_DIR) data/stars64.h
	$(PYTHON) tools/mkplan.py $(UQM_DIR) data/plan64.h
	$(PYTHON) tools/mkfleet.py $(UQM_DIR) data/fleet64.h
	$(PYTHON) tools/mktiny.py $(UQM_DIR)/content/base data/tiny64.h
	/usr/bin/python3 tools/mkhyper.py $(UQM_DIR)/content/base data/hyper64.h
	/usr/bin/python3 tools/mklander.py $(UQM_DIR) $(TOPO_DIR)/hist.txt \
	    data/lander64.h

# --- assets ---------------------------------------------------------------

gfx:
	$(PYTHON) tools/mkgfx.py $(UQM) data/gfx64.h

font:
	$(PYTHON) tools/mkfont64.py data/font64.h

clean:
	rm -f *.prg.hi *.prg.ent *.prg.spr *.prg.top
	rm -rf $(SAN_DIR) commsrc commtext commovl commovl_t lrep
	rm -f test_save test_ship svoff.s svlayout savedit_ui.d81 savedit.png comm.prg comm.pk comm.map comm.lbl comm_t.prg comm_t.pk comm_t.map comm_t.lbl uqmbcm.prg uqmbcmp.prg uqm64_c.d81 sbpic ydpic ydicon ydtune odpic odicon
	rm -f res.bin resuqm.bin res.o drive.bin drive81.bin boot.prg bootp.prg melee.prg battle.prg melee.pk battle.pk battlec.prg battlec.pk \
	      melee.map melee.lbl battle.map battle.lbl battlec.map battlec.lbl melee_t.* battle_t.* \
	      melee64_switch.d64 vice_switch.png
	rm -rf gev
	rm -f melee_u.prg melee_u.pk melee_u.map melee_u.lbl battle_u.pk battle_u.prg battle_u.map battle_u.lbl \
	      uqm64_ml.d81 uqm64s_ml.d81 SHOT_melee.png SHOT_melee_fail.png
	rm -f starmap.prg starmap_t.prg starmap.pk starmap_t.pk starmap.map \
	      starmap.lbl starmap_t.map starmap_t.lbl uqmboot.prg uqmbootp.prg \
	      starmap_p.* uqm64.d81 uqm64_v.d81 uqm64_t.d81 uqm64_p.d81 test_starmap evport evuqm ev_*.bin \
	      hyper.prg hyper_t.prg hyper.pk hyper_t.pk hyper.map hyper.lbl \
	      hyper_t.map hyper_t.lbl hyper_t.dbg uqm64_h.d81 uqmbsm.prg uqmbsmp.prg \
	      test_hyper \
	      ev_*.uqm ev_*.port ev_now.txt evscen.h evtest.prg evtest.map \
	      evtest.lbl
	rm -rf ovl_switch ovlu ssovl_slice landerovl lander_tovl lander_tripovl
	rm -f lander.prg lander.pk lander.map lander.lbl lander_t.prg \
	      lander_t.pk lander_t.map lander_t.lbl lander_trip.prg \
	      lander_trip.pk lander_trip.map lander_trip.lbl lndtopo.prg \
	      lndtopo_t.prg lndtopo_trip.prg lndsp1.prg lndspr.prg lndho.prg \
	      lndtopo.lz lndtopo_t.lz lndtopo_trip.lz lndtopo_m.lz lndsp1.lz lndspr.lz \
	      uqmbld.prg uqmbldp.prg uqm64_l.d81 test_lander
	rm -f solarsys_slice.prg solarsys_slice.pk solarsys_slice.map solarsys_slice.lbl uqm64_slice.d81
	rm -f viciitest test_physics test_menu test_fuzz test_camp test_starbase test_sbui test_commwalk game_main_host test_pipeline \
	      vicshow vicdump melee64.prg melee64p.prg melee64_*p.prg melee64_perf.prg melee64.map melee64.lbl \
	      melee64_perf.map melee64_perf.lbl \
	      melee64_fps.prg melee64_fps.map melee64_fps.lbl \
	      melee64_rchk.prg melee64_rchk.map melee64_rchk.lbl \
	      game/*.o *.o shot_*.ppm test_*.pbm vice_*.png sheet_*.pbm \
	      vicshow_*.pbm race_*.ppm \
	      melee64_rbench1.* melee64_rbench2.* melee64_perf.d64 \
	      melee64_rchk_race1.* melee64_rchk_race2.* \
	      melee64_fps.d64 melee64_rchk.d64 \
	      ovl/* ovlc/* ovl_rbench1/* ovl_rbench2/* ovl_melee64_*/*

.PHONY: all test prg prgs ovl ovlu d64 vice-samatra vice-play vice-gev vice-slides slides vice-switch vice-switch-kernal run vice-test vice-bench vice-fps vice-rchk vice-race vice-race-rchk gfx font music digi pics clean c64check \
        fuzz chkasm chkdata sanitize vice-pack uqm64 run-uqm64 evcheck evexpect \
        vice-ev vice-starmap vice-starmap-prof vice-hyper vice-hyper-speed \
        vice-hyper-prof         uqm-test uqm-data commwalk vice-comm \
        vice-lander vice-lander-all topo-check topo-hist

# music (melee64port.md section 10): tools/mod2sid.py
music:
	$(PYTHON) tools/mod2sid.py --all

# digitized sounds of race code (section 11.5): tools/mkdigi.py
UQM_SHIPS = ../uqm/content/base/ships
# the ships' loading-screen pictures (needs Pillow; data/pics is kept)
pics:
	$(PYTHON) tools/mkpic.py $(UQM_SHIPS) data/pics

digi:
	$(PYTHON) tools/mkdigi.py $(UQM_SHIPS) data/digi
