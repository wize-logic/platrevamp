# The client on Windows

Four programs cross-build to PE from this tree, with the same sources the
Linux build uses:

| program | what it is |
|---|---|
| `platrevamp-client.exe` | the netcode on its own — the headless CLI and the archive the game links |
| `platrevamp-view.exe` | the window the game draws into |
| `platrevamp-launch.exe` | the front door |
| `fused/pokeplatinum.exe` | the game: the engine's own Windows build with this client stacked into it |

```bash
make -C mmo -f Makefile.win winlibs     # SDL2, raylib, freetype — once
make -C mmo -f Makefile.win programs    # the three above
make -C mmo -f Makefile.win fused       # the game (needs the engine checkout)
make -C mmo -f Makefile.win package     # all four as one zip -- see below
```

And to run what you just built, from this WSL shell:

```bash
./play-windows.sh                       # build check, stage, and Play
./play-windows.sh --menu                # the front door instead
./play-windows.sh --plan                # the two command lines, then stop
```

It exists because three things have to be right at once and each fails
silently: from Windows `127.0.0.1` is the *Windows* machine, so the client has
to dial the address WSL is reachable on; a Windows process reading this repo
reads it over `\\wsl.localhost`, where one cartridge read costs 20-57 ms
against 0.08 ms from NTFS, so the exes and the ROM are staged on the Windows
TEMP; and the front door reads `%APPDATA%\platrevamp`, so nothing configured on
this side reaches it unless `APPDATA` is pointed somewhere this side wrote.
The script's own header is the long version.

`mmo/Makefile.win` is `mmo/Makefile` retargeted at `i686-w64-mingw32`: one
pipeline, two toolchains. Everything in the ELF makefile is `?=`, so this
file sets what genuinely differs and inherits the rest. pokediamond wrote its
Windows makefile as a copy and pays for every pipeline fix twice; the engine's
`pc/Makefile.win` learned that lesson, and this is the same arrangement one
level up.

## Why

A Windows exe draws through Windows and never meets WSLg, whose compositor
can degrade to copy mode and present a Linux window as black — the engine
measured that on 2026-08-11 and it is why every one of diamond's play
sessions uses its `.exe`.

## The ABI is not tuning

`-mno-ms-bitfields -mno-align-double` are load-bearing. Without them mingw
gives bitfield, `long long` and `double` structs a private layout, and every
guest struct offset silently diverges from the DS's — diamond measured saves
written without these flags as unreadable anywhere else. `make -f Makefile.win
abicheck` reads both back out of the engine's own Windows flags, the same way
the ELF build checks `-m32 -fno-pie`.

Everything here is 32-bit, **including the window**. On Linux the window is a
64-bit program because the host's SDL2 is a 64-bit ELF that a `-m32` process
can neither link nor `dlopen`; that split is the reason the two halves meet in
a shared page at all. One toolchain builds everything here, so nothing forces
the split — the page stays anyway, because the page is the design and it is
all `uint32_t` either way.

## One seam, not an `#ifdef` per caller

Three mechanisms differ between the hosts, and each is written once:

* **`include/platform.h` + `src/platform.c`** — shared pages, child
  processes, and the handful of directories a program has to be told about.
  Four programs map the frame channel and each used to carry its own pair of
  `#ifdef`s around the same eight calls.
* **`include/sockets.h` + `src/sockets.c`** — the socket layer. Only `net.c`
  and `handoff.c` include it, and nothing the game half compiles does: on
  Windows it pulls in `winsock2.h`, and the engine's DS wifi sources have
  their own `SOCKET` that collides with it. That is the quarantine the port
  draws with `PC_HIDE_WIN32`, kept by keeping this header out of `net.h`.
* **the makefiles** above.

`platform.h` declares nothing platform-specific on purpose. The game half of
this client compiles as engine code, and the engine's Windows build hides
`_WIN32` from every DS translation unit (`pc_prelude.h`), so a header that
branched on it would compile its POSIX half into the Windows game. The choice
is made once, inside `src/platform.c`, which is ours and sees the real macro.

What each host actually does:

| | Linux | Windows |
|---|---|---|
| shared page | `shm_open` + `mmap`, named in `/dev/shm` | a `Local\` section, `CreateFileMapping` + `MapViewOfFile` |
| page lifetime | `shm_unlink` | the name goes with the last handle, so a publisher keeps one open |
| page size check | `fstat` — exact | `VirtualQuery` — page-granular |
| "the session ended" | `st_nlink == 0` | the name no longer resolves |
| start a child | `fork` + `setenv` + `execv` | `CreateProcess` with a composed environment block |
| stop a child | `SIGTERM` | `TerminateProcess`, plus a job object so a killed launcher takes both halves with it |
| sockets | glibc's, reached through `dlopen` to dodge the DS stack's weak symbols | winsock directly — i386 PE decorates a stdcall import (`_socket@12`), so the two never collide |
| settings | `$XDG_CONFIG_HOME/platrevamp` | `%APPDATA%\platrevamp` |
| the logs folder | `logs/` beside the install | `logs\` beside the install |
| where that falls back to | `~/.config/platrevamp/logs`, then `$TMPDIR` | `%APPDATA%\platrevamp\logs`, then `%TEMP%` |
| a crash | `sigaction` on an alternate stack | `SetUnhandledExceptionFilter` |
| the UI face | DejaVu where a distribution ships it | the system face (`segoeui.ttf`, then `arial.ttf`) |

## The three libraries

No distribution puts SDL2, raylib or freetype on a mingw prefix, so the build
brings its own. `tools/win_deps.sh` fetches the two that publish a mingw
binary (SDL2 2.32.10, raylib 6.0 — the same version the Linux launcher links)
and cross-builds the one that does not (freetype 2.13.3, every optional
dependency off). Everything lands in `build/win/deps`, inside the gitignored
build directory: no third-party bytes are ever committed. Delete
`build/win/deps/.ok` to make it look again.

`SDL2.dll` is copied beside `platrevamp-view.exe`, because it is the one library
a `-static` exe cannot absorb and the one thing a Windows machine does not
already have. Everything else is linked in.

## What is checked, and what is not

`tests/windows_test.sh` is in `make test`. It holds the ABI flags to the
engine's own, holds the seam rule (no source outside the two seam files
decides what host it is on), and — where the cross toolchain is installed —
links `platrevamp-client.exe` for real.

Past the link there is nothing a Linux machine can say: it cannot run a PE
binary, so `mmo/ci.sh windows` gates on the link and says so plainly. A
Windows session is a person's job, and its result belongs in the playtest
log.

## The console's addresses, and a host that takes them

The engine identity-maps the console: ITCM at `0x01FF8000`, main RAM at
`0x02000000`, and nine more fixed addresses after them. Those are not a
preference the loader can talk it out of, and on Windows they are contested.
The first Windows play session found the game exiting before its first frame
with

```
pokeplatinum-pc: guest memory init failed:
VirtualAlloc failed for ITCM at 0x01FF8000 (size 0x8000), error 487
```

That machine maps three nameless pagefile-backed sections — 1.5 MB, 2 MB and
21 MB, the same sizes every run and a different base every run — into **every
32-bit process on the host**, and the 21 MB one lands across ITCM, main RAM
and shared work. A 190 KB program that does nothing loses exactly the same
three regions, which is how the binary was ruled out; `tools/win_guest_probe.c`
is that program, kept because the question recurs on any new host.

Nothing inside the process can win the race. Not a constructor, not the PE
entry point, which was tried and measured: the sections are there *before* the
entry point, because the process does not exist yet when they are made. Linux
never has the problem at all — `mmap` places from the top of the address space
down, and the range stays empty.

So the parent takes them. `mmo_proc_spawn_guest()` starts the game
**suspended** — image and ntdll mapped, nothing loaded, nothing injected —
reserves all eleven regions in the child with `VirtualAllocEx`, and only then
resumes it. Whatever the host injects is placed elsewhere, because the address
it wanted is taken. The child releases them on the line before the engine
claims them (`mmo_plat_guest_release()`, from the boot constructor at priority
101), so they are never free in between.

**Eleven, not nine.** Two of them are not in armrec's fixed table and are just
as fixed, and each was left out once and failed in turn:

| | where it is claimed |
|---|---|
| the nine of `regions[]`, ITCM through the port window | `armrec_mem_init()` |
| VRAM, `0x06000000`–`0x07000000` | `armrec_vram_init()`, one step later |
| the GBA slot, `0x08000000` + 0x2010000 | `pc_main.c`, because `CTRDG_Init` probes it at boot |

`tests/windows_test.sh` holds `src/platform.c`'s table to all three sources,
because that file may not include an engine header — that rule is what lets
`<windows.h>` live in it. VRAM is spelled as a range rather than a size there,
which is how it slipped through the first time.

When a region is lost anyway the boot prints the map: every reservation in the
guest's range with its allocation base, kind, and backing file where the host
will name one. That is what identified the offender as a section rather than a
DLL or a thread stack, and it is worth reaching for first on a new machine.

## The zip

```bash
make -C mmo -f Makefile.win package    # after programs + fused
make -C mmo dist                       # or: both hosts, built, zipped, checked
```

`package.sh` builds both hosts' releases; `Makefile.win` sets
`PACKAGE_HOST := windows` and that is the whole of the difference at this
level. What comes out is `build/win/dist/platrevamp-<version>-windows-x86.zip`,
about 37 MB, holding one folder a person unzips anywhere they can write:

```
platrevamp-<version>/
  PlatRevamp.cmd          double-click this
  bin/                 the three programs, and SDL2.dll beside the window
  res/launcher/        the two pictures the launcher draws
  rom/                 EMPTY -- the player's three cartridge images go here
  mods/                EMPTY -- content packages go here
  revision.txt         the install revision, which the launcher reads
```

Eight files, and every one of them is a program or something a program in the
folder opens: no README, no manifest, no credits, no licence text, no headless
client. The hashes are the `.sha256` beside the zip, not a file inside it.
What a player has to supply, and what the folder is licensed under, is
`PACKAGE.md`'s and this page's.

Nothing needs installing on the far machine: the exes are `-static` and the
UCRT they call is Windows'. The costs are that nothing is code-signed, so the
first run is a SmartScreen prompt (**More info → Run anyway**), and that
Defender scans a 90 MB exe once. The player meets both before they meet the
game, so whoever hands the zip over says so with it.

`PACKAGE.md` is the allowlist and it governs both artifacts: the host decides
the `.exe` suffix, the DLL, the front door and the archive format, and decides
nothing about whose bytes may be in the folder. `tests/package_test.sh` holds
the exact file list for each, from stubs, so no toolchain is needed to check a
layout. Building the zip for real still wants `programs` and `fused`, and
whether the thing inside it runs is a person on a Windows machine — the
playtest log, as ever.
