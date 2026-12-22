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
            game/math_c64.s game/stack_c64.s game/irq_c64.s game/disk_c64.s \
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

test: viciitest test_physics test_menu test_fuzz game_main_host c64check chkasm
	./viciitest
	./test_physics
	./test_menu
	./test_fuzz 2000 3000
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
	@echo "sanitize: no memory errors or undefined behaviour found"

viciitest: viciitest.c vicii.c vicii.h
	$(CC) $(C89FLAGS) -o $@ viciitest.c vicii.c

SIM_SRC   = game/battle64.c game/physics64.c game/weapons64.c game/ai64.c \
            game/ships64.c game/race64.c $(RACE_SRC)

test_physics: test_physics.c $(SIM_SRC) $(GAME_HDR)
	$(CC) $(C89FLAGS) -o $@ test_physics.c $(SIM_SRC)

test_fuzz: test_fuzz.c $(SIM_SRC) $(GAME_HDR)
	$(CC) $(C89FLAGS) -o $@ test_fuzz.c $(SIM_SRC)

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
	@for f in $(GAME_SRC) $(RACE_SRC) game/input_c64.c display_c64.c game/main_c64.c; do \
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
OVL_DEP   = $(RACE_SRC) $(wildcard game/races/*_c64.s) ovl.cfg tools/mkovl.sh
ovl: battle.prg $(OVL_DEP)
	sh tools/mkovl.sh battle.lbl ovl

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
RES_BASE    = 0xB300
PRG_FLAGS   = -t c64 -C prg.cfg -Ors -I.
# assembled and linked with ld65 alone (no C library), failing on a warning
ASLINK      = sh tools/aslink.sh
PRG_ASM     = game/crt0_prg.s game/stack_c64.s game/irq_c64.s \
              game/music_c64.s game/keys_c64.s game/text_c64.s
MELEE_SRC   = game/menu64.c game/ships64.c game/text64.c game/game64.c \
              game/input_c64.c display_c64.c game/main_c64.c $(PRG_ASM)
BATTLE_SRC  = game/crt0_prg.s $(filter-out game/menu64.c,$(C64_SRC))

prgs: boot.prg melee.pk battle.pk

res.bin: game/res_c64.s game/unpack.inc res.cfg tools/aslink.sh
	$(ASLINK) res.cfg $@ game/res_c64.s

drive.bin: game/drive1541.s drive.cfg tools/aslink.sh
	$(ASLINK) drive.cfg $@ game/drive1541.s

boot.prg: game/boot_c64.s res.bin drive.bin boot.cfg tools/aslink.sh
	$(ASLINK) boot.cfg $@ game/boot_c64.s -D FIRST_PRG=0

# the boot file as it goes on the disk: packed (a self-unpacking program)
bootp.prg: boot.prg tools/pack.py tools/unpack_c64.s game/unpack.inc
	$(PYTHON) tools/pack.py boot.prg $@

melee.prg: $(MELEE_SRC) $(GAME_HDR) prg.cfg
	$(CL65) $(PRG_FLAGS) -DPRG_MELEE --asm-define NO_BATTLE -m melee.map \
	    -Ln melee.lbl -o $@ $(MELEE_SRC)
	@rm -f game/*.o *.o
	@$(PYTHON) tools/prginfo.py $@ melee.map $(RES_BASE)

battle.prg: $(BATTLE_SRC) $(GAME_HDR) prg.cfg
	$(CL65) $(PRG_FLAGS) -DPRG_BATTLE --asm-define RESIDENT -m battle.map \
	    -Ln battle.lbl \
	    -o $@ $(BATTLE_SRC)
	@rm -f game/*.o *.o
	@$(PYTHON) tools/prginfo.py $@ battle.map $(RES_BASE)

# the switch test: PRG_AUTOTEST builds of both programs (no player: CPU
# battles of 100 steps), their overlays and a disk of their own; VICE
# with a 1541's true drive emulation reports each switch's time
# (tools/viceswitch.sh)
melee_t.prg: $(MELEE_SRC) $(GAME_HDR) prg.cfg
	$(CL65) $(PRG_FLAGS) -DPRG_MELEE -DPRG_AUTOTEST --asm-define NO_BATTLE \
	    -m melee_t.map -Ln melee_t.lbl -o $@ $(MELEE_SRC)
	@rm -f game/*.o *.o
battle_t.prg: $(BATTLE_SRC) $(GAME_HDR) prg.cfg
	$(CL65) $(PRG_FLAGS) -DPRG_BATTLE -DPRG_AUTOTEST --asm-define RESIDENT \
	    -m battle_t.map \
	    -Ln battle_t.lbl -o $@ $(BATTLE_SRC)
	@rm -f game/*.o *.o
melee64_switch.d64: bootp.prg melee_t.pk battle_t.pk $(OVL_DEP)
	sh tools/mkovl.sh battle_t.lbl ovl_switch >/dev/null
	MODE_PRGS="melee=melee_t.pk battle=battle_t.pk" \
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

%.pk: %.prg tools/pack.py tools/unpack_c64.s game/unpack.inc
	$(PYTHON) tools/pack.py --stream $(RES_BASE) $< $@

# --- assets ---------------------------------------------------------------

gfx:
	$(PYTHON) tools/mkgfx.py $(UQM) data/gfx64.h

font:
	$(PYTHON) tools/mkfont64.py data/font64.h

clean:
	rm -rf $(SAN_DIR)
	rm -f res.bin res.o drive.bin boot.prg bootp.prg melee.prg battle.prg melee.pk battle.pk \
	      melee.map melee.lbl battle.map battle.lbl melee_t.* battle_t.* \
	      melee64_switch.d64 vice_switch.png
	rm -rf ovl_switch
	rm -f viciitest test_physics test_menu test_fuzz game_main_host test_pipeline \
	      vicshow vicdump melee64.prg melee64p.prg melee64_*p.prg melee64_perf.prg melee64.map melee64.lbl \
	      melee64_perf.map melee64_perf.lbl \
	      melee64_fps.prg melee64_fps.map melee64_fps.lbl \
	      melee64_rchk.prg melee64_rchk.map melee64_rchk.lbl \
	      game/*.o *.o shot_*.ppm test_*.pbm vice_*.png sheet_*.pbm \
	      vicshow_*.pbm race_*.ppm \
	      melee64_rbench1.* melee64_rbench2.* melee64_perf.d64 \
	      melee64_rchk_race1.* melee64_rchk_race2.* \
	      melee64_fps.d64 melee64_rchk.d64 \
	      ovl/* ovl_rbench1/* ovl_rbench2/* ovl_melee64_*/*

.PHONY: all test prg prgs ovl d64 vice-switch vice-switch-kernal run vice-test vice-bench vice-fps vice-rchk vice-race vice-race-rchk gfx font music digi pics clean c64check \
        fuzz chkasm chkdata sanitize vice-pack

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
