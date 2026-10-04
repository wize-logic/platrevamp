# Native PC build.
#
#   make -f pc/Makefile            build build/pc/pokeheartgold
#   make -f pc/Makefile coverage   report ARM/Thumb translation coverage
#   make -f pc/Makefile status     report what is still unresolved at link time
#   make -f pc/Makefile assets     generate the headers asm and C include
#   make -f pc/Makefile clean
#
# This does not produce a ROM. It statically recompiles the ARM and Thumb
# assembly in this tree into C (tools/armrec/), compiles that alongside the
# already-decompiled C, and links a native 32-bit x86 binary -- see the ABI
# variable below for why 32-bit is a correctness requirement. The pipeline is
# the one built for pokediamond's PC port, carried to this tree.

ROOT     := $(patsubst %/,%,$(dir $(lastword $(MAKEFILE_LIST))))/..
BUILD    := $(ROOT)/build/pc
RECOMP   := $(BUILD)/recomp
RECOMP7  := $(BUILD)/recomp7
# Every object and every generated file depends on this: the flags live here,
# and make cannot see a flag change on its own. Defined up here because make
# expands a prerequisite list when it reads the rule.
MAKEFILE := $(ROOT)/pc/Makefile
OBJ      := $(BUILD)/obj
TARGET   := $(BUILD)/pokeheartgold

# make predefines CC as "cc", so ?= would never fire. Only override the
# built-in default, leaving an explicitly supplied CC alone.
ifeq ($(origin CC),default)
CC := gcc
endif

# ccache when it is installed, skipped silently when it is not. armrec names
# each output after its input and the source list is a wildcard, so a change
# to armrec.py rebuilds every generated file while typically changing a
# handful; ccache turns the rest into hits.
CCACHE := $(shell command -v ccache 2>/dev/null)
ifneq ($(CCACHE),)
ifeq (,$(findstring ccache,$(CC)))
CC := $(CCACHE) $(CC)
endif
endif
PYTHON   ?= python3
ARMREC   := $(ROOT)/tools/armrec/armrec.py

# Optimising a million lines of generated code is slow and buys little until
# the port runs.
OPT      ?= -O1

# The port is built 32-bit, and this is not negotiable: it is what makes the
# decompiled headers describe the guest. Struct fields in a DS decomp are
# guest offsets, and on an LP64 host every pointer member is 4 bytes too
# wide, so recompiled code (which indexes guest structs by guest offset) and
# decompiled C (which indexes the host struct) would disagree about where
# every field behind the first pointer lives. i386 also matches the DS on the
# legacy ARM rule that `long long` is 4-aligned rather than 8.
#
# -fno-pie because this gcc defaults to PIE, and i386 PIE reaches globals
# through the GOT, which needs a base register set up by a prologue the
# recompiled translation units do not have. Absolute references are what
# identity-mapped guest memory wants anyway.
#
# Requires gcc-multilib and libc6-dev-i386.
ABI      := -m32 -fno-pie

# What the ROM build defines, from config.mk, plus PLATFORM_PC for the port's
# own seams. The lib objects build with only the SDK half there; the game
# defines are unused in them, so one list serves both.
GAME_DEFS := -DHEARTGOLD -DGAME_REMASTER=0 -DENGLISH -DPM_KEEP_ASSERTS
SDK_DEFS  := -DSDK_ARM9 -DSDK_CODE_ARM -DSDK_FINALROM

# Include order matters: pc/include shadows the SDK headers that need
# overriding -- above all nitro/types.h, where the original spells u32 as
# `unsigned long` and the override pins it to uint32_t, which is 32 bits
# whatever the host ABI. The rest is MWCFLAGS' own list.
INCLUDES := -I$(ROOT)/pc/include \
            -I$(ROOT)/src \
            -I$(ROOT)/include \
            -I$(ROOT)/include/library \
            -I$(ROOT)/files \
            -I$(ROOT)/lib/include \
            -I$(ROOT)/lib/dsprot/include \
            -I$(ROOT)/tools/armrec

CFLAGS   := $(ABI) $(OPT) -g -std=gnu99 -fms-extensions -fno-strict-aliasing -fwrapv \
            -include $(ROOT)/pc/include/pc_prelude.h $(INCLUDES) \
            -w -DPLATFORM_PC $(GAME_DEFS) $(SDK_DEFS)

# Generated code is machine output; its warnings are noise.
RECOMP_CFLAGS := $(ABI) $(OPT) -g -std=gnu99 -fno-strict-aliasing -fwrapv \
                 -I$(ROOT)/tools/armrec -w

# Recompiled code keeps guest pointers in 32-bit registers. The guest regions
# are identity-mapped, so host text must not land on top of main RAM
# (0x02000000), ITCM (0x01FF8000) or DTCM (0x027E0000); 0x10000000 clears all
# three. armrec_extern_addr() still checks at runtime.
LDFLAGS  := $(ABI) -no-pie -Wl,-Ttext-segment=0x10000000
LDLIBS   := -lm

# What the assembler searched, transcribed from MWASFLAGS in common.mk. The
# repository root stands in for mwasmarm's `-i .` cwd; armrec's own
# asm_incdirs() adds sub/ ahead of this list for a sub/ file.
AS_INCLUDES := --include $(ROOT) \
               --include $(ROOT)/include \
               --include $(ROOT)/asm/include \
               --include $(ROOT)/files \
               --include $(ROOT)/lib/asm/include \
               --include $(ROOT)/lib/NitroDWC/asm/include \
               --include $(ROOT)/lib/MSL_C/asm/include \
               --include $(ROOT)/lib/NitroSDK/asm/include \
               --include $(ROOT)/lib/syscall/asm/include \
               --include $(ROOT)/asm \
               --include $(ROOT)/files/msgdata \
               --include $(ROOT)/lib/include

AS_DEFINES  := $(patsubst -D%,--define %,$(GAME_DEFS)) --define SDK_ASM

# Overlay membership lives in main.lsf rather than in the directory layout
# (there are no per-overlay directories here), so armrec reads a generated
# transcription of the linker spec. The same parse also supplies every
# SDK_OVERLAY_<name>_ID as an absolute symbol -- on hardware those come from
# the SDK linker script, and nothing else in this build defines them.
OVERLAY_MAP   := $(BUILD)/overlay-map.txt
OVERLAY_IDS_C := $(BUILD)/overlay_ids.c
GEN_OVMAP     := $(ROOT)/tools/armrec/gen_overlay_map.py

$(OVERLAY_MAP): $(ROOT)/main.lsf $(GEN_OVMAP) $(MAKEFILE)
	@mkdir -p $(BUILD)
	@$(PYTHON) $(GEN_OVMAP) --ids-out $(OVERLAY_IDS_C) $(ROOT)/main.lsf > $@
	@echo "  OVMAP   $$(wc -l < $@) overlay-owned objects, $$(grep -c .set $(OVERLAY_IDS_C)) SDK_OVERLAY_*_ID symbols"

$(OVERLAY_IDS_C): $(OVERLAY_MAP) ;

# ARM9 only: the flat asm/ directory plus every library's asm/. The ARM7
# lives under sub/ and is a separate list and a separate armrec run below --
# nothing makes a recompiled definition CPU-specific, so one glob would let
# symbols cross processors on alphabetical order.
#
# _secure_IPGE.s is SoulSilver's secure area; this build is the HeartGold
# configuration and linking both would define the same symbols twice.
ASM_SOURCES := $(shell find $(ROOT)/asm $(ROOT)/lib -name '*.s' \
                   ! -name '_secure_IPGE.s' | sort)

# ---------------------------------------------------------------- the ARM7
#
# THREE FILES ARE DROPPED, AND EACH ONE IS AN ADDRESS THIS PROCESS CANNOT
# GIVE THEM, read straight out of sub/ichneumon_sub.lsf:
#
#   WM_sp.s, sub.ext_wram.s   Autoload EXT_WRAM, linked at 0x06000000 --
#                             which is VRAM, banks the ARM9 hands to the ARM7
#                             through VRAMCNT. This port maps nothing there
#                             for the ARM9, and loading an ARM7 blob at
#                             0x06000000 would write over whichever bank is
#                             in the main BG window instead.
#   sub.ext.s                 Autoload MAIN, linked at 0x027E0000 -- which
#                             for the ARM7 is a main RAM mirror and for the
#                             ARM9 is DTCM. One address, two different
#                             memories, and identity mapping can hold one.
ARM7_DROP := WM_sp.s sub.ext_wram.s sub.ext.s
ARM7_ASM_SOURCES := $(filter-out %/WM_sp.s %/sub.ext_wram.s %/sub.ext.s, \
                      $(shell find $(ROOT)/sub -name '*.s' | sort))

# The decompiled ARM7 C. Not in GAME_SRCS and must not be: these files define
# OS_Init, MI_* and friends under the same names the ARM9 SDK uses, and both
# definitions are strong, so one glob would be duplicate-symbol errors rather
# than an override. They get their own object directory and the arm7_
# namespace pass below.
ARM7_SRCS := $(sort $(shell find $(ROOT)/sub/lib/src -name '*.c'))

# Same SDK headers as the ARM9 (this tree keeps one lib/include for both
# processors); only the defines change.
ARM7_CFLAGS := $(ABI) $(OPT) -g -std=gnu99 -fms-extensions -fno-strict-aliasing \
               -fwrapv -include $(ROOT)/pc/include/pc_prelude.h \
               -I$(ROOT)/pc/include -I$(ROOT)/lib/include -I$(ROOT)/tools/armrec \
               -w -DPLATFORM_PC $(GAME_DEFS) -DSDK_ARM7 -DSDK_FINALROM

# Hand-decompiled C. Anything still in assembly comes from the recompiler; as
# a file gets decompiled it moves from one list to the other on its own,
# because recompiled functions are emitted weak and the C overrides them.
#
# src/ is filtered against main.lsf rather than swept: the tree keeps a few
# sources the ROM build does not link (src/text_0205B4EC.c is a byte-for-byte
# older twin of src/dialog_box.c), and what the .lsf does not name, this link
# must not see either -- two strong definitions of one function is an error
# here where the ROM build simply never met the second file. The lib halves
# reach the ROM as whole libraries, so the .lsf has no per-object list for
# them and the sweep stands.
LSF_SRC_STEMS := $(shell sed -n 's/^[[:space:]]*Object[[:space:]]*\(src\/.*\)\.o.*/\1/p' \
                     $(ROOT)/main.lsf | sort -u)
GAME_SRCS := $(sort $(wildcard $(addprefix $(ROOT)/,$(addsuffix .c,$(LSF_SRC_STEMS)))) \
                    $(shell find $(ROOT)/lib/NitroSDK/src -name '*.c') \
                    $(wildcard $(ROOT)/lib/MSL_C/src/*.c) \
                    $(wildcard $(ROOT)/lib/dsprot/src/*.c))

PLATFORM_SRCS := $(wildcard $(ROOT)/pc/src/*.c)

# Decompiled C whose definitions pc/src/ supplies instead, weakened whole-
# object with objcopy so the replacement wins the link. Empty so far; the
# pokediamond port grew this list one hardware seam at a time (PXI, FS, CARD,
# DMA), and this tree keeps most of those seams in assembly, where armrec's
# weak emission already yields to any strong definition.
PC_OVERRIDES :=

# `path/to/file.c:symbol` lists, same mechanisms as pokediamond's port:
# GLOBALIZE makes a static linkable after strip_asm.py removes its only
# caller; WEAKEN lets pc/src/ replace one function of a decompiled file.
PC_GLOBALIZE :=
PC_WEAKEN    :=

# `path/to/file.c:symbol` -- objcopy --localize-symbol, and the list is this
# tree's own addition to the pokediamond mechanisms. The SDK linker links
# each overlay as its own module, so two overlays may both define a global
# named sListMenuTemplate and the console never notices; this build links
# everything at once and does. Each entry is a symbol used only inside its
# own translation unit (checked when added -- localizing a name something
# else imports would turn a duplicate-symbol error into an undefined one).
PC_LOCALIZE  := src/application/pokegear/map/overlay_101_021E9270.c:sListMenuTemplate \
                src/voltorb_flip/voltorb_flip.c:sListMenuTemplate

# Decompiled C whose *statics* have to live at a guest address (a DS engine
# reads them by bus address -- the SPU through SOUNDxSAD, sound DMA). Empty
# until the port reaches sound; pokediamond needed exactly src/sound.c here.
PC_GUEST_BSS :=

# The port window's base and size, read from the one place they are declared.
GUESTWIN_BASE := $(shell sed -n 's/^\#define ARM_PORT_WINDOW_BASE *0x\([0-9A-Fa-f]*\)u.*/0x\1/p' $(ROOT)/tools/armrec/armrec_rt.h)
GUESTWIN_SIZE := $(shell sed -n 's/^\#define ARM_PORT_WINDOW_SIZE *0x\([0-9A-Fa-f]*\)u.*/0x\1/p' $(ROOT)/tools/armrec/armrec_rt.h)
GUESTWIN_LD   := $(BUILD)/guestwin.ld

# nm/grep/objcopy rather than a name list: the set is a property of the tree.
# A decompiled function whose name encodes its guest address has to be
# registered at that address, and a file-local one must be made global to be
# referenced. This tree spells them sub_/ov<N>_ like pokediamond does.
NAMED_SYM_RE := ^(ov[0-9]+_|sub_)[0-9A-Fa-f]{8}$$

OBJCOPY ?= objcopy
NM      ?= nm

STAMP  := $(RECOMP)/.armrec-stamp
STAMP7 := $(RECOMP7)/.armrec-stamp

ARM7_RAW := $(OBJ)/arm7raw
ARM7_NS  := $(OBJ)/arm7

.PHONY: all clean coverage status assets recompile link

.DEFAULT_GOAL := all

# ---------------------------------------------------------------- recompile

# Both directories are emptied first because armrec names a generated file
# after its input and the link globs whatever it finds; a left-over file from
# a previous run would keep being compiled and linked.
#
# DECOMP_STATE is armrec's default and is named here only so that editing it
# regenerates: it decides bit 0 of every stored pointer to a decompiled
# function. It starts empty in this tree; tools/armrec/gen_decomp_thumb.py
# regenerates it from built objects once the port has some.
DECOMP_STATE := $(ROOT)/tools/armrec/decomp_thumb.txt

STKARGS_LIST  := $(BUILD)/armrec-boundary.txt
STKARGS_LIST7 := $(BUILD)/armrec7-boundary.txt
GEN_STKARGS   := $(ROOT)/tools/armrec/gen_stkargs.py

$(STAMP): $(ARMREC) $(DECOMP_STATE) $(ASM_SOURCES) $(OVERLAY_MAP) $(MAKEFILE)
	@rm -rf $(RECOMP) $(OBJ)/recomp
	@mkdir -p $(RECOMP)
	@echo "  ARMREC  $(words $(ASM_SOURCES)) assembly files"
	@$(PYTHON) $(ARMREC) --out $(RECOMP) --report $(BUILD)/armrec-report.txt \
	    --boundary $(STKARGS_LIST) --overlay-map $(OVERLAY_MAP) \
	    $(AS_DEFINES) $(AS_INCLUDES) \
	    $(ASM_SOURCES)
	@touch $@

# The ARM7's own armrec run, into its own directory: armrec emits one
# armrec_init_all() and one flat symbol table per run, so a combined run
# would put both processors' data in one initialiser. --decomp-state is
# /dev/null on purpose -- the table describes ARM9 objects, and the ARM7 SDK
# here is ARM throughout.
$(STAMP7): $(ARMREC) $(ARM7_ASM_SOURCES) $(MAKEFILE)
	@rm -rf $(RECOMP7) $(ARM7_RAW)/recomp $(ARM7_NS)/recomp
	@mkdir -p $(RECOMP7)
	@echo "  ARMREC7 $(words $(ARM7_ASM_SOURCES)) ARM7 assembly files"
	@$(PYTHON) $(ARMREC) --out $(RECOMP7) --report $(BUILD)/armrec7-report.txt \
	    --boundary $(STKARGS_LIST7) --decomp-state /dev/null \
	    $(patsubst -D%,--define %,$(GAME_DEFS)) --define SDK_ARM7 --define SDK_ASM \
	    $(AS_INCLUDES) \
	    $(ARM7_ASM_SOURCES)
	@touch $@

recompile: $(STAMP) $(STAMP7)

coverage:
	@$(PYTHON) $(ARMREC) --scan --report /dev/null \
	    $(AS_DEFINES) $(AS_INCLUDES) $(ASM_SOURCES)

# ---------------------------------------------------------------- assets

# Headers only, so far: 61 assembly files and much of the decompiled C
# include the msgenc-generated message headers, and every lib object wants
# the generated fx_const.h, so armrec's own preprocessor pass needs both to
# exist. The full NARC pipeline (what the port will read at runtime) comes
# later; pc/assets.mk drives the message rules without the ROM build's wine
# toolchain, which parsing the root Makefile would insist on.
# The .naix half runs with -k and its failures are expected for now: a few
# archives' members are assembled script bytecode, which wants the ROM
# toolchain. The C that includes those indexes stays skipped and counted.
assets:
	@$(MAKE) -s -C $(ROOT)/tools/msgenc
	@$(MAKE) -s -C $(ROOT)/tools/jsonproc
	@$(MAKE) -s -C $(ROOT)/tools/gen_fx_consts
	@$(MAKE) -s -C $(ROOT)/tools/nitroarc
	@$(MAKE) -s -C $(ROOT)/tools/nitrogfx \
	  || { echo "  tools/nitrogfx failed to build."; \
	       echo "  It needs libpng and pkg-config: apt install libpng-dev pkg-config,"; \
	       echo "  or brew install libpng pkgconf if you have no root."; exit 1; }
	@$(MAKE) -s -C $(ROOT)/tools/csv2bin
	@$(MAKE) -s -C $(ROOT)/tools/o2narc
	@$(ROOT)/tools/gen_fx_consts/gen_fx_consts $(ROOT)/lib/include/nitro/fx/fx_const.h
	@$(MAKE) -s -C $(ROOT) -f pc/assets.mk headers
	@$(MAKE) -C $(ROOT) -f pc/assets.mk naix -k -j4 >/dev/null 2>&1 || true
	@echo "  ASSETS  message headers, fx_const.h and the buildable .naix are current"

# ---------------------------------------------------------------- objects

# The generated file list is only known after recompilation, so compiling and
# linking happen in a sub-make. `all` is phony and the sub-make always runs;
# it has a proper prerequisite for every object.
all: $(STAMP) $(STAMP7)
	@$(MAKE) -f $(ROOT)/pc/Makefile link

RECOMP_SRCS := $(wildcard $(RECOMP)/*.c)
RECOMP_OBJS := $(patsubst $(RECOMP)/%.c,$(OBJ)/recomp/%.o,$(RECOMP_SRCS))

ARM7_RECOMP_SRCS := $(wildcard $(RECOMP7)/*.c)
ARM7_TRAPS_C     := $(BUILD)/arm7_asm_traps.c
ARM7_STKARGS_C   := $(BUILD)/armrec7_stkargs.c
ARM7_RAW_OBJS    := $(patsubst $(RECOMP7)/%.c,$(ARM7_RAW)/recomp/%.o,$(ARM7_RECOMP_SRCS)) \
                    $(patsubst $(ROOT)/%.c,$(ARM7_RAW)/game/%.o,$(ARM7_SRCS)) \
                    $(ARM7_RAW)/arm7_asm_traps.o \
                    $(ARM7_RAW)/armrec7_stkargs.o
ARM7_OBJS        := $(patsubst $(ARM7_RAW)/%.o,$(ARM7_NS)/%.o,$(ARM7_RAW_OBJS))
ARM7_NS_MAP      := $(BUILD)/arm7-namespace.txt
GAME_OBJS   := $(patsubst $(ROOT)/%.c,$(OBJ)/game/%.o,$(GAME_SRCS))

# One pass over the link's own symbols, after the game objects exist and
# before the link needs them, so a newly decompiled function gets its guest
# address with no bookkeeping anywhere.
GEN_DECOMP    := $(ROOT)/tools/armrec/gen_decomp_syms.py
DECOMP_SYMS_C := $(BUILD)/armrec_decomp_syms.c
DECOMP_SYMS_O := $(OBJ)/game/armrec_decomp_syms.o

PC_SRC_OBJS := $(patsubst $(ROOT)/%.c,$(OBJ)/game/%.o,$(PLATFORM_SRCS))

STKARGS_C   := $(BUILD)/armrec_stkargs.c
STKARGS_O   := $(OBJ)/game/armrec_stkargs.o
OVERLAY_IDS_O := $(OBJ)/game/overlay_ids.o
PLAT_OBJS   := $(PC_SRC_OBJS) $(OBJ)/game/armrec_rt.o $(DECOMP_SYMS_O) \
               $(STKARGS_O) $(OVERLAY_IDS_O)

DECOMP_SYM_INPUTS := $(GAME_OBJS) $(PC_SRC_OBJS) $(OBJ)/game/armrec_rt.o

# -MMD -MP writes one .d per object; -MP because the game rule compiles a
# *generated* source (strip_asm.py's output), so a dependency file can name a
# path that no longer exists, and without the phony targets -MP emits that is
# a hard error instead of a rebuild.
DEPFLAGS = -MMD -MP -MF $@.d -MT $@

$(OBJ)/recomp/%.o: $(RECOMP)/%.c $(MAKEFILE)
	@mkdir -p $(dir $@)
	@$(CC) $(RECOMP_CFLAGS) $(DEPFLAGS) -c -o $@ $<

# Some sources mix ordinary C with CodeWarrior `asm` functions GCC cannot
# parse. strip_asm.py removes just the asm definitions so the rest compiles
# (armrec's weak twin of each stripped function links instead); files it
# refuses fall through to the original. On the failure path unstatic.py gets
# a turn (mwcc accepts a `static` definition against an unqualified header
# declaration; GCC does not), and anything still failing is recorded loudly
# as skipped -- armrec's translation of the whole file carries the build
# until the C compiles.
#
# Guest C reaches recompiled code through two mechanisms a header cannot
# supply -- the indirect-call thunk (a guest address is not a host address;
# icall_thunk.py routes every indirect call through armrec_icall) and the
# stack-argument push (arguments past the fourth go on the emulated stack
# where a recompiled callee reads them). Both are applied by *path*: src/,
# lib/ and sub/ are the guest half; pc/src/ is host code and gets neither.
KEEPSTATIC = $(if $(filter $*.c:%,$(PC_GLOBALIZE)),-fkeep-static-functions)
GLOBALIZE  = $(patsubst $*.c:%,%,$(filter $*.c:%,$(PC_GLOBALIZE)))
WEAKENSYM  = $(patsubst $*.c:%,%,$(filter $*.c:%,$(PC_WEAKEN)))
LOCALIZE   = $(patsubst $*.c:%,%,$(filter $*.c:%,$(PC_LOCALIZE)))

$(OBJ)/game/%.o: $(ROOT)/%.c $(MAKEFILE) $(ROOT)/tools/armrec/icall_thunk.py \
                 $(STKARGS_LIST) $(STKARGS_LIST7)
	@mkdir -p $(dir $@)
	@case "$*" in sub/*) STKL=$(STKARGS_LIST7);; *) STKL=$(STKARGS_LIST);; esac; \
	 cc_guest() { $(PYTHON) $(ROOT)/tools/armrec/icall_thunk.py \
	                  --cc "$(CC)" --stkargs "$$STKL" --stkargs-out $@.stk \
	                  -- "$$@"; }; \
	 cc_host() { rm -f $@.stk; $(CC) "$$@"; }; \
	 case "$*" in src/*|lib/*|sub/*) CCX=cc_guest;; *) CCX=cc_host;; esac; \
	 if $(PYTHON) $(ROOT)/tools/armrec/strip_asm.py $< $@.stripped.c 2>/dev/null; \
	 then src=$@.stripped.c; else src=$<; fi; \
	 if $$CCX $(CFLAGS) $(DEPFLAGS) $(KEEPSTATIC) -c -o $@ $$src 2>/dev/null; then rm -f $@.skipped; \
	 elif $(PYTHON) $(ROOT)/tools/armrec/unstatic.py --cc "$(CC) $(CFLAGS)" \
	        $$src $@.unstatic.c 2>/dev/null \
	      && $$CCX $(CFLAGS) $(DEPFLAGS) $(KEEPSTATIC) -c -o $@ $@.unstatic.c 2>/dev/null; then rm -f $@.skipped; \
	 else \
	   echo "  SKIP    $< (armrec's weak twin links instead)"; \
	   : > $@.skipped; rm -f $@; fi; \
	 if [ -f $@ ]; then \
	   g=`$(NM) --defined-only $@ 2>/dev/null | awk '$$2 == "t" {print $$3}' \
	        | grep -E '$(NAMED_SYM_RE)' | sed 's/^/--globalize-symbol=/'`; \
	   if [ -n "$$g" ]; then $(OBJCOPY) $$g $@; fi; \
	 fi; \
	 for s in $(GLOBALIZE); do \
	   if [ -f $@ ]; then \
	     echo "  GLOBAL  $*.c:$$s (pc/src/ calls it; PC_GLOBALIZE)"; \
	     $(OBJCOPY) --globalize-symbol=$$s $@; \
	   fi; \
	 done; \
	 for s in $(WEAKENSYM); do \
	   if [ -f $@ ]; then \
	     echo "  WEAKEN  $*.c:$$s (pc/src/ supplies it; PC_WEAKEN)"; \
	     $(OBJCOPY) --weaken-symbol=$$s $@; \
	   fi; \
	 done; \
	 for s in $(LOCALIZE); do \
	   if [ -f $@ ]; then \
	     echo "  LOCAL   $*.c:$$s (another overlay owns the name too; PC_LOCALIZE)"; \
	     $(OBJCOPY) --localize-symbol=$$s $@; \
	   fi; \
	 done; \
	 case " $(PC_OVERRIDES) " in *" $*.c "*) \
	   if [ -f $@ ]; then \
	     echo "  WEAKEN  $*.c (pc/src/ supplies these; PC_OVERRIDES)"; \
	     $(OBJCOPY) --weaken $@; \
	   fi;; \
	 esac

$(OBJ)/game/armrec_rt.o: $(ROOT)/tools/armrec/armrec_rt.c $(MAKEFILE)
	@mkdir -p $(dir $@)
	@$(CC) $(RECOMP_CFLAGS) $(DEPFLAGS) -c -o $@ $<

$(OVERLAY_IDS_O): $(OVERLAY_IDS_C) $(MAKEFILE)
	@mkdir -p $(dir $@)
	@$(CC) $(RECOMP_CFLAGS) -c -o $@ $<

# ---------------------------------------------------------------- ARM7 rules
#
# THE PER-CPU NAMESPACE: every symbol the ARM7 half defines or references
# becomes arm7_NAME, except what both processors genuinely share -- the
# armrec runtime, and this build's libc. Renaming what it *references and
# does not define* is what makes a mistake loud: an ARM7 call into a body
# strip_asm.py removed has to be defined by name as arm7_*, rather than
# silently binding to the ARM9's definition.
$(ARM7_RAW)/recomp/%.o: $(RECOMP7)/%.c $(MAKEFILE)
	@mkdir -p $(dir $@)
	@$(CC) $(RECOMP_CFLAGS) $(DEPFLAGS) -c -o $@ $<

# No skip path: an ARM7 file that will not compile is a hole in a CPU nothing
# else covers, so it stops the build rather than printing a line. unstatic.py
# gets the same failure-path turn as in the ARM9 rule -- this SDK declares
# several spin-lock functions `static` against unqualified header
# declarations, which mwcc accepts and GCC refuses.
$(ARM7_RAW)/game/%.o: $(ROOT)/%.c $(MAKEFILE) $(ROOT)/tools/armrec/icall_thunk.py \
                      $(STKARGS_LIST7)
	@mkdir -p $(dir $@)
	@if $(PYTHON) $(ROOT)/tools/armrec/strip_asm.py $< $@.stripped.c 2>/dev/null; \
	 then src=$@.stripped.c; else src=$<; fi; \
	 cc7() { $(PYTHON) $(ROOT)/tools/armrec/icall_thunk.py --cc "$(CC)" \
	     --stkargs $(STKARGS_LIST7) --stkargs-out $@.stk -- \
	     $(ARM7_CFLAGS) $(DEPFLAGS) -c -o $@ "$$@"; }; \
	 cc7 $$src 2>$@.err \
	 || { $(PYTHON) $(ROOT)/tools/armrec/unstatic.py --cc "$(CC) $(ARM7_CFLAGS)" \
	        $$src $@.unstatic.c 2>/dev/null && cc7 $@.unstatic.c; } \
	 || { cat $@.err; \
	      $(PYTHON) $(ROOT)/tools/armrec/unstatic.py --cc "$(CC) $(ARM7_CFLAGS)" \
	        $$src $@.unstatic.c && cc7 $@.unstatic.c; }

# pc/src/pc_arm7_asm.o is a *prerequisite*: the generator asks nm which
# arm7_* names it already defines and traps only what is left. The compiled
# ARM7 game objects are in the --have set too, and that is this tree's
# addition: OS_SpinWait is a CodeWarrior `asm` body in one sub/ file and a
# plain C function in another, so "stripped somewhere" does not imply
# "defined nowhere" here the way it did for pokediamond.
ARM7_IMPL_OBJ := $(OBJ)/game/pc/src/pc_arm7_asm.o
ARM7_GAME_OBJS := $(patsubst $(ROOT)/%.c,$(ARM7_RAW)/game/%.o,$(ARM7_SRCS))

$(ARM7_TRAPS_C): $(ARM7_SRCS) $(ARM7_IMPL_OBJ) $(ARM7_GAME_OBJS) \
                 $(ROOT)/tools/armrec/gen_arm7_traps.py \
                 $(ROOT)/tools/armrec/strip_asm.py $(MAKEFILE)
	@mkdir -p $(dir $@)
	@echo "  ARM7TRP $$($(PYTHON) $(ROOT)/tools/armrec/gen_arm7_traps.py \
	    --nm "$(NM)" --have $(ARM7_IMPL_OBJ) \
	    $(addprefix --have ,$(ARM7_GAME_OBJS)) \
	    --out $@ $(ARM7_SRCS)) ARM7 asm bodies still without an implementation, as traps"

$(ARM7_RAW)/arm7_asm_traps.o: $(ARM7_TRAPS_C) $(MAKEFILE)
	@mkdir -p $(dir $@)
	@$(CC) $(ARM7_CFLAGS) $(DEPFLAGS) -c -o $@ $<

# The exclusion set is derived from objects rather than listed: what
# armrec_rt.o defines (minus what an ARM7 object defines strongly, so each
# processor keeps its own armrec_init_all), plus what the ARM9 half
# references and does not define -- this build's own definition of libc.
$(ARM7_NS_MAP): $(ARM7_RAW_OBJS) $(RECOMP_OBJS) $(GAME_OBJS) $(PLAT_OBJS) $(MAKEFILE)
	@mkdir -p $(dir $@)
	@$(NM) --defined-only $(ARM7_RAW_OBJS) 2>/dev/null \
	  | awk '$$2 ~ /[TDBRAG]/ {print $$3}' | sort -u > $@.strong7
	@$(NM) --defined-only $(OBJ)/game/armrec_rt.o 2>/dev/null \
	  | awk 'NF >= 3 {print $$3}' | sort -u | comm -23 - $@.strong7 > $@.rt
	@$(NM) --defined-only $(OBJ)/recomp/*.o $$(find $(OBJ)/game -name '*.o') \
	    2>/dev/null | awk '$$2 ~ /[ATDBRWVG]/ {print $$3}' | sort -u > $@.a9def
	@$(NM) -u $(OBJ)/recomp/*.o $$(find $(OBJ)/game -name '*.o') 2>/dev/null \
	  | awk 'NF >= 2 {print $$2}' | sort -u | comm -13 $@.a9def - > $@.libc
	@sort -u $@.rt $@.libc > $@.keep
	@grep -rh --include='*.s' -E '^[[:space:]]*\.(global|extern|public)[[:space:]]' \
	    $(ROOT)/sub 2>/dev/null | awk '{print $$2}' | sort -u > $@.own
	@{ $(NM) --defined-only $(ARM7_RAW_OBJS) 2>/dev/null \
	     | awk '$$2 ~ /[ATDBRWVG]/ {print $$3}'; \
	   $(NM) -u $(ARM7_RAW_OBJS) 2>/dev/null | awk 'NF >= 2 {print $$2}'; } \
	  | sort -u \
	  | awk 'NR == FNR { own[$$0] = 1; next } \
	         /^_GLOBAL/ { next } \
	         /^__/ && !($$0 in own) { next } \
	         { print }' $@.own - \
	  | comm -23 - $@.keep \
	  | awk '{print $$1 " arm7_" $$1}' > $@
	@echo "  ARM7NS  $$(wc -l < $@) symbols moved into the arm7_ namespace"

$(ARM7_NS)/%.o: $(ARM7_RAW)/%.o $(ARM7_NS_MAP)
	@mkdir -p $(dir $@)
	@$(OBJCOPY) --redefine-syms=$(ARM7_NS_MAP) $< $@

-include $(shell find $(OBJ) -name '*.o.d' 2>/dev/null)

$(DECOMP_SYMS_C): $(DECOMP_SYM_INPUTS) $(GEN_DECOMP) $(OVERLAY_MAP) $(MAKEFILE)
	@mkdir -p $(dir $@)
	@$(PYTHON) $(GEN_DECOMP) --nm "$(NM)" --overlay-map $(OVERLAY_MAP) \
	    --out $@ $(DECOMP_SYM_INPUTS)
	@echo "  DECOMP  $$(grep -c '^    { 0x' $@) guest addresses recovered from decompiled names"

$(DECOMP_SYMS_O): $(DECOMP_SYMS_C) $(MAKEFILE)
	@mkdir -p $(dir $@)
	@$(CC) $(RECOMP_CFLAGS) -c -o $@ $<

$(STKARGS_LIST): $(STAMP) ;
$(STKARGS_LIST7): $(STAMP7) ;

$(STKARGS_C): $(GAME_OBJS) $(GEN_STKARGS) $(MAKEFILE)
	@mkdir -p $(dir $@)
	@echo "  STKARGS $$($(PYTHON) $(GEN_STKARGS) --out $@ \
	    $(patsubst %.o,%.o.stk,$(GAME_OBJS))) recompiled functions decompiled C calls with stack arguments"

$(STKARGS_O): $(STKARGS_C) $(MAKEFILE)
	@mkdir -p $(dir $@)
	@$(CC) $(RECOMP_CFLAGS) $(DEPFLAGS) -c -o $@ $<

$(ARM7_STKARGS_C): $(patsubst $(ROOT)/%.c,$(ARM7_RAW)/game/%.o,$(ARM7_SRCS)) \
                   $(GEN_STKARGS) $(MAKEFILE)
	@mkdir -p $(dir $@)
	@echo "  STKARG7 $$($(PYTHON) $(GEN_STKARGS) --out $@ \
	    $(patsubst $(ROOT)/%.c,$(ARM7_RAW)/game/%.o.stk,$(ARM7_SRCS))) ARM7 ones"

$(ARM7_RAW)/armrec7_stkargs.o: $(ARM7_STKARGS_C) $(MAKEFILE)
	@mkdir -p $(dir $@)
	@$(CC) $(RECOMP_CFLAGS) $(DEPFLAGS) -c -o $@ $<

# The port window's contents, as a linker fragment. Empty PC_GUEST_BSS still
# produces a valid (empty) section at the declared base, so the region and
# the fragment cannot disagree.
$(GUESTWIN_LD): $(MAKEFILE) $(ROOT)/tools/armrec/armrec_rt.h
	@mkdir -p $(dir $@)
	@{ echo "/* generated by pc/Makefile from PC_GUEST_BSS -- do not edit */"; \
	   echo "SECTIONS"; echo "{"; \
	   echo "  .guestwin $(GUESTWIN_BASE) (NOLOAD) :"; echo "  {"; \
	   for f in $(PC_GUEST_BSS); do \
	     echo "    */$${f%.c}.o(.bss .bss.*)"; \
	   done; \
	   echo "    . = ALIGN(32);"; \
	   echo "    __pc_guest_window_free = .;"; \
	   echo "    . = $(GUESTWIN_SIZE);"; \
	   echo "  }"; echo "}"; echo "INSERT AFTER .bss;"; } > $@

link: $(RECOMP_OBJS) $(GAME_OBJS) $(PLAT_OBJS) $(ARM7_OBJS) $(GUESTWIN_LD)
	@echo "  LD      $(TARGET)"
	@$(CC) $(LDFLAGS) -Wl,-T,$(GUESTWIN_LD) -o $(TARGET) \
	    $(wildcard $(OBJ)/recomp/*.o) \
	    $(shell find $(OBJ)/game -name '*.o' 2>/dev/null) \
	    $(shell find $(ARM7_NS) -name '*.o' 2>/dev/null) $(LDLIBS)

# ld stops printing after a handful of undefined symbols, so counting its
# output undercounts badly. Ask nm for the real set: everything referenced by
# some object and defined by none. A name this tree's own assembly declares
# with .global/.extern/.public is the project's, whatever it is spelled;
# anything else starting with __ is the toolchain's.
status:
	@mkdir -p $(BUILD)
	@rm -f $(BUILD)/link-failed
	@$(MAKE) -s -f $(ROOT)/pc/Makefile all 2>$(BUILD)/link.log \
	  || touch $(BUILD)/link-failed
	@nm --defined-only $(OBJ)/recomp/*.o $$(find $(OBJ)/game $(ARM7_NS) -name '*.o') 2>/dev/null \
	  | awk '$$2 ~ /[ATDBRWVG]/ {print $$3}' | sort -u > $(BUILD)/defined.txt
	@nm -u $(OBJ)/recomp/*.o $$(find $(OBJ)/game $(ARM7_NS) -name '*.o') 2>/dev/null \
	  | awk 'NF >= 2 {print $$2}' | sort -u > $(BUILD)/referenced.txt
	@grep -rh --include='*.s' -E '^[[:space:]]*\.(global|extern|public)[[:space:]]' \
	    $(ROOT)/asm $(ROOT)/lib $(ROOT)/sub $(ROOT)/asm/include \
	    $(ROOT)/lib/*/asm/include 2>/dev/null \
	  | awk '{print $$2; print "arm7_" $$2}' | sort -u > $(BUILD)/ownnames.txt
	@comm -13 $(BUILD)/defined.txt $(BUILD)/referenced.txt \
	  | awk 'NR == FNR { own[$$0] = 1; next } \
	         /^_GLOBAL/ { next } \
	         /^__/ && !($$0 in own) { next } \
	         { print }' $(BUILD)/ownnames.txt - > $(BUILD)/unresolved.txt || true
	@echo "unresolved symbols: $$(wc -l < $(BUILD)/unresolved.txt)"
	@echo "C files that did not compile: $$(find $(OBJ)/game -name '*.skipped' | wc -l)"
	@if [ -f $(TARGET) ] && [ ! -f $(BUILD)/link-failed ]; then \
	   echo "link: ok ($(TARGET))"; \
	 else \
	   echo "link: *** FAILED -- there is no binary. $(BUILD)/link.log ***"; \
	   grep -m3 -E 'multiple definition|undefined reference|Error [0-9]' \
	     $(BUILD)/link.log 2>/dev/null | sed 's/^/  /' || true; \
	 fi
	@echo "  full list: $(BUILD)/unresolved.txt, $(BUILD)/link.log"

clean:
	rm -rf $(BUILD)
