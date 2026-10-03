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

And to run what you just built, from this WSL shell (see
[Driving it from WSL](#driving-it-from-wsl) below):

```bash
mmo/windows/dev.sh setup                # once: gdb, gdbserver, PresentMon
mmo/windows/dev.sh push                 # stage the program on NTFS
mmo/windows/dev.sh run                  # the front door, in a window
```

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

All three are linked into the one program a release ships (`PlatRevamp.exe`,
below): SDL2 from its static `libSDL2.a`, so no `SDL2.dll` travels beside it
and nothing has to be installed. The working tree's own `platrevamp-view.exe`
still takes `SDL2.dll`, copied beside it, as it always did.

## What is checked, and what is not

`tests/windows_test.sh` is in `make test`. It holds the ABI flags to the
engine's own, holds the seam rule (no source outside the two seam files
decides what host it is on), and — where the cross toolchain is installed —
links `platrevamp-client.exe` for real.

Past the link there is nothing a Linux machine can say: it cannot run a PE
binary, so `mmo/ci.sh windows` gates on the link and says so plainly. A WSL
host can run one -- that is what `windows/dev.sh` is for -- but the suite does
not, because most machines that run it have no Windows side. Whether the game
plays right is a person's job, and its result belongs in the playtest log.

## Driving it from WSL

`mmo/windows/dev.sh` is to the Windows build what `adb` is to the handheld:
push, run, log, ps, stop, shot, plus a debugger and the two Windows profilers.
WSL interop is the transport -- any `.exe` starts from bash -- and the script
exists for the traps between the two sides:

- **It runs from NTFS.** Over `\\wsl.localhost` one cartridge read costs
  20-57 ms against 0.08 ms native, and the 120 MB exe is paged in over the same
  share, so a timing taken from the repo is a timing of 9P. `push` puts the
  package's layout under `%USERPROFILE%\platrevamp-dev\platrevamp` (`package.sh`
  builds it and refuses a stale binary; `push` only copies) and stages the
  cartridges this side plays into its `rom/`.
- **Its output stays on NTFS.** Each run has a folder under `runs\`, its logs go
  there (`PLATREVAMP_LOGS`), and `log` reads the files. Piping a Windows program's
  stdout back across interop puts a cross-VM write under every `printf`.
- **Only the logs are inherited.** `Start-Process` with its output redirected
  hands the program every inheritable handle PowerShell holds, interop's pipe
  among them, and the caller then waits for the program to exit. `start.ps1`
  passes the two log files alone (`PROC_THREAD_ATTRIBUTE_HANDLE_LIST`).
- **No environment crosses**, so `run KEY=VALUE` sets each pair inside the
  PowerShell that starts the program. The stage has its own `APPDATA`, seeded
  once from yours, so a run never writes your config (`--own-config` when the
  measurement must be of your real setup).
- **A measurement carries its environment.** Every run folder holds `env.txt`:
  tree, exe hash, Windows build, CPU, GPU and driver, power plan, whether VBS
  is on, the active AV, and the load on the WSL VM. `bench` refuses to start
  while WSL is busy, because a parallel build here starves the game's CPU
  rasterizer there.
- **Somebody else's game is not ours to drive.** `run` refuses while an PlatRevamp
  is running outside the stage (`--force` overrides), and nothing in the script
  sends a key or a click. `present`, `trace`, `stack` and `dump` take any
  PlatRevamp pid, the owner's own copy included: capturing a session someone is
  playing is the point of them.

| verb | what it does |
|---|---|
| `stack [PID]` | every thread's backtrace. gdbserver attaches on Windows; gdb runs here and reaches it through a stdio relay, so no port is opened to the network. The game stops for the two or three seconds this takes. |
| `gdb [PID]` | the same session, interactive |
| `dump [PID]` | a full minidump through `cdb -pv` (non-invasive) |
| `present [SECS] [PID]` | PresentMon: what actually reached the screen, frame by frame, summarized into percentiles and hitches |
| `trace start` / `stop` / `hot` | `wpr` in memory mode (a ring: start, let it happen, stop), then `hot` resolves the CPU samples for one pid and lists each thread's longest waits with the reason Windows gave |
| `bench` | a timed `run` with `env.txt`, optionally under `--present` and `--trace` |

The symbols are DWARF, which gdb reads and no Windows tool does: the image
base is fixed (no ASLR), so a sampled address is a link address, and `hot`
resolves the program's own frames with `addr2line`. `cdb` is used only for the
minidump. `present` and `trace` need an administrator: from a terminal started
as administrator they simply run (WSL and what it starts inherit the elevation);
otherwise each is a UAC prompt, through Windows' own `sudo` when it is on.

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
make -C mmo -f Makefile.win package    # after fused
make -C mmo dist                       # or: both hosts, built, zipped, checked
```

`package.sh` builds both hosts' releases; `Makefile.win` sets
`PACKAGE_HOST := windows` and that is the whole of the difference at this
level. What comes out is `build/win/dist/platrevamp-<version>-windows-x86.zip`,
holding one folder a person unzips anywhere they can write:

```
platrevamp/
  PlatRevamp.exe          double-click this -- the one program
  res/launcher/        the two pictures the front door draws
  rom/                 EMPTY -- the player's three cartridge images go here
  mods/                EMPTY -- content packages go here
  revision.txt         the install revision, which the front door reads
```

ONE PROGRAM, ONE PROCESS. `PlatRevamp.exe` is the fused game with the front door
and the window linked into it (`include/inproc.h`): it opens as the front
door, and Play runs the game and the window on threads of the same process --
no second program, no child process, no `.cmd` or shortcut in front of it.
The console's fixed addresses, which the launcher used to reserve inside a
suspended child, are part of the program's own image instead: the link bases
it at `0x01FF0000` and puts an uninitialised section over ITCM through the GBA
slot (`launcher/onebin.c`, `tools/onebin_lds.py`), and the loader maps an image
before anything else in the process can take those addresses.

Four files, and every one of them is the program or something it opens: no README, no manifest, no credits, no licence text, no headless
client. The hashes are the `.sha256` beside the zip, not a file inside it.
What a player has to supply, and what the folder is licensed under, is
`PACKAGE.md`'s and this page's.

Nothing needs installing on the far machine: the exes are `-static` and the
UCRT they call is Windows'. The costs are that nothing is code-signed, so the
first run is a SmartScreen prompt (**More info → Run anyway**), and that
Defender scans a 90 MB exe once. The player meets both before they meet the
game, so whoever hands the zip over says so with it.

`PACKAGE.md` is the allowlist and it governs both artifacts: the host decides
the program's name and the archive format, and decides nothing about whose
bytes may be in the folder. `tests/package_test.sh` holds
the exact file list for each, from stubs, so no toolchain is needed to check a
layout. Building the zip for real still wants `fused`, and
whether the thing inside it runs is a person on a Windows machine — the
playtest log, as ever.
