# Drives the ROM build's own asset rules without the ROM build's toolchain.
#
# The root Makefile cannot be entered here: parsing it wants winepath and the
# mwcc toolchain for targets this build never needs. But the asset rules
# themselves -- the message headers in files/msgdata/msg.mk, the NARC/naix
# rules in filesystem.mk and the per-file nitrogfx rules it includes -- are
# native, given the tool variables below. Restating any of them by hand is
# how an index goes subtly wrong, so this file restates none: it defines what
# common.mk would have and includes the ROM build's own rule files.
#
#   make -f pc/assets.mk headers    the msgenc headers asm and C include
#   make -f pc/assets.mk naix      every .naix a decompiled source includes
#
# pc/Makefile's `assets` target builds the tools and runs both.

WORK_DIR   := .
TOOLSDIR   := tools
EXE        :=
SED        := sed
RM         := rm -f
PYTHON     := python3

# NODEP skips the csv manifest dependency scan, which wants the ROM build's
# object tree; the csv2bin outputs it guards are still built by their own
# rules when a NARC needs them.
NODEP      := 1

NARC       := $(TOOLSDIR)/nitroarc/nitroarc
NITROGFX   := $(TOOLSDIR)/nitrogfx/nitrogfx
GFX        := $(NITROGFX)
CSV2BIN    := $(TOOLSDIR)/csv2bin/csv2bin
O2NARC     := $(TOOLSDIR)/o2narc/o2narc
JSONPROC   := $(TOOLSDIR)/jsonproc/jsonproc
MSGENC     := $(TOOLSDIR)/msgenc/msgenc
OBJCOPY    ?= objcopy

# MWAS/MWCC stay deliberately undefined here: a NARC whose members are
# assembled script bytecode needs the ROM toolchain, and its rule failing
# loudly is better than a wrong archive. Those archives are built by the root
# Makefile instead, when the toolchain is installed -- see `naix` below.

rwildcard=$(foreach d,$(wildcard $(1:=/*)),$(call rwildcard,$d,$2) $(filter $(subst *,%,$2),$d))

include config.mk
include filesystem.mk

# The .naix set is derived from the decompiled sources' own includes, exactly
# the way pc/Makefile derives everything else: one member missing on disk
# silently shifts every index behind it, so the list must not be curated by
# hand. Sources spell the path relative to files/ (they compile with -i
# files).
NAIX_REFS := $(shell grep -rhoP '\#include "\K[^"]+\.naix' src 2>/dev/null | sort -u)
# The targets are the .narc, never the .naix: nitroarc's --index-namespace
# writes the index as a side effect of creating the archive, and the
# `%.naix: %.narc` line in filesystem.mk carries no recipe of its own.
NARC_TARGETS := $(addprefix files/,$(NAIX_REFS:.naix=.narc))
NAIX_TARGETS := $(addprefix files/,$(NAIX_REFS))

# A few archives are the exception to that. scr_seq and item_data hold
# members assembled from source, and the two zukan indexes are written under
# a name with the game version filtered out, which no .narc rule produces.
# The root Makefile has the rules and the flags for both cases, so when the
# ROM toolchain is installed it is asked for the indexes themselves rather
# than the archives. Without it the rules above still build the rest.
MWASMARM := $(wildcard $(TOOLSDIR)/mwccarm/2.0/sp2p2/mwasmarm.exe)

headers: $(FIRST_MSG_H_GEN)

ifeq ($(MWASMARM),)
naix: $(NARC_TARGETS)
else
naix:
	@$(MAKE) $(NAIX_TARGETS)
endif
	@echo "  NAIX    $(words $(NAIX_REFS)) archive indexes referenced by decompiled C"

.PHONY: headers naix
