#!/usr/bin/env bash
#
# dev.sh -- the Windows build, driven from this WSL shell the way adb drives
# the handheld: put it on the machine, start it, watch it, measure it, stop it.
#
#   ./mmo/windows/dev.sh setup            # the debugger and PresentMon (once)
#   ./mmo/windows/dev.sh doctor           # this host's facts, and what works
#   ./mmo/windows/dev.sh push             # stage the built program on NTFS
#   ./mmo/windows/dev.sh plan             # the front door's launch plan
#   ./mmo/windows/dev.sh run [OPTS] [KEY=VALUE...] [-- ARGS...]
#       --bare        the bare game (pokeplatinum.exe), not the front door
#       --own-config  your real %APPDATA%\platrevamp, not the stage's copy
#       --for SECS    stop it after SECS
#       --wait        wait for it to exit and report the exit code
#       --force       start even though another PlatRevamp is running
#   ./mmo/windows/dev.sh log [-f] [client|launch|view|out|err]
#   ./mmo/windows/dev.sh ps               # every PlatRevamp process on Windows
#   ./mmo/windows/dev.sh stop [PID]       # default: the last run
#   ./mmo/windows/dev.sh shot [PID] [FILE.png]   # never inside a measurement:
#                                     forcing the capture stalls the compositor
#   ./mmo/windows/dev.sh stack [PID]      # every thread's backtrace (gdb)
#   ./mmo/windows/dev.sh gdb [PID] [GDB ARGS...]   # interactive gdb, attached
#   ./mmo/windows/dev.sh dump [PID]       # a full minidump (cdb, non-invasive)
#   ./mmo/windows/dev.sh present [SECS] [PID|NAME] # PresentMon (elevated);
#                                     NAME (PlatRevamp.exe) follows restarts
#   ./mmo/windows/dev.sh trace start|stop|hot [ETL PID [--thread TID ...]]
#                                     # ETW through wpr (elevated)
#   ./mmo/windows/dev.sh bench [--present] [--trace] [--for SECS] RUN-ARGS...
#   ./mmo/windows/dev.sh runs             # the run folders, newest last
#
# PID defaults to the last run's everywhere, and may be ANY PlatRevamp process --
# the owner's own Desktop copy included. Capturing the owner's session is the
# point of present, trace and stack; driving it is not, so nothing here sends
# a key or a click.
#
# WSL INTEROP IS THE TRANSPORT. Every Windows program here is started from
# bash, through powershell.exe or directly, and answers on its stdout or in a
# file. What makes it more than `./PlatRevamp.exe` is the four traps it holds:
#
#   * THE PROGRAM RUNS FROM NTFS. A Windows process reading this repo reads it
#     over \\wsl.localhost, where one cartridge read costs 20-57 ms against
#     0.08 ms native, and the 120 MB exe is paged in over the same share. A
#     timing taken from there is a timing of 9P. `push` stages the program
#     under %USERPROFILE%\platrevamp-dev (PLATREVAMP_WIN_DEV overrides).
#   * ITS OUTPUT STAYS ON NTFS. Piping a Windows program's stdout back over
#     interop puts a cross-VM write under every printf -- the unbuffered-stdio
#     stutter was exactly that cost. Runs write into their own folder, and
#     `log` reads the file.
#   * NO ENVIRONMENT CROSSES. Interop forwards nothing unless WSLENV names it,
#     so KEY=VALUE pairs are set inside the PowerShell that starts the program.
#   * MEASUREMENTS CARRY THEIR ENVIRONMENT. Every run folder holds env.txt:
#     tree, exe hash, Windows build, CPU, GPU and driver, power plan, and the
#     load on THIS VM -- a parallel build in WSL starves the Windows
#     rasterizer (the 09-07 stutter autopsy), so `bench` refuses one.
#
# The stage is the package's layout (package.sh builds it; this copies it), so
# the program finds rom/, mods/ and logs/ beside itself exactly as a player's
# does. Its APPDATA is the stage's own, seeded once from yours, so a run never
# writes your config; --own-config is there when the measurement must be of
# your real setup. Each run's logs go to its own folder (PLATREVAMP_LOGS).
#
# DEBUGGING: the program is mingw-built, so its symbols are DWARF, which gdb
# reads and cdb does not. gdbserver.exe attaches on Windows; gdb runs here and
# reaches it through a stdio relay on the Windows side, so no port is opened
# to the network and the firewall never asks. cdb is used for the one thing it
# does better, a minidump without stopping the game.
#
# ELEVATION: PresentMon and wpr need an administrator. From a terminal started
# as administrator they simply run; otherwise each is a UAC prompt, through
# Windows' own sudo when it is enabled (Settings > System > For developers).
set -uo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
MMO="$ROOT/mmo"
BUILDWIN="$MMO/build/win"
PKG="$BUILDWIN/devpush"            # package.sh's copy, kept for gdb's symbols
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

PS=/mnt/c/Windows/System32/WindowsPowerShell/v1.0/powershell.exe
CMD=/mnt/c/Windows/System32/cmd.exe
KITS="/mnt/c/Program Files (x86)/Windows Kits/10"
CDB="$KITS/Debuggers/x86/cdb.exe"
XPERF="$KITS/Windows Performance Toolkit/xperf.exe"
WPR=/mnt/c/Windows/System32/wpr.exe
SUDO=/mnt/c/Windows/System32/sudo.exe

PRESENTMON_VER=2.6.0
PRESENTMON_URL="https://github.com/GameTechDev/PresentMon/releases/download/v$PRESENTMON_VER/PresentMon-$PRESENTMON_VER-x64.exe"
GDB_HOME="${PLATREVAMP_WIN_GDB:-$HOME/.local/opt/mingw-gdb}"
GDB="$GDB_HOME/usr/bin/i686-w64-mingw32-gdb"
gdb_run() {
    LD_LIBRARY_PATH="$GDB_HOME/usr/lib/x86_64-linux-gnu${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" \
        "$GDB" --data-directory="$GDB_HOME/usr/share/gdb" "$@"
}

die()  { printf 'dev: %s\n' "$*" >&2; exit 1; }
note() { printf 'dev: %s\n' "$*" >&2; }

[[ -x "$PS" ]] || die "no powershell.exe at $PS -- this is a WSL tool"

# PowerShell, from a Windows working directory (a UNC one earns a warning on
# every call), with the progress bar and CR line ends stripped.
ps1() {
    (cd /mnt/c && "$PS" -NoProfile -NonInteractive -ExecutionPolicy Bypass \
        -Command "\$ProgressPreference='SilentlyContinue'; $1") | tr -d '\r'
}
# A PowerShell single-quoted literal.
psq() { local s=${1//\'/\'\'}; printf "'%s'" "$s"; }
winenv() { (cd /mnt/c && "$CMD" /c "echo %$1%" 2>/dev/null) | tr -d '\r\n'; }
w2u() { wslpath -u "$1"; }
u2w() { wslpath -w "$1"; }

# ---------------------------------------------------------------- the stage
DEV_WIN="${PLATREVAMP_WIN_DEV:-}"
[[ -n "$DEV_WIN" ]] || DEV_WIN="$(winenv USERPROFILE)\\platrevamp-dev"
DEV="$(w2u "$DEV_WIN")"
INSTALL="$DEV/platrevamp"
APPDATA_DIR="$DEV/appdata"
TOOLS="$DEV/tools"
RUNS="$DEV/runs"

last_run()     { [[ -f "$RUNS/last" ]] && cat "$RUNS/last"; }
last_run_dir() { local r; r=$(last_run) && [[ -n "$r" ]] && printf '%s/%s' "$RUNS" "$r"; }

# The pid a verb acts on: the one given, else the last run's if it is alive.
pick_pid() {
    local pid="${1:-}" d
    if [[ -z "$pid" ]]; then
        d=$(last_run_dir) || die "no PID given and no run yet"
        pid=$(tr -d '\r\n' 2>/dev/null < "$d/pid") || die "the last run ($d) has no pid"
    fi
    [[ "$pid" =~ ^[0-9]+$ ]] || die "not a pid: $pid"
    printf '%s' "$pid"
}

# Name, path and liveness of one Windows process, as "NAME<TAB>PATH" or nothing.
proc_info() {
    ps1 "\$p = Get-Process -Id $1 -ErrorAction SilentlyContinue; if (\$p) { \$p.ProcessName + [char]9 + \$p.Path }"
}


# Every PlatRevamp-ish process: pid, name, working set, start, path.
OURS='^(PlatRevamp|pokeplatinum|pp-[0-9]+|platrevamp-.*|gdbserver|PresentMon.*)$'
list_procs() {
    ps1 "Get-Process | Where-Object { \$_.ProcessName -match '$OURS' } |
         ForEach-Object { (\$_.Id, \$_.ProcessName, ('{0:N0} MB' -f (\$_.WorkingSet64/1MB)),
                           ('{0:yyyy-MM-dd HH:mm:ss}' -f \$_.StartTime), \$_.Path) -join [char]9 }"
}

# A game started from anywhere but the stage is somebody playing.
foreign_games() {
    local inst_w; inst_w="$(u2w "$INSTALL")"
    list_procs | INST="$inst_w\\" awk -F'\t' '
        ($2=="PlatRevamp" || $2=="pokeplatinum") && index($5, ENVIRON["INST"])!=1 { print }'
}
stage_games() {
    local inst_w; inst_w="$(u2w "$INSTALL")"
    list_procs | INST="$inst_w\\" awk -F'\t' 'index($5, ENVIRON["INST"])==1 { print }'
}

# ---------------------------------------------------------------- elevation
sudo_on() {
    [[ -x "$SUDO" ]] || return 1
    local said; said=$(cd /mnt/c && "$SUDO" config 2>&1)
    [[ -n "$said" && "${said,,}" != *disabled* ]]
}
# elevate EXE ARG... -- run elevated and wait. Output is NOT relied on: every
# elevated step writes a file, because a new-window sudo or a UAC prompt keeps
# its console to itself.
# A terminal started as administrator makes WSL, and every program it starts
# on Windows, elevated already: then there is nothing to ask for.
is_admin() {
    [[ -n "${DEV_IS_ADMIN:-}" ]] || {
        if (cd /mnt/c && net.exe session >/dev/null 2>&1); then DEV_IS_ADMIN=1; else DEV_IS_ADMIN=0; fi
    }
    [[ "$DEV_IS_ADMIN" == 1 ]]
}
elevate() {
    local exe="$1"; shift
    if is_admin; then
        (cd /mnt/c && "$exe" "$@")
        return
    fi
    if sudo_on; then
        (cd /mnt/c && "$SUDO" "$(u2w "$exe" 2>/dev/null || printf '%s' "$exe")" "$@")
        return
    fi
    local args="" a
    for a in "$@"; do args+="$(psq "\"${a//\"/\\\"}\""), "; done
    args="@(${args%, })"
    [[ "$args" == "@()" ]] && args="@('')"
    note "Windows sudo is off: approve the UAC prompt on the desktop"
    ps1 "\$p = Start-Process -Verb RunAs -WindowStyle Hidden -Wait -PassThru -FilePath $(psq "$(u2w "$exe")") -ArgumentList $args; exit \$p.ExitCode"
}

# ---------------------------------------------------------------- environment
# One line per fact, cached per day: the slow ones (GPU, driver) do not move
# between two runs an hour apart, and every run folder carries a copy.
host_facts() {
    local cache="$DEV/host-facts-$(date +%Y%m%d).txt"
    if [[ ! -s "$cache" ]]; then
        mkdir -p "$DEV"
        ps1 "
\$os = Get-CimInstance Win32_OperatingSystem
\$cpu = Get-CimInstance Win32_Processor | Select-Object -First 1
'windows ' + \$os.Caption + ' ' + \$os.Version + ' build ' + \$os.BuildNumber + '.' + (Get-ItemProperty 'HKLM:\SOFTWARE\Microsoft\Windows NT\CurrentVersion').UBR
'cpu ' + \$cpu.Name.Trim() + ' (' + \$cpu.NumberOfCores + 'c/' + \$cpu.NumberOfLogicalProcessors + 't)'
'ram ' + [math]::Round(\$os.TotalVisibleMemorySize/1MB,1) + ' GB'
Get-CimInstance Win32_VideoController | ForEach-Object { 'gpu ' + \$_.Name + ' driver ' + \$_.DriverVersion + ' ' + \$_.CurrentHorizontalResolution + 'x' + \$_.CurrentVerticalResolution + '@' + \$_.CurrentRefreshRate }
'power ' + ((powercfg /getactivescheme) -replace '^.*\((.*)\).*$','\$1')
\$vbs = Get-CimInstance -Namespace root\Microsoft\Windows\DeviceGuard -ClassName Win32_DeviceGuard -ErrorAction SilentlyContinue
if (\$vbs) { 'vbs status ' + \$vbs.VirtualizationBasedSecurityStatus + ' (2 = running)' }
'av ' + ((Get-Process | Where-Object { \$_.ProcessName -match '^(MBAMService|MsMpEng)\$' } | ForEach-Object ProcessName) -join ',')
" > "$cache"
    fi
    cat "$cache"
}
wsl_load() { cut -d' ' -f1-3 /proc/loadavg; }
win_busy() {  # Windows-wide CPU busy %, one second's sample
    ps1 "[math]::Round((Get-Counter '\Processor(_Total)\% Processor Time' -SampleInterval 1 -MaxSamples 1).CounterSamples[0].CookedValue,1)"
}

write_env() {  # write_env DIR EXE ARGS ENVPAIRS...
    local d="$1" exe="$2" args="$3"; shift 3
    {
        printf 'when %s\n' "$(date -Is)"
        printf 'tree %s%s\n' "$(git -C "$ROOT" rev-parse HEAD)" \
            "$([[ -n "$(git -C "$ROOT" status --porcelain --ignore-submodules=all -- mmo engine 2>/dev/null)" ]] && echo ' (dirty)')"
        printf 'exe %s sha1 %s\n' "$exe" "$(cat "$INSTALL/.pushed" 2>/dev/null || echo unknown)"
        printf 'args %s\n' "$args"
        local kv; for kv in "$@"; do printf 'env %s\n' "$kv"; done
        printf 'config %s\n' "$([[ $own_config -eq 1 ]] && echo own || echo stage)"
        host_facts
        printf 'wsl load %s (%s cpus in the VM)\n' "$(wsl_load)" "$(nproc)"
        printf 'windows busy %s%% at start\n' "$(win_busy)"
        local f; f=$(foreign_games); [[ -n "$f" ]] && printf 'also running %s\n' "$f"
    } > "$d/env.txt"
}

# ---------------------------------------------------------------- verbs
cmd_setup() {
    mkdir -p "$TOOLS"
    # gdb for a mingw i686 target, and the gdbserver it talks to. Ubuntu
    # packages both; unpacked rather than installed, because sudo here wants a
    # password and nothing else on the system needs them.
    if ! gdb_run --version >/dev/null 2>&1 || [[ ! -f "$TOOLS/gdbserver.exe" ||
          ! -f "$GDB_HOME/usr/share/gdb/python/gdb/__init__.py" ]]; then
        local t; t=$(mktemp -d)
        # Its two libraries that a stock Ubuntu does not carry come along,
        # and the plain gdb package for its data directory (the Python half
        # of the unwinders; without it every backtrace stops at frame 0).
        (cd "$t" && apt-get download gdb-mingw-w64 gdb-mingw-w64-target \
                libbabeltrace1 libipt2 gdb >/dev/null) ||
            die "apt-get download of gdb-mingw-w64 and its libraries failed"
        mkdir -p "$GDB_HOME"
        local deb; for deb in "$t"/*.deb; do
            case "$deb" in
            */gdb_*) mkdir -p "$t/x" && dpkg-deb -x "$deb" "$t/x" &&
                     rm -rf "$GDB_HOME/usr/share/gdb" && mkdir -p "$GDB_HOME/usr/share" &&
                     mv "$t/x/usr/share/gdb" "$GDB_HOME/usr/share/gdb";;
            *)       dpkg-deb -x "$deb" "$GDB_HOME";;
            esac
        done
        cp "$GDB_HOME/usr/share/win32/gdbserver.exe" "$TOOLS/gdbserver.exe"
        rm -rf "$t"
    fi
    gdb_run --version >/dev/null 2>&1 || die "$GDB does not run (ldd it)"
    # gdb asks for C:/WINDOWS/SysWOW64/ntdll.dll; under this sysroot that is
    # /mnt/c, read locally instead of pulled through gdbserver a page at a time.
    mkdir -p "$GDB_HOME/sysroot"
    ln -sfn /mnt/c "$GDB_HOME/sysroot/C:"
    ln -sfn /mnt/c "$GDB_HOME/sysroot/c"
    note "gdb       $GDB"
    note "gdbserver $(u2w "$TOOLS/gdbserver.exe")"
    # PresentMon, pinned by version; the hash it arrived with is kept beside
    # it and checked on every later setup, so a changed file is noticed.
    local pm="$TOOLS/PresentMon.exe"
    if [[ ! -f "$pm" ]]; then
        curl -fsSL -o "$pm.part" "$PRESENTMON_URL" || die "could not fetch $PRESENTMON_URL"
        mv "$pm.part" "$pm"
        sha256sum "$pm" | cut -d' ' -f1 > "$pm.sha256"
    fi
    [[ "$(sha256sum "$pm" | cut -d' ' -f1)" == "$(cat "$pm.sha256")" ]] ||
        die "$pm no longer matches the hash it was fetched with"
    note "presentmon $(u2w "$pm") ($PRESENTMON_VER)"
    # The relay gdb reaches gdbserver through: stdin/stdout <-> 127.0.0.1:PORT.
    cat > "$TOOLS/relay.ps1" <<'EOF'
param([int]$Port)
$c = $null
for ($i = 0; $i -lt 100 -and -not $c; $i++) {
    try { $c = New-Object Net.Sockets.TcpClient('127.0.0.1', $Port) } catch { Start-Sleep -Milliseconds 100 }
}
if (-not $c) { [Console]::Error.WriteLine("relay: nothing on 127.0.0.1:$Port"); exit 1 }
$c.NoDelay = $true
$n = $c.GetStream()
$in = [Console]::OpenStandardInput()
$out = [Console]::OpenStandardOutput()
$a = $in.CopyToAsync($n)
$b = $n.CopyToAsync($out)
[void][Threading.Tasks.Task]::WaitAny(@($a, $b))
$c.Close()
EOF
    cmd_doctor
}

cmd_doctor() {
    printf 'stage   %s\n' "$DEV_WIN"
    host_facts
    printf 'wsl     load %s, %s cpus\n' "$(wsl_load)" "$(nproc)"
    local ok
    for ok in "$GDB" "$TOOLS/gdbserver.exe" "$TOOLS/PresentMon.exe" "$CDB" "$XPERF" "$WPR"; do
        if [[ -e "$ok" ]]; then printf 'have    %s\n' "$ok"; else printf 'MISSING %s\n' "$ok"; fi
    done
    if is_admin; then printf 'admin   yes -- present/trace run without a prompt\n'
    elif sudo_on; then printf 'admin   no; sudo on -- present/trace each raise a UAC prompt\n'
    else printf 'admin   no; sudo OFF -- present/trace each raise a UAC prompt (Settings > System > For developers)\n'; fi
    if [[ -f "$INSTALL/.pushed" ]]; then
        printf 'pushed  sha1 %s, %s\n' "$(cat "$INSTALL/.pushed")" "$(date -r "$INSTALL/.pushed" '+%F %T')"
    else
        printf 'pushed  nothing yet (dev.sh push)\n'
    fi
    local f; f=$(foreign_games)
    [[ -z "$f" ]] || printf 'PLAYING %s\n' "$f"
}

cmd_push() {
    local s; s=$(stage_games)
    [[ -z "$s" ]] || die "the staged program is running (stop it first):
$s"
    # package.sh decides the layout and refuses a binary older than its
    # sources; this only moves its result onto NTFS. --version keeps it from
    # asking git to describe the tree for a name nobody reads.
    "$MMO/package.sh" --host windows --no-archive --out "$PKG" --version dev >/dev/null ||
        die "package.sh refused (above)"
    local src="$PKG/platrevamp" sha
    sha=$(sha1sum "$src/PlatRevamp.exe" | cut -d' ' -f1)
    mkdir -p "$INSTALL/rom" "$INSTALL/mods" "$INSTALL/logs" "$INSTALL/res/launcher" \
             "$APPDATA_DIR/platrevamp" "$RUNS"
    if [[ "$(cat "$INSTALL/.pushed" 2>/dev/null)" != "$sha" ]]; then
        rm -f "$INSTALL/pokeplatinum.exe"
        cp "$src/PlatRevamp.exe" "$INSTALL/PlatRevamp.exe" || die "copy failed"
        # Named pokeplatinum, the same image is the bare game.
        ln "$INSTALL/PlatRevamp.exe" "$INSTALL/pokeplatinum.exe" ||
            cp "$INSTALL/PlatRevamp.exe" "$INSTALL/pokeplatinum.exe"
        printf '%s\n' "$sha" > "$INSTALL/.pushed"
        keep_symbols "$src/PlatRevamp.exe" "$sha"
        note "pushed PlatRevamp.exe ($sha)"
    else
        note "PlatRevamp.exe unchanged ($sha)"
    fi
    cp "$src/res/launcher/"*.png "$INSTALL/res/launcher/"
    cp "$src/revision.txt" "$INSTALL/revision.txt"
    # The stage's config is a copy of yours, taken once and then its own.
    local cfg="$APPDATA_DIR/platrevamp/launcher.cfg"
    local mine; mine="$(w2u "$(winenv APPDATA)")/platrevamp/launcher.cfg"
    if [[ ! -f "$cfg" && -f "$mine" ]]; then
        cp "$mine" "$cfg"
        note "seeded the stage's launcher.cfg from $(u2w "$mine")"
    fi
    stage_roms "$cfg"
    printf '%s\n' "$(u2w "$INSTALL")\\PlatRevamp.exe"
}

# The cartridges this side plays (its launcher.cfg's rom, rom-hg, rom-bw) go
# into the stage's rom/, copied when they differ, and the stage's config names
# the copies -- a Windows config pointing at a file that has since moved is a
# front door that refuses to start, and one pointing over \\wsl.localhost is a
# slow cartridge. The player's own images, onto the player's own disk.
stage_roms() {
    local cfg="$1" lcfg="${XDG_CONFIG_HOME:-$HOME/.config}/platrevamp/launcher.cfg"
    [[ -f "$lcfg" ]] || return 0
    touch "$cfg"
    local key src dst
    for key in rom rom-hg rom-bw; do
        src=$(awk -v k="$key" '$1==k { sub(/^[^ ]+ /, ""); print; exit }' "$lcfg")
        # The front door wants all three in one folder and finds Black by
        # looking beside the others, so this side's config may not name it.
        if [[ -z "$src" && "$key" == rom-bw ]]; then
            local d; for d in $(awk '$1=="rom" || $1=="rom-hg" { sub(/^[^ ]+ /, ""); print }' "$lcfg" |
                                xargs -r -d '\n' -n1 dirname | sort -u); do
                src=$(find -L "$d" -maxdepth 1 -iname '*black*.nds' -print -quit 2>/dev/null)
                [[ -n "$src" ]] && break
            done
        fi
        [[ -n "$src" && -f "$src" ]] || continue
        dst="$INSTALL/rom/$(basename "$src")"
        if [[ ! -f "$dst" || "$(stat -L -c %s "$src")" != "$(stat -c %s "$dst")" || "$src" -nt "$dst" ]]; then
            cp "$src" "$dst" || die "could not stage $src"
            note "staged $key $(basename "$src")"
        fi
        local w; w="$(u2w "$dst")"
        if grep -q "^$key " "$cfg"; then
            KEY="$key" VAL="$w" awk '$1==ENVIRON["KEY"] { print ENVIRON["KEY"] " " ENVIRON["VAL"]; next } { print }' \
                "$cfg" > "$cfg.new" && mv "$cfg.new" "$cfg"
        else
            printf '%s %s\n' "$key" "$w" >> "$cfg"
        fi
    done
}

# Every exe pushed is kept here by its hash, because a trace is read later
# than the run it came from and the next push has replaced the stage by then:
# resolving one build's addresses against another's symbols names the wrong
# functions, silently. trace_hot finds the run's own build by the hash its
# env.txt recorded. The newest eight are kept.
PUSHED="${XDG_CACHE_HOME:-$HOME/.cache}/platrevamp-windev/pushed"
keep_symbols() {
    mkdir -p "$PUSHED"
    [[ -f "$PUSHED/$2.exe" ]] || cp "$1" "$PUSHED/$2.exe"
    ls -t "$PUSHED"/*.exe 2>/dev/null | tail -n +9 | xargs -r rm -f
}

own_config=0
# start_proc EXE RUNDIR ARGS ENVPAIRS... -- prints the pid; with FOR_S or
# WAIT set by the caller the same PowerShell waits, and prints the exit code
# (or "stopped") on a second line. start.ps1 does the starting: Start-Process
# would hand the program interop's pipe, and this side would wait on it.
start_proc() {
    local exe="$1" rd="$2" args="$3"; shift 3
    local rdw envs="" kv
    rdw="$(u2w "$rd")"
    mkdir -p "$TOOLS"
    cmp -s "$HERE/start.ps1" "$TOOLS/start.ps1" || cp "$HERE/start.ps1" "$TOOLS/start.ps1"
    for kv in "$@"; do envs+="\$env:${kv%%=*} = $(psq "${kv#*=}"); "; done
    [[ $own_config -eq 1 ]] || envs+="\$env:APPDATA = $(psq "$(u2w "$APPDATA_DIR")"); "
    envs+="\$env:PLATREVAMP_LOGS = $(psq "$rdw"); "
    local wait=-1
    if [[ -n "${FOR_S:-}" ]]; then wait=$((FOR_S * 1000))
    elif [[ -n "${WAIT:-}" ]]; then wait=0; fi
    ps1 "$envs & $(psq "$(u2w "$TOOLS/start.ps1")") -Exe $(psq "$(u2w "$INSTALL")\\$exe") \
        -CmdArgs $(psq "$args") -Dir $(psq "$(u2w "$INSTALL")") \
        -Out $(psq "$rdw\\out.log") -Err $(psq "$rdw\\err.log") \
        -PidFile $(psq "$rdw\\pid") -WaitMs $wait"
}

# Arguments as one Windows command line: quoted where they need it.
winargs() {
    local out="" a
    for a in "$@"; do
        if [[ "$a" =~ [[:space:]\"] || -z "$a" ]]; then out+="\"${a//\"/\\\"}\" "
        else out+="$a "; fi
    done
    printf '%s' "${out% }"
}

run_main() {  # shared by run and bench; sets RUN_DIR and RUN_PID
    local bare=0 force=0 envp=() argv=()
    FOR_S="" WAIT=""
    while [[ $# -gt 0 ]]; do
        case "$1" in
            --bare)       bare=1; shift;;
            --own-config) own_config=1; shift;;
            --for)        FOR_S="$2"; shift 2;;
            --wait)       WAIT=1; shift;;
            --force)      force=1; shift;;
            --)           shift; argv+=("$@"); break;;
            [A-Z]*=*)     envp+=("$1"); shift;;
            *)            argv+=("$1"); shift;;
        esac
    done
    [[ -f "$INSTALL/PlatRevamp.exe" ]] || die "nothing staged -- dev.sh push"
    local exe=PlatRevamp.exe; [[ $bare -eq 1 ]] && exe=pokeplatinum.exe
    local f; f=$(foreign_games)
    if [[ -n "$f" && $force -eq 0 ]]; then
        die "an PlatRevamp is already running outside the stage -- the owner may be playing:
$f
(--force to start anyway)"
    fi
    local s; s=$(stage_games)
    [[ -z "$s" || $force -eq 1 ]] || die "a staged program is still running (dev.sh stop):
$s"
    local name="${RUN_NAME:-$(date +%Y%m%d-%H%M%S)-${exe%.exe}}"
    RUN_DIR="$RUNS/$name"
    mkdir -p "$RUN_DIR"
    local args; args=$(winargs ${argv[@]+"${argv[@]}"})
    write_env "$RUN_DIR" "$exe" "$args" ${envp[@]+"${envp[@]}"}
    printf '%s\n' "$name" > "$RUNS/last"
    note "run $(u2w "$RUN_DIR")"
    if [[ -n "$FOR_S$WAIT" ]]; then
        # The PowerShell below holds on until the program exits; say the pid
        # as soon as the launcher writes it, so `shot` or `stack` can be aimed.
        ( for _ in $(seq 100); do
              [[ -s "$RUN_DIR/pid" ]] && { note "started, pid $(tr -d '\r\n' < "$RUN_DIR/pid")"; break; }
              sleep 0.2
          done ) &
    fi
    local outp; outp=$(start_proc "$exe" "$RUN_DIR" "$args" ${envp[@]+"${envp[@]}"})
    RUN_PID=$(printf '%s\n' "$outp" | sed -n 1p)
    [[ "$RUN_PID" =~ ^[0-9]+$ ]] || die "did not start: $outp"
    note "pid $RUN_PID"
    local rc; rc=$(printf '%s\n' "$outp" | sed -n 2p)
    if [[ -n "$rc" ]]; then
        printf '%s\n' "$rc" > "$RUN_DIR/exit"
        note "exit $rc"
    fi
}

cmd_run() { run_main "$@"; printf '%s\n' "$RUN_PID"; }

cmd_plan() {
    [[ -f "$INSTALL/PlatRevamp.exe" ]] || die "nothing staged -- dev.sh push"
    local envs=""
    [[ "${1:-}" == --own-config ]] || envs="\$env:APPDATA = $(psq "$(u2w "$APPDATA_DIR")"); "
    ps1 "$envs Set-Location $(psq "$(u2w "$INSTALL")"); & .\\PlatRevamp.exe --print-plan 2>&1 | ForEach-Object { \"\$_\" }; exit 0"
}

cmd_log() {
    local follow=0 which=client
    while [[ $# -gt 0 ]]; do
        case "$1" in -f) follow=1;; *) which="$1";; esac; shift
    done
    local d; d=$(last_run_dir) || die "no run yet"
    local file
    case "$which" in
        client) file="$d/platrevamp-client.log";;
        launch) file="$d/platrevamp-launch.log";;
        view)   file="$d/platrevamp-view.out.log";;
        out)    file="$d/out.log";;
        err)    file="$d/err.log";;
        *)      file="$d/$which";;
    esac
    if [[ $follow -eq 1 ]]; then exec tail -n 40 -F "$file"; fi
    [[ -f "$file" ]] || { ls "$d"; die "no $file"; }
    cat "$file"
}

cmd_ps() {
    local l; l=$(list_procs)
    [[ -n "$l" ]] || { note "nothing running"; return 0; }
    printf 'PID\tNAME\tMEMORY\tSTARTED\tPATH\n%s\n' "$l" | column -t -s $'\t'
}

cmd_stop() {
    local pid; pid=$(pick_pid "${1:-}")
    local info; info=$(proc_info "$pid")
    [[ -n "$info" ]] || { note "$pid is not running"; return 0; }
    [[ "${info%%$'\t'*}" =~ $OURS ]] || die "$pid is ${info%%$'\t'*}, not an PlatRevamp process"
    ps1 "Stop-Process -Id $pid -Force"
    note "stopped $pid (${info%%$'\t'*})"
}

cmd_shot() {
    local pid="" out=""
    [[ "${1:-}" =~ ^[0-9]+$ ]] && { pid="$1"; shift; }
    pid=$(pick_pid "$pid"); out="${1:-}"
    local d; d=$(last_run_dir 2>/dev/null) || d="$DEV"
    local png="$d/shot-$(date +%H%M%S).png"
    # PrintWindow with PW_RENDERFULLCONTENT draws the window from its own
    # surface, so another window over it does not end up in the picture and
    # nothing is brought to the front.
    ps1 "
Add-Type -AssemblyName System.Drawing
Add-Type @'
using System; using System.Runtime.InteropServices;
public static class W {
  [StructLayout(LayoutKind.Sequential)] public struct R { public int l, t, r, b; }
  [DllImport(\"user32.dll\")] public static extern bool GetWindowRect(IntPtr h, out R r);
  [DllImport(\"user32.dll\")] public static extern bool PrintWindow(IntPtr h, IntPtr dc, uint f);
}
'@
\$h = (Get-Process -Id $pid).MainWindowHandle
if (\$h -eq [IntPtr]::Zero) { 'no window'; exit 1 }
\$r = New-Object W+R; [void][W]::GetWindowRect(\$h, [ref]\$r)
\$b = New-Object Drawing.Bitmap (\$r.r - \$r.l), (\$r.b - \$r.t)
\$g = [Drawing.Graphics]::FromImage(\$b); \$dc = \$g.GetHdc()
[void][W]::PrintWindow(\$h, \$dc, 2); \$g.ReleaseHdc(\$dc)
\$b.Save($(psq "$(u2w "$png")"), [Drawing.Imaging.ImageFormat]::Png)
" || die "no shot"
    if [[ -n "$out" ]]; then cp "$png" "$out"; png="$out"; fi
    printf '%s\n' "$png"
}

# ---------------------------------------------------------------- gdb
# gdbserver.exe attaches on Windows and listens on 127.0.0.1 only; gdb here
# reaches it through relay.ps1 over interop's own pipes.
# Symbols come from the image the process is running, so the owner's own
# Desktop copy debugs as well as the stage -- but read from a copy on this
# side: 120 MB of DWARF over 9P is most of a minute. The staged program's copy
# is package.sh's; anything else is copied once and kept by size and time.
symbol_file() {
    local path="$1" image; image=$(w2u "$path")
    if [[ "$path" == "$(u2w "$INSTALL")\\"* && -f "$PKG/platrevamp/PlatRevamp.exe" &&
          "$(sha1sum < "$PKG/platrevamp/PlatRevamp.exe" | cut -d' ' -f1)" == "$(cat "$INSTALL/.pushed" 2>/dev/null)" ]]; then
        printf '%s' "$PKG/platrevamp/PlatRevamp.exe"; return
    fi
    local cache="${XDG_CACHE_HOME:-$HOME/.cache}/platrevamp-windev"
    local key; key="$(stat -c '%s-%Y' "$image")" || return 1
    local local_copy="$cache/$(basename "$image" .exe)-$key.exe"
    if [[ ! -f "$local_copy" ]]; then
        mkdir -p "$cache" && cp "$image" "$local_copy.part" && mv "$local_copy.part" "$local_copy" || return 1
        ls -t "$cache"/*.exe | tail -n +6 | xargs -r rm -f
    fi
    printf '%s' "$local_copy"
}

gdb_port() { printf '%d' $((23000 + $1 % 2000)); }
gdb_session() {  # gdb_session PID GDBARGS...
    local pid="$1"; shift
    [[ -x "$GDB" && -f "$TOOLS/gdbserver.exe" && -f "$TOOLS/relay.ps1" ]] || die "dev.sh setup first"
    local info; info=$(proc_info "$pid")
    [[ -n "$info" ]] || die "$pid is not running"
    local name="${info%%$'\t'*}" path="${info#*$'\t'}"
    [[ "$name" =~ $OURS ]] || die "$pid is $name, not an PlatRevamp process"
    local image; image=$(symbol_file "$path") || die "cannot read $path"
    local port; port=$(gdb_port "$pid")
    ps1 "Start-Process -WindowStyle Hidden -FilePath $(psq "$(u2w "$TOOLS/gdbserver.exe")") -ArgumentList '--once --attach 127.0.0.1:$port $pid'" ||
        die "gdbserver did not start"
    local relay; relay="$(u2w "$TOOLS/relay.ps1")"
    gdb_run -q -nx \
        -ex "set pagination off" -ex "set confirm off" \
        -ex "set sysroot $GDB_HOME/sysroot" -ex "set debug-file-directory" \
        -ex "file $(printf '%q' "$image")" \
        -ex "target remote | cd /mnt/c && $PS -NoProfile -ExecutionPolicy Bypass -File '$relay' $port" \
        "$@"
}

cmd_stack() {
    local pid; pid=$(pick_pid "${1:-}")
    note "attaching to $pid: the game stops for the few seconds this takes"
    gdb_session "$pid" -batch -ex "info threads" -ex "thread apply all bt 30" -ex "detach" 2>&1 |
        grep -v '^\[New Thread\|^warning: Can not parse XML'
}

cmd_gdb() {
    local pid=""
    [[ "${1:-}" =~ ^[0-9]+$ ]] && { pid="$1"; shift; }
    pid=$(pick_pid "$pid")
    gdb_session "$pid" "$@"
}

cmd_dump() {
    local pid; pid=$(pick_pid "${1:-}")
    [[ -x "$CDB" ]] || die "no cdb at $CDB (Windows SDK debugging tools)"
    local d; d=$(last_run_dir 2>/dev/null) || d="$DEV"
    local dmp="$d/pid$pid-$(date +%H%M%S).dmp"
    # -pv: non-invasive. The threads are suspended for the copy and resumed;
    # no debugger stays attached.
    (cd /mnt/c && "$CDB" -pv -p "$pid" -c ".dump /ma $(u2w "$dmp"); qd") |
        tr -d '\r' | grep -i 'dump\|error' >&2
    local got; got=$(ls -t "${dmp%.dmp}"*.dmp 2>/dev/null | head -1)
    [[ -n "$got" ]] || die "no dump written"
    printf '%s\n' "$got"
}

# ---------------------------------------------------------------- present
present_summary() {  # present_summary CSV
    python3 - "$1" <<'EOF'
import csv, sys, statistics
rows = list(csv.DictReader(open(sys.argv[1], newline='', encoding='utf-8-sig')))
if not rows:
    print("present: no frames captured"); sys.exit(1)
def col(name):
    v = []
    for r in rows:
        try: v.append(float(r[name]))
        except (KeyError, ValueError, TypeError): pass
    return v
def pct(v, p):
    s = sorted(v); return s[min(len(s) - 1, int(p / 100 * len(s)))]
print(f"present: {len(rows)} frames  app={rows[0].get('Application','?')}  "
      f"mode={rows[0].get('PresentMode','?')}  runtime={rows[0].get('PresentRuntime','?')}")
names = [n for n in ("FrameTime", "MsBetweenPresents", "MsBetweenDisplayChange",
                     "DisplayedTime", "MsUntilDisplayed", "DisplayLatency",
                     "MsCPUBusy", "MsCPUWait", "MsGPUBusy", "MsGPUWait", "MsGPUTime",
                     "CPUBusy", "CPUWait", "GPUBusy", "GPUTime") if n in rows[0]]
print(f"{'ms':<24}{'mean':>8}{'p50':>8}{'p95':>8}{'p99':>8}{'max':>8}")
for n in names:
    v = col(n)
    if not v: continue
    print(f"{n:<24}{statistics.fmean(v):8.2f}{pct(v,50):8.2f}{pct(v,95):8.2f}{pct(v,99):8.2f}{max(v):8.2f}")
ft = col("FrameTime") or col("MsBetweenPresents")
if ft:
    med = pct(ft, 50)
    hitches = sum(1 for x in ft if x > 1.5 * med)
    print(f"hitches (>1.5x median {med:.2f} ms): {hitches} of {len(ft)} ({100*hitches/len(ft):.2f}%)")
dropped = [r for r in rows if r.get("Dropped", "0") not in ("0", "", None)] if "Dropped" in rows[0] else []
if "Dropped" in rows[0]:
    print(f"dropped (never displayed): {len(dropped)} of {len(rows)}")
EOF
}

cmd_present() {
    local secs=10 pid="" who
    [[ "${1:-}" =~ ^[0-9]+$ ]] && { secs="$1"; shift; }
    [[ -f "$TOOLS/PresentMon.exe" ]] || die "dev.sh setup first"
    local d; d=$(last_run_dir 2>/dev/null) || d="$DEV"
    # A name instead of a pid follows the program through its own restarts:
    # the front door starts itself afresh for every session after the first,
    # and a capture held to the first pid would go on watching nothing.
    if [[ -n "${1:-}" && ! "$1" =~ ^[0-9]+$ ]]; then
        who=(--process_name "$1"); pid="$1"
    else
        pid=$(pick_pid "${1:-}"); who=(--process_id "$pid")
    fi
    local csv="$d/present-${pid//[^A-Za-z0-9]/_}-$(date +%H%M%S).csv"
    note "PresentMon on $pid for ${secs}s"
    elevate "$TOOLS/PresentMon.exe" "${who[@]}" --timed "$secs" \
        --terminate_after_timed --stop_existing_session --no_console_stats \
        --output_file "$(u2w "$csv")" >/dev/null 2>&1
    [[ -s "$csv" ]] || die "PresentMon wrote nothing ($csv)"
    present_summary "$csv"
    printf '%s\n' "$csv"
}

# ---------------------------------------------------------------- trace
# wpr in memory mode is a ring: start it, let the problem happen, stop it and
# the last stretch is what lands. That is the shape for catching the owner's
# stutter -- they play, and stop is called when it happens.
cmd_trace() {
    local sub="${1:-}"; shift || true
    case "$sub" in
    start)
        # Our own profile: the built-in ones size a memory ring by the RAM,
        # and on a 64 GB host that was a 4.9 GB etl for 15 seconds.
        mkdir -p "$TOOLS"
        cmp -s "$HERE/platrevamp.wprp" "$TOOLS/platrevamp.wprp" || cp "$HERE/platrevamp.wprp" "$TOOLS/platrevamp.wprp"
        elevate "$WPR" -start "$(u2w "$TOOLS/platrevamp.wprp")!PlatRevamp" ||
            die "wpr -start failed (already recording? dev.sh trace stop)"
        note "recording; dev.sh trace stop when the moment has happened";;
    stop)
        local d; d=$(last_run_dir 2>/dev/null) || d="$DEV"
        local etl="$d/trace-$(date +%H%M%S).etl"
        # -skipPdbGen: wpr would otherwise spend minutes writing PDBs for
        # managed code this program does not have; `hot` resolves our own.
        elevate "$WPR" -stop "$(u2w "$etl")" -skipPdbGen || die "wpr -stop failed"
        [[ -s "$etl" ]] || die "no trace written"
        printf '%s\n' "$etl";;
    hot)
        local etl="${1:-}" pid="${2:-}"
        [[ -n "$etl" ]] || etl=$(ls -t "$(last_run_dir)"/trace-*.etl 2>/dev/null | head -1)
        [[ -f "$etl" ]] || die "no trace (dev.sh trace stop)"
        [[ -n "$pid" ]] || pid=$(pick_pid "")
        shift 2 2>/dev/null || shift $#
        trace_hot "$etl" "$pid" "$@";;
    *) die "trace start|stop|hot [ETL] [PID]";;
    esac
}

# The sampled profile out of an etl, for one process, resolved HERE: xperf
# names system modules, and the program's own addresses go through addr2line
# against its DWARF, which no Windows tool reads.
trace_hot() {
    local etl="$1" pid="$2" txt="${1%.etl}-samples.txt"
    shift 2
    if [[ ! -s "$txt" ]]; then
        (cd /mnt/c && "$XPERF" -i "$(u2w "$etl")" -o "$(u2w "$txt")" -a dumper -stacktimeshifting) >/dev/null 2>&1 ||
            (cd /mnt/c && "$XPERF" -i "$(u2w "$etl")" -o "$(u2w "$txt")" -a dumper) >/dev/null 2>&1 ||
            die "xperf could not read $etl"
    fi
    local sha exe=""
    sha=$(sed -n 's/^exe .* sha1 \([0-9a-f]*\).*/\1/p' "$(dirname "$etl")/env.txt" 2>/dev/null)
    if [[ -n "$sha" && -f "$PUSHED/$sha.exe" ]]; then
        exe="$PUSHED/$sha.exe"
    else
        note "no kept copy of the build this run used (${sha:-unknown}): the program's own frames stay unnamed"
    fi
    python3 "$HERE/etwhot.py" "$txt" "$pid" "$exe" "$@"
}

# ---------------------------------------------------------------- bench
cmd_bench() {
    local want_present=0 want_trace=0 secs=30 force=0 rest=()
    while [[ $# -gt 0 ]]; do
        case "$1" in
            --present) want_present=1; shift;;
            --trace)   want_trace=1; shift;;
            --for)     secs="$2"; shift 2;;
            --force)   force=1; rest+=("$1"); shift;;
            *)         rest+=("$1"); shift;;
        esac
    done
    # This VM competes with the game for the same cores: refuse a busy one.
    local l1; l1=$(cut -d' ' -f1 /proc/loadavg)
    if awk -v l="$l1" 'BEGIN{exit !(l > 2.0)}' && [[ $force -eq 0 ]]; then
        die "WSL load is $l1 -- something here is busy, and it would be measured too (--force)"
    fi
    [[ $want_trace -eq 1 ]] && cmd_trace start
    # The run is named here, so the pid below is this run's and never the
    # previous one's read before this one has registered.
    local exe=PlatRevamp; local a; for a in "${rest[@]}"; do [[ "$a" == --bare ]] && exe=pokeplatinum; done
    local name; name="$(date +%Y%m%d-%H%M%S)-$exe"
    RUN_NAME="$name" run_main --for "$secs" "${rest[@]}" &
    local runner=$!
    if [[ $want_present -eq 1 ]]; then
        local i pid=""
        for i in $(seq 150); do
            sleep 0.2
            pid=$(tr -d '\r\n' 2>/dev/null < "$RUNS/$name/pid") && [[ -n "$pid" ]] && break
        done
        [[ -n "$pid" ]] || die "the run never reported a pid"
        # Let the program get past its first second before counting frames.
        sleep 3
        cmd_present $((secs > 8 ? secs - 5 : 3)) "$pid" > /dev/null
    fi
    wait "$runner"
    [[ $want_trace -eq 1 ]] && cmd_trace stop
    local d="$RUNS/$name"
    note "bench $(u2w "$d")"
    [[ -f "$d/platrevamp-client.log" ]] && grep -E 'pace|bench' "$d/platrevamp-client.log" | tail -n 12
    local csv; csv=$(ls -t "$d"/present-*.csv 2>/dev/null | head -1)
    [[ -n "$csv" ]] && present_summary "$csv"
    printf '%s\n' "$d"
}

cmd_runs() {
    [[ -d "$RUNS" ]] || { note "no runs"; return 0; }
    ls -1 "$RUNS" | grep -v '^last$'
}

usage() { awk 'NR==1{next} /^#/{sub(/^# ?/,""); print; next} {exit}' "$0"; }

verb="${1:-}"; shift || true
case "$verb" in
    setup)   cmd_setup "$@";;
    doctor)  cmd_doctor "$@";;
    push)    cmd_push "$@";;
    plan)    cmd_plan "$@";;
    run)     cmd_run "$@";;
    log)     cmd_log "$@";;
    ps)      cmd_ps "$@";;
    stop)    cmd_stop "$@";;
    shot)    cmd_shot "$@";;
    stack)   cmd_stack "$@";;
    gdb)     cmd_gdb "$@";;
    dump)    cmd_dump "$@";;
    present) cmd_present "$@";;
    trace)   cmd_trace "$@";;
    bench)   cmd_bench "$@";;
    runs)    cmd_runs "$@";;
    ""|-h|--help|help) usage;;
    *) die "unknown verb $verb (dev.sh --help)";;
esac
