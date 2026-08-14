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

CC     ?= gcc

# The base engine's 32-bit ABI. `make abicheck` confirms these still match what
# the engine compiles with, so the layout can never silently drift.
ABI    := -m32 -fno-pie
STD    := -std=gnu99 -fms-extensions -fno-strict-aliasing -fwrapv -fcommon
CFLAGS := $(ABI) -O1 -g $(STD) -Wall -Wextra -Wno-unused-parameter -I$(ROOT)/include
LDFLAGS:= $(ABI) -no-pie
LDLIBS := -lm

SRCS   := $(filter-out $(ROOT)/src/main.c,$(wildcard $(ROOT)/src/*.c))
LIBOBJS:= $(patsubst $(ROOT)/src/%.c,$(BUILD)/obj/%.o,$(SRCS))
OBJS   := $(LIBOBJS) $(BUILD)/obj/main.o
TESTSRC:= $(wildcard $(ROOT)/tests/*.c)
TESTOBJ:= $(patsubst $(ROOT)/tests/%.c,$(BUILD)/obj/tests/%.o,$(TESTSRC))

.PHONY: all status clean test abicheck
.DEFAULT_GOAL := all
all: $(TARGET)

$(BUILD)/obj/%.o: $(ROOT)/src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD)/obj/tests/%.o: $(ROOT)/tests/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c -o $@ $<

$(TARGET): $(OBJS)
	@mkdir -p $(BUILD)
	$(CC) $(LDFLAGS) -o $@ $(OBJS) $(LDLIBS)

$(TESTBIN): $(LIBOBJS) $(TESTOBJ)
	@mkdir -p $(BUILD)
	$(CC) $(LDFLAGS) -o $@ $(LIBOBJS) $(TESTOBJ) $(LDLIBS)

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
test: $(TESTBIN)
	@$(TESTBIN)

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
