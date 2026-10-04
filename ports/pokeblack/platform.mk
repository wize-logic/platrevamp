
WSLENV ?= no
ifeq ($(WSLENV),no)
  NOWINE = 0
else
  # As of build 17063, WSLENV is defined in both WSL1 and WSL2 so use the kernel release to detect between the two
  UNAME_R := $(shell uname -r)
  ifeq ($(findstring WSL2,$(UNAME_R)),)
    NOWINE = 1
  else
    NOWINE = 0
  endif
endif

ifeq ($(OS),Windows_NT)
  EXE := .exe
  WINE :=
  GREP := grep -P
  SED := sed -r
  SHA1SUM := sha1sum
  MKTEMP := mktemp
else
  EXE :=
  WINE := wine
  UNAME_S := $(shell uname -s)
  ifeq ($(UNAME_S),Darwin)
    GREP := grep -E
    SED := gsed -r
    SHA1SUM := shasum
    MKTEMP := gmktemp
  else
    GREP := grep -P
    SED := sed -r
    SHA1SUM := sha1sum
    MKTEMP := mktemp
  endif
endif

ifeq ($(NOWINE),1)
  WINE :=
  WINPATH := wslpath
else
  WINPATH := winepath
endif

# tools/mwccarm may hold metroskrew shims instead of plain Windows exes. Those
# run the compilers natively, so there is no wine to call, no Windows path to
# translate, no license server to point at and no assembler for the patcher to
# patch. tools/setup_toolchain.sh installs them.
ifneq ($(wildcard $(TOOLSDIR)/metroskrew/bin/mwccarm),)
  NATIVE_MW := 1
  WINE :=
  WINPATH :=
endif
