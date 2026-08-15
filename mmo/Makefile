# Makefile — the native PlatRevamp client.
#
# A standalone C program (socket + codec + session) built 32-bit so its struct
# layout matches the base engine it will later link with. It does not pull in
# the engine's objects or headers yet; that link is an additive change later,
# not an ABI change, because the ABI flags below are the engine's.

ROOT   := $(abspath $(dir $(lastword $(MAKEFILE_LIST))))
ENGINE ?= $(HOME)/decomp/pokeplatinum
BUILD  ?= $(ROOT)/build
TARGET := $(BUILD)/platrevamp-client
TESTBIN:= $(BUILD)/mmo-tests
LIB    := $(BUILD)/libplatrevamp.a

CC     ?= gcc
AR     ?= ar

# The base engine's 32-bit ABI. `make abicheck` confirms these still match what
# the engine compiles with, so the layout can never silently drift.
ABI    := -m32 -fno-pie
STD    := -std=gnu99 -fms-extensions -fno-strict-aliasing -fwrapv -fcommon
# -MMD -MP emits a .d beside every object listing the headers it read, so editing
# a header rebuilds what included it. Without this an edited struct leaves stale
# objects linked against the new one, and the tests report field-by-field garbage.
CFLAGS := $(ABI) -O1 -g $(STD) -MMD -MP -Wall -Wextra -Wno-unused-parameter -I$(ROOT)/include
LDFLAGS:= $(ABI) -no-pie
LDLIBS := -lm

SRCS   := $(filter-out $(ROOT)/src/main.c,$(wildcard $(ROOT)/src/*.c))
LIBOBJS:= $(patsubst $(ROOT)/src/%.c,$(BUILD)/obj/%.o,$(SRCS))
OBJS   := $(LIBOBJS) $(BUILD)/obj/main.o
# tests/view_drive.c is not one of these: it is SDL and native, the other end of
# the window rather than a suite that links the client, and it is built by the
# VIEWDRIVE rule below.
TESTSRC:= $(filter-out $(ROOT)/tests/view_drive.c,$(wildcard $(ROOT)/tests/*.c))
# viewer/view_geom.c is the window's geometry, and it is SDL-free on purpose so
# the -m32 suite can hold it to the properties a picture must not lose. It is
# compiled twice — here for the tests, and natively for the window itself.
# launcher/launch_plan.c is the same arrangement for the front door: settings,
# their file, and the two command lines Play turns them into, with the SDL in
# launcher.c beside it.
# viewer/view_status.c is the third: the window's end of the session-state
# page, SDL-free so the suite can hold what a player is told to the state that
# was published, with no window and no server.
TESTOBJ:= $(patsubst $(ROOT)/tests/%.c,$(BUILD)/obj/tests/%.o,$(TESTSRC)) \
          $(BUILD)/obj/viewer/view_geom.o $(BUILD)/obj/viewer/view_status.o \
          $(BUILD)/obj/launcher/launch_plan.o
DEPS   := $(OBJS:.o=.d) $(TESTOBJ:.o=.d)

.PHONY: all lib status clean test abicheck fused enginecheck patchcheck viewcheck \
        viewer launcher package porttest portbench portasan portubsan portmelon \
        portroot portdiff portreach portscope enginewip pincheck
.DEFAULT_GOAL := all
all: $(TARGET)

# The netcode built as a standalone archive with an explicit C API (client.h),
# so a program that already owns main() — the engine — can link it in. The CLI
# and the test binary are two front ends over this same archive.
lib: $(LIB)

-include $(DEPS)

$(BUILD)/obj/%.o: $(ROOT)/src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c -o $@ $<

# The suites that read committed capture fixtures locate them from the repo
# root, so a test binary built anywhere still finds them.
TESTFLAGS := -DMMO_REPO_ROOT='"$(ROOT)/.."'

$(BUILD)/obj/tests/%.o: $(ROOT)/tests/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(TESTFLAGS) -I$(ROOT)/viewer -I$(ROOT)/launcher -c -o $@ $<

$(BUILD)/obj/viewer/%.o: $(ROOT)/viewer/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -I$(ROOT)/viewer -c -o $@ $<

$(BUILD)/obj/launcher/%.o: $(ROOT)/launcher/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -I$(ROOT)/launcher -c -o $@ $<

$(LIB): $(LIBOBJS)
	@mkdir -p $(BUILD)
	$(AR) rcs $@ $(LIBOBJS)

$(TARGET): $(BUILD)/obj/main.o $(LIB)
	@mkdir -p $(BUILD)
	$(CC) $(LDFLAGS) -o $@ $(BUILD)/obj/main.o $(LIB) $(LDLIBS)

$(TESTBIN): $(TESTOBJ) $(LIB)
	@mkdir -p $(BUILD)
	$(CC) $(LDFLAGS) -o $@ $(TESTOBJ) $(LIB) $(LDLIBS)

# Build and print a machine-readable verdict. Never exits non-zero on a link
# failure — it records the failure in a marker and reports it as text — so a
# caller can grep the result without the make invocation itself aborting.
status:
	@mkdir -p $(BUILD)
	@rm -f $(BUILD)/link-failed
	@$(MAKE) -s -f $(firstword $(MAKEFILE_LIST)) all 2>$(BUILD)/link.log || touch $(BUILD)/link-failed
	@echo "C files compiled: $(words $(OBJS))"
	@if [ -f $(TARGET) ] && [ ! -f $(BUILD)/link-failed ]; then \
	   echo "link: ok ($(TARGET))"; \
	 else \
	   echo "link: *** FAILED -- see $(BUILD)/link.log ***"; \
	   grep -m3 -E 'undefined reference|multiple definition|error:|Error' $(BUILD)/link.log | sed 's/^/  /' || true; \
	 fi

# Deterministic self-tests (codec round-trips, frame/crypto known answers).
# Two front ends run here: the in-process suite that links libplatrevamp.a, and
# realbin_test.sh, which drives the actual product binary ($(TARGET)) as a
# subprocess — a test that links its own copy of nothing.
#
# viewer_test.sh is the fifth, and it needs the two SDL programs: it drives the
# real window over a synthetic frame page and the real launcher with no display.
# They are prerequisites only where SDL2 is installed — the client builds and
# tests without it, and putting the whole suite behind a package it does not
# need would cost more than the two checks are worth. The script says SKIP when
# they are missing, so a machine without SDL2 is told rather than quietly
# running fewer checks.
#
# crowd_test.sh is the sixth, heap_test.sh the seventh, name_test.sh the eighth,
# label_test.sh the ninth and ceiling_test.sh the tenth; they are the five that
# run the fused build, because the overworld's pool capacities, the traps on
# them, the field's heaps, the width of a trainer name and where a nameplate
# lands on screen are all engine-side and nothing that links libplatrevamp.a can
# see any of it. All five SKIP without `make fused` and without a ROM. Where
# they run, the crowd costs three eight-second boots, the heap one longer one —
# it walks a crowd across three maps, which is the only way to see memory that
# is given back at the wrong time — the name two short ones, the label four, two
# of which dump the rasterizer's own polygon list so the projection can be
# compared with it, and the ceiling three: one that reads back the size each
# raised pool and heap was actually built at, and two that shrink a field heap
# until the map load cannot be paid for and check the run stops loudly.
#
# charmap_test.sh is the eleventh and needs only the engine checkout, not a build
# of it: it re-derives the generated charcode table from the engine's own
# character map, the way abicheck re-reads the engine's own flags. pincheck_test.sh
# is the twelfth and the same shape: it mints an engine-surface manifest into a
# temp file and breaks it seven ways, so `pincheck: ok` has to have been earned.
# It checks the tool, not today's drift — the committed manifest is allowed to go
# stale and `make pincheck` is what says so.
#
# limits_test.sh is the thirteenth and needs nothing at all: it reads the pool
# capacities, heap raises, cull reserve and charcode-table size back out of the
# mod sources and requires ENGINE_LIMITS.md to publish those numbers, because a
# page that describes the engine's walls is the one thing here that can go wrong
# without a build noticing.
#
# world_test.sh is the fourteenth and the same shape one level out: it surveys
# the platinum field data the engine draws and the pret map data the server
# generates from, asserts the structure a Sinnoh reader will depend on — every
# land-data chunk's header accounting for its bytes, the terrain plane where the
# engine's own constants put it, every warp resolving, every event inside its
# matrix — and then requires WORLD.md to publish what it measured. It reads the
# engine checkout and the decomp submodules and writes nothing.
TRACE  := $(ROOT)/traces/login-admin.trace
test: $(TESTBIN) $(TARGET)
	@$(TESTBIN)
	@$(ROOT)/tests/realbin_test.sh $(TARGET) $(TRACE)
	@$(ROOT)/tests/ci_test.sh $(ROOT)/ci.sh $(ROOT)/../.github/workflows/client.yml
	@$(ROOT)/tests/provenance_test.sh $(ROOT)
	@$(ROOT)/tests/package_test.sh $(ROOT)
	@$(ROOT)/tests/viewer_test.sh $(ROOT) $(BUILD)
	@$(ROOT)/tests/crowd_test.sh $(ROOT) $(BUILD) $(ENGINE)
	@$(ROOT)/tests/heap_test.sh $(ROOT) $(BUILD) $(ENGINE)
	@$(ROOT)/tests/name_test.sh $(ROOT) $(BUILD) $(ENGINE)
	@$(ROOT)/tests/label_test.sh $(ROOT) $(BUILD) $(ENGINE)
	@$(ROOT)/tests/ceiling_test.sh $(ROOT) $(BUILD) $(ENGINE)
	@$(ROOT)/tests/charmap_test.sh $(ROOT) $(ENGINE)
	@$(ROOT)/tests/pincheck_test.sh $(ROOT) $(ENGINE)
	@$(ROOT)/tests/limits_test.sh $(ROOT)
	@$(ROOT)/tests/world_test.sh $(ROOT) $(ENGINE)

# Frame-channel drift guard. include/view_channel.h is our copy of the layout of
# the shared page the game publishes frames into, held here so the window can be
# built without the engine checkout on the include path. viewer/channel_drift.c
# compiles both copies into one program and compares every constant and every
# field offset, so a page that moves in the engine tree is reported as drift
# instead of turning into a viewer that reads each field one slot late.
#
# Native, not $(ABI): the viewer is a 64-bit program because the host's SDL2 is
# one — that ABI split is the reason the two sides meet in a page and not a
# link. The page itself is all uint32_t and so has the same layout either way,
# which this check also happens to confirm.
#
# SKIPs cleanly when the engine is absent, like enginecheck: the mirror is what
# lets this repo build a window without that tree, so needing it here would
# defeat the point. Not part of `test` for the same reason.
VIEWCHECK := $(BUILD)/viewcheck
.PHONY: viewcheck
viewcheck:
	@if [ ! -f $(ENGINE)/pc/include/pc_view.h ]; then \
	   echo "viewcheck: SKIP (no engine headers at $(ENGINE))"; \
	 else \
	   mkdir -p $(BUILD); \
	   $(CC) -O1 -Wall -Wextra -I$(ROOT)/include -I$(ENGINE)/pc/include \
	       -o $(VIEWCHECK) $(ROOT)/viewer/channel_drift.c && $(VIEWCHECK); \
	 fi

# The window, built from sources under mmo/ and from nothing else. NO RULE HERE
# MAY REACH INTO $(ENGINE): the whole point of mirroring the page in
# include/view_channel.h is that the program a player launches is this repo's and
# builds without that checkout present. `make viewcheck` is what keeps the mirror
# honest, and it is a separate, skippable target for exactly that reason.
#
# Native, not $(ABI): the game is -m32 because its struct layouts are the
# console's, and the host's SDL2 is a 64-bit ELF a 32-bit process can neither
# link nor dlopen. That split is why the two meet in a shared page at all, so the
# window is a 64-bit program and the page is all uint32_t.
VIEWER  := $(BUILD)/platrevamp-view
VIEWSRC := $(ROOT)/viewer/viewer.c $(ROOT)/viewer/view_geom.c \
           $(ROOT)/viewer/view_font.c $(ROOT)/viewer/view_input.c \
           $(ROOT)/viewer/view_status.c
VIEWHDR := $(ROOT)/viewer/view_geom.h $(ROOT)/viewer/view_font.h \
           $(ROOT)/viewer/view_input.h $(ROOT)/viewer/view_status.h \
           $(ROOT)/include/view_channel.h $(ROOT)/include/text_channel.h \
           $(ROOT)/include/status_channel.h
SDL2_CONFIG ?= sdl2-config
VIEWFLAGS := -O2 -g -std=gnu99 -Wall -Wextra -Wno-unused-parameter \
             -I$(ROOT)/include -I$(ROOT)/viewer

viewer: $(VIEWER)

$(VIEWER): $(VIEWSRC) $(VIEWHDR)
	@if ! command -v $(SDL2_CONFIG) >/dev/null 2>&1; then \
	   echo "viewer: *** $(SDL2_CONFIG) not found — install SDL2's development"; \
	   echo "viewer:     package, or set SDL2_CONFIG=/path/to/sdl2-config ***"; \
	   exit 1; \
	 fi
	@mkdir -p $(BUILD)
	$(CC) $(VIEWFLAGS) `$(SDL2_CONFIG) --cflags` -o $@ $(VIEWSRC) \
	    `$(SDL2_CONFIG) --libs` -lm
	@echo "viewer: ok ($(VIEWER))"

# The front door: the window a player meets before a frame exists. Native and
# SDL for the same reason the viewer is, and under mmo/ like the rest of it —
# no rule here reaches into $(ENGINE) either. It reuses the viewer's glyphs and
# fitting rather than carrying a second copy, and launch_plan.c, which holds
# everything it decides without a screen, is also compiled -m32 into `test`.
LAUNCHER  := $(BUILD)/platrevamp-launch
LAUNCHSRC := $(ROOT)/launcher/launcher.c $(ROOT)/launcher/launch_plan.c \
             $(ROOT)/viewer/view_font.c $(ROOT)/viewer/view_geom.c
LAUNCHHDR := $(ROOT)/launcher/launch_plan.h $(ROOT)/viewer/view_font.h \
             $(ROOT)/viewer/view_geom.h $(ROOT)/include/status_channel.h \
             $(ROOT)/include/text_channel.h

launcher: $(LAUNCHER)

$(LAUNCHER): $(LAUNCHSRC) $(LAUNCHHDR)
	@if ! command -v $(SDL2_CONFIG) >/dev/null 2>&1; then \
	   echo "launcher: *** $(SDL2_CONFIG) not found — install SDL2's development"; \
	   echo "launcher:     package, or set SDL2_CONFIG=/path/to/sdl2-config ***"; \
	   exit 1; \
	 fi
	@mkdir -p $(BUILD)
	$(CC) $(VIEWFLAGS) -I$(ROOT)/launcher `$(SDL2_CONFIG) --cflags` -o $@ \
	    $(LAUNCHSRC) `$(SDL2_CONFIG) --libs` -lm
	@echo "launcher: ok ($(LAUNCHER))"

# The other end of the window, for viewer_test.sh: a synthetic publisher, a
# counter for the picture it produced, and the player — SDL's own key state, a
# virtual game controller and a warped pointer, through view_input.c unmodified.
# Native and SDL like the two programs it drives, and it links their sources
# rather than a copy, so it exercises what the window ships.
VIEWDRIVE    := $(BUILD)/platrevamp-viewdrive
VIEWDRIVESRC := $(ROOT)/tests/view_drive.c $(ROOT)/viewer/view_input.c \
                $(ROOT)/viewer/view_geom.c

$(VIEWDRIVE): $(VIEWDRIVESRC) $(VIEWHDR)
	@mkdir -p $(BUILD)
	$(CC) $(VIEWFLAGS) `$(SDL2_CONFIG) --cflags` -o $@ $(VIEWDRIVESRC) \
	    `$(SDL2_CONFIG) --libs` -lm

# Where SDL2 is installed, `make test` builds these three and viewer_test.sh
# drives them; where it is not, that script says SKIP. Declared here rather than
# on the `test` rule above because these names are defined below it.
SDL2_OK := $(shell command -v $(SDL2_CONFIG) >/dev/null 2>&1 && echo yes)
test: $(if $(SDL2_OK),$(VIEWER) $(LAUNCHER) $(VIEWDRIVE))

# The fused engine+client binary: the ENGINE's own build, driven from here.
# MODS_DIR points its mod mechanism at mods/ in this repo, so the client
# compiles with the game's flags, headers and ABI without the engine tree
# being written to; EXTRA_OBJS puts the netcode archive on the same link.
# Everything the build produces — objects and the binary — lands in $(FUSED),
# under this repo. The window is no longer part of it: `viewer` above builds
# ours from sources under mmo/, so nothing in this file compiles a program out
# of $(ENGINE) any more.
FUSED := $(BUILD)/fused
# What makes a build of the engine this client rather than the base game, named
# once so a sanitizer tree is built from the same sources as the ship one and
# cannot quietly measure a different program.
FUSEDVARS := MODS_DIR=$(ROOT)/mods MODS=platrevamp EXTRA_OBJS=$(LIB)
# Not a prerequisite of the window: a machine with no SDL2 can still build and
# run the port headless (play.sh --dump-frames), and `make viewer` is what
# play.sh names when the window is missing.
fused: $(LIB)
	@$(MAKE) -s -f $(firstword $(MAKEFILE_LIST)) enginecheck
	@$(MAKE) -s -f $(firstword $(MAKEFILE_LIST)) patchcheck
	$(MAKE) -f $(ENGINE)/pc/Makefile -j$$(nproc) BUILD=$(FUSED) $(FUSEDVARS)
	@echo "fused: ok ($(FUSED)/pokeplatinum)"

# Engine drift guard: the fused build stacks this client onto engine sources
# that advance in the engine repo next door, so it is authored against one known
# commit (ENGINE_COMMIT). Compare the engine's HEAD to that pin and warn loudly
# on drift, so a fused build that breaks after an engine bump reports "the engine
# moved" rather than a confusing compile error deep in engine sources. Never
# fatal: the engine legitimately advances under us and most moves don't break
# fused — this is context, not a gate. `fused` runs it first; it also stands
# alone. SKIPs cleanly when the engine has no reachable git HEAD.
ENGINE_COMMIT_FILE := $(ROOT)/ENGINE_COMMIT
#
# Drift alone turned out to be a poor question. The last bump crossed 43 engine
# commits and 6,080 changed files, and three of them touched anything this build
# depends on -- so a banner that fires on the sha alone is a banner nobody can
# act on, and after a while nobody reads. `pincheck` (ENGINE_SURFACE) answers the
# question that can be acted on, and this target now leads with it: a drift whose
# surface is clean gets one line, and a drift that reaches something we patch or
# include gets the banner.
enginecheck:
	@pin=`grep -vE '^[[:space:]]*(#|$$)' $(ENGINE_COMMIT_FILE) | head -1 | tr -d '[:space:]'`; \
	 head=`git -C $(ENGINE) rev-parse HEAD 2>/dev/null`; \
	 if [ -z "$$head" ]; then \
	   echo "enginecheck: SKIP (no engine git HEAD at $(ENGINE))"; \
	   exit 0; \
	 elif [ -z "$$pin" ]; then \
	   echo "enginecheck: SKIP (no pinned commit in $(ENGINE_COMMIT_FILE))"; \
	   exit 0; \
	 fi; \
	 surface=`$(ROOT)/tools/engine_surface.sh --engine $(ENGINE) --root $(ROOT) --check 2>&1`; \
	 st=$$?; \
	 if [ "$$pin" = "$$head" ]; then \
	   echo "enginecheck: ok (engine at pinned `echo $$pin | cut -c1-10`)"; \
	 elif [ $$st -eq 0 ]; then \
	   echo "enginecheck: engine is `git -C $(ENGINE) rev-list --count $$pin..$$head 2>/dev/null` commit(s) past the pin"; \
	   echo "  and none of them reached this build's surface -- context, not an action."; \
	 else \
	   echo "======================================================================"; \
	   echo " enginecheck: DRIFT -- the engine moved under the fused build, and it"; \
	   echo " moved somewhere this build depends on."; \
	   echo "   pinned : $$pin"; \
	   echo "   engine : $$head"; \
	   echo " The fused build is known to work against the pinned commit. If it now"; \
	   echo " fails to build, this drift is the reason, not your client change."; \
	   echo " Bumping is a procedure, not an edit: mmo/ENGINE_COMMIT lists it, and"; \
	   echo " mmo/mods/platrevamp/README.md, 'Pinning the engine, and knowing when it"; \
	   echo " moves', says when it is worth doing at all."; \
	   echo "======================================================================"; \
	 fi; \
	 echo "$$surface"; \
	 $(MAKE) -s -f $(firstword $(MAKEFILE_LIST)) enginewip

# The content half of the pin, standalone and with a real exit status: which of
# the engine paths this build depends on have moved since ENGINE_COMMIT was
# verified. Deliberately NOT in `make test` -- it would turn every unrelated run
# red the moment a stranger's editor touched one of our headers, which is the
# wallpaper this was built to end. It gates a pin bump, and it reports inside
# enginecheck. tools/engine_surface.sh carries the reasoning.
pincheck:
	@$(ROOT)/tools/engine_surface.sh --engine $(ENGINE) --root $(ROOT) --check

# The other half of drift, and the one that cost this project an hour: the
# engine checkout can be MID-EDIT. Its own work runs in that tree beside ours,
# so a fused build taken while its sources are half-changed can be broken by
# something nobody committed and nobody will ever be able to reproduce. A
# rebuild an hour later fixes it and reads like a haunting.
#
# Not a gate, deliberately: a dirty engine builds fine almost always, and
# refusing to build would hand a stranger's editor a veto over this project.
# What it does is put the sentence in the log, so a fused build that suddenly
# fails to boot is read as "the engine is mid-edit" and not as "my patch".
enginewip:
	@n=`git -C $(ENGINE) status --porcelain -- . 2>/dev/null | wc -l`; \
	 if [ "$$n" -gt 0 ]; then \
	   echo " enginecheck: the engine checkout is MID-EDIT -- $$n uncommitted file(s)."; \
	   echo "   A fused build taken now is built against sources nobody committed."; \
	   echo "   If it stops booting, re-check after that tree settles before"; \
	   echo "   believing anything here caused it:"; \
	   git -C $(ENGINE) status --porcelain -- . 2>/dev/null | head -8 | sed 's/^/     /'; \
	 fi

# Patch-context guard, and the reason it is fatal where enginecheck is not.
#
# The engine's compile rule applies mods/platrevamp/patches/<path>.patch with
# `patch --forward` at the default fuzz. Measured against the engine's own
# history, that gives a patch two ways to go wrong and only one of them is
# loud. If a hunk stops applying outright the object is dropped, the link glob
# finds no .o, and the link fails on the file's symbols -- loud, and you cannot
# miss it. If the context merely rots, fuzz still lands the hunk, somewhere,
# and the build succeeds with one SKIP-less line of nothing. This target is
# that second case: it re-cuts the same pipeline the compile uses (strip_asm,
# then the engine's own pc/patches diff, then ours) and insists on exact
# context. It found the encounter patch had been landing on fuzz since it was
# written -- its blank context line had lost its leading space.
patchcheck:
	@$(ROOT)/tools/patch_survival.sh --engine $(ENGINE) --gate

# Drift guard: every ABI flag we pin must still be what the engine compiles with.
abicheck:
	@ec=0; eng="$$($(MAKE) -s -f $(ENGINE)/pc/Makefile cflags 2>/dev/null | tr '\n' ' ')"; \
	 if [ -z "$$eng" ]; then echo "abicheck: SKIP (engine build unavailable at $(ENGINE))"; exit 0; fi; \
	 for f in $(ABI) $(STD); do \
	   case " $$eng " in *" $$f "*) ;; *) echo "abicheck: DRIFT — engine no longer uses '$$f'"; ec=1;; esac; \
	 done; \
	 [ $$ec -eq 0 ] && echo "abicheck: ok (ABI flags match engine)" || true; \
	 exit $$ec

# ---------------------------------------------------------------- instruments
#
# The engine ships a harness this client can borrow whole: its own test suite, a
# per-frame benchmark, ASan and UBSan trees, a melonDS differential, a reach
# probe. Every one of them takes the binary it measures as an input, so every
# one of them can be pointed at the FUSED build instead of the base game's.
#
# None of them is the engine's target run as it stands, and that is the only
# reason these rules exist: `make -f pc/Makefile asan` builds into the engine
# checkout, and this project does not write there. Each rule below sets BUILD
# itself so every artifact lands under mmo/build.
#
# WHAT EACH IS WORTH OVER AN ENGINE THIS CLIENT CHANGED ON PURPOSE is
# INSTRUMENTS.md, along with the ones that cannot be pointed here at all and
# what each cost when it was measured. Read it before trusting a green one: a
# build that moved the heaps cannot match a pinned memory image, and a
# differential whose oracle already disagrees with the base port is not
# measuring this client.
PYTHON  ?= python3
PC_ROM  ?= $(ENGINE)/build/rom/pokeplatinum.us.nds

# SKIP rather than fail where the build or the ROM is missing, the way the four
# fused checks in `make test` do: a machine with neither still runs the rest.
port_guard = if [ ! -x $(1)/pokeplatinum ]; then \
                 echo "$(2): SKIP (no build at $(1) -- run \`make -C mmo $(3)\`)"; exit 0; \
             fi; \
             if [ ! -f $(PC_ROM) ]; then \
                 echo "$(2): SKIP (no ROM at $(PC_ROM))"; exit 0; \
             fi

# The engine suite over our binary: every test in it that drives the binary,
# less the ones that shell `make` back into the engine tree and less `replay`,
# which a modded build cannot answer (INSTRUMENTS.md says why, and the answer is
# not "it is broken"). Name tests to run fewer:
#     make -C mmo porttest PORT_TESTS=corpus
PORT_TESTS ?= determinism mi_selftest png_decode widescreen hd3d view_channel \
              session save_durable save_lab battle_math clock_rollover corpus \
              fast_forward polys cli state_digest sym selftest

# Run out of the view rather than out of the engine, and with no PC_BIN: under
# the view the suite's own default binary IS the fused build, and everything it
# mints or caches lands in the view's build/ instead of the engine's.
#
# The `cd` is not tidiness. The port takes its ROM at a path relative to the
# working directory, and pc_corpus.py strips every PC_ variable out of the
# environment it gives the port, so PC_ROM cannot reach it: the only way a
# station finds the ROM is that the directory it is run from has a build/rom in
# it. Run this from anywhere else and eight boots fail with "cannot open the ROM
# image", which reads like a missing ROM and is not one.
porttest: portroot
	@set -e; $(call port_guard,$(FUSED),porttest,fused); \
	 cd $(PORTROOT) && $(PYTHON) pc/tests/run_tests.py $(PORT_TESTS)

# Where a frame's time goes. BENCH_FRAMES and BENCH_SCRIPT are the engine
# rule's own knobs and are forwarded rather than copied, so this file never
# holds a second default for either.
portbench:
	@set -e; $(call port_guard,$(FUSED),portbench,fused); \
	 PC_ROM=$(PC_ROM) $(MAKE) -f $(ENGINE)/pc/Makefile bench -j$$(nproc) \
	     BUILD=$(FUSED) $(FUSEDVARS) \
	     $(if $(BENCH_FRAMES),BENCH_FRAMES=$(BENCH_FRAMES)) \
	     $(if $(BENCH_SCRIPT),BENCH_SCRIPT=$(BENCH_SCRIPT))

# The two detectors, each in its own tree beside the ship build. HALT=0 is not a
# shrug: two findings that belong to the engine sit on paths every run crosses --
# one on every boot that mints a save, one on every ball thrown in a battle --
# and halting on either ends the boot before the thing under test happens.
# tools/port_sanitize.sh catalogues the reports instead, carries the two by name
# with what proved each one the engine's, and fails on anything else.
ASANDIR  := $(BUILD)/asan
UBSANDIR := $(BUILD)/ubsan

portasan: $(LIB)
	$(MAKE) -f $(ENGINE)/pc/Makefile ASAN=1 ASAN_HALT=0 -j$$(nproc) \
	    BUILD=$(ASANDIR)/fused $(FUSEDVARS)
	@$(ROOT)/tools/port_sanitize.sh asan $(ROOT) $(ASANDIR) $(ENGINE) $(PC_ROM)

portubsan: $(LIB)
	$(MAKE) -f $(ENGINE)/pc/Makefile UBSAN=1 UBSAN_HALT=0 -j$$(nproc) \
	    BUILD=$(UBSANDIR)/fused $(FUSEDVARS)
	@$(ROOT)/tools/port_sanitize.sh ubsan $(ROOT) $(UBSANDIR) $(ENGINE) $(PC_ROM)

# The differential oracle: melonDS built headless into a program that writes the
# same trace the port writes. The mkdir is load-bearing -- the engine's rule
# opens its cmake log inside $(BUILD) before anything has created it.
MELONHOST := $(BUILD)/melon/pcdiff-melon
portmelon:
	@mkdir -p $(BUILD)/melon
	$(MAKE) -f $(ENGINE)/pc/Makefile melon BUILD=$(BUILD)/melon

# An engine-shaped directory whose build/ is ours, and the thing that makes the
# rest of this block possible: four of the harness's programs find their root
# from their own path and their binary underneath it, and two of them write what
# they compute. tools/port_root.sh carries the reasoning; everything in the view
# is a symlink except the build/ it makes, which is the only thing any
# instrument writes to.
PORTROOT := $(BUILD)/portroot
portroot:
	@set -e; $(call port_guard,$(FUSED),portroot,fused); \
	 $(ROOT)/tools/port_root.sh $(ENGINE) $(PORTROOT) $(FUSED)/pokeplatinum $(MELONHOST)

# Run the port and the console over the same ROM and report where they first
# disagree. DIFF_ARGS is pcdiff.py's own flag set (--frames, --every, --input,
# --sav, --keep); nothing is defaulted here that the script already defaults.
portdiff: portroot
	@set -e; if [ ! -x $(MELONHOST) ]; then \
	     echo "portdiff: SKIP (no oracle -- run \`make -C mmo portmelon\`)"; exit 0; \
	 fi; \
	 $(PYTHON) $(PORTROOT)/pc/diff/pcdiff.py $(DIFF_ARGS)

# How far the fused build gets before it stops, and what stopped it. The script
# owns every default, including the frame cap, and this only forwards an
# override -- a second copy of that number here is exactly how the engine's own
# `reach` went stale next door.
portreach: portroot
	@$(if $(REACH_FRAMES),REACH_FRAMES=$(REACH_FRAMES) )$(PORTROOT)/pc/reach.sh

# Which engine sources this client changes -- the differential's blind spot, and
# the answer to "is this file ours now". Read out of the tree, so it cannot go
# stale the way a list in a document does.
portscope:
	@cd $(ROOT)/mods/platrevamp/patches && \
	 n=`find . -name '*.patch' | wc -l`; \
	 echo "engine sources this client patches ($$n):"; \
	 find . -name '*.patch' | sed 's|^\./||; s|\.patch$$||; s|^|  |' | sort
	@cd $(ROOT)/mods/platrevamp/src && \
	 n=`ls *.c | wc -l`; \
	 echo "new translation units compiled as game code ($$n):"; \
	 ls *.c | sed 's|^|  mods/platrevamp/src/|'
	@echo "plus everything downstream of what those decide: heap sizes, the"
	@echo "overworld's pool capacities, who decides an encounter, name width."

# The release: the three programs laid out so each one's own default lookup
# finds the next, plus the text saying what a player must supply. Not a
# prerequisite of anything above — it copies what those targets built and
# refuses by name if one of them has not run — so a machine with no engine and
# no SDL2 can still build and test the client.
package:
	@$(ROOT)/package.sh

clean:
	rm -rf $(BUILD)
