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
TESTSRC:= $(wildcard $(ROOT)/tests/*.c)
TESTOBJ:= $(patsubst $(ROOT)/tests/%.c,$(BUILD)/obj/tests/%.o,$(TESTSRC))
DEPS   := $(OBJS:.o=.d) $(TESTOBJ:.o=.d)

.PHONY: all lib status clean test abicheck fused enginecheck viewcheck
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
	$(CC) $(CFLAGS) $(TESTFLAGS) -c -o $@ $<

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
TRACE  := $(ROOT)/traces/login-admin.trace
test: $(TESTBIN) $(TARGET)
	@$(TESTBIN)
	@$(ROOT)/tests/realbin_test.sh $(TARGET) $(TRACE)
	@$(ROOT)/tests/ci_test.sh $(ROOT)/ci.sh $(ROOT)/../.github/workflows/client.yml
	@$(ROOT)/tests/provenance_test.sh $(ROOT)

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

# The fused engine+client binary: the ENGINE's own build, driven from here.
# MODS_DIR points its mod mechanism at mods/ in this repo, so the client
# compiles with the game's flags, headers and ABI without the engine tree
# being written to; EXTRA_OBJS puts the netcode archive on the same link.
# Everything the build produces — objects, the binary, the viewer — lands in
# $(FUSED), under this repo. The viewer is the engine's, unmodded, and is
# built here only so the window can be opened from one build directory.
FUSED := $(BUILD)/fused
fused: $(LIB)
	@$(MAKE) -s -f $(firstword $(MAKEFILE_LIST)) enginecheck
	$(MAKE) -f $(ENGINE)/pc/Makefile -j$$(nproc) \
	    BUILD=$(FUSED) MODS_DIR=$(ROOT)/mods MODS=platrevamp EXTRA_OBJS=$(LIB)
	@$(MAKE) -s -f $(ENGINE)/pc/Makefile BUILD=$(FUSED) pcview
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
enginecheck:
	@pin=`grep -vE '^[[:space:]]*(#|$$)' $(ENGINE_COMMIT_FILE) | head -1 | tr -d '[:space:]'`; \
	 head=`git -C $(ENGINE) rev-parse HEAD 2>/dev/null`; \
	 if [ -z "$$head" ]; then \
	   echo "enginecheck: SKIP (no engine git HEAD at $(ENGINE))"; \
	 elif [ -z "$$pin" ]; then \
	   echo "enginecheck: SKIP (no pinned commit in $(ENGINE_COMMIT_FILE))"; \
	 elif [ "$$pin" = "$$head" ]; then \
	   echo "enginecheck: ok (engine at pinned `echo $$pin | cut -c1-10`)"; \
	 else \
	   echo "======================================================================"; \
	   echo " enginecheck: DRIFT -- the engine moved under the fused build."; \
	   echo "   pinned : $$pin"; \
	   echo "   engine : $$head"; \
	   echo " The fused build is known to work against the pinned commit. If it now"; \
	   echo " fails to build, this drift is the reason, not your client change. To"; \
	   echo " adopt the newer engine: verify 'make -C mmo fused' still builds and"; \
	   echo " boots, re-check any patches under mods/platrevamp/patches/ still apply,"; \
	   echo " then update mmo/ENGINE_COMMIT. See mmo/mods/platrevamp/README.md,"; \
	   echo " 'Pinning the engine, and knowing when it moves'."; \
	   echo "======================================================================"; \
	 fi

# Drift guard: every ABI flag we pin must still be what the engine compiles with.
abicheck:
	@ec=0; eng="$$($(MAKE) -s -f $(ENGINE)/pc/Makefile cflags 2>/dev/null | tr '\n' ' ')"; \
	 if [ -z "$$eng" ]; then echo "abicheck: SKIP (engine build unavailable at $(ENGINE))"; exit 0; fi; \
	 for f in $(ABI) $(STD); do \
	   case " $$eng " in *" $$f "*) ;; *) echo "abicheck: DRIFT — engine no longer uses '$$f'"; ec=1;; esac; \
	 done; \
	 [ $$ec -eq 0 ] && echo "abicheck: ok (ABI flags match engine)" || true; \
	 exit $$ec

clean:
	rm -rf $(BUILD)
