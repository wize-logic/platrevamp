# start.ps1 -- start a program with its output in two files and nothing else
# inherited; dev.sh's launcher on the Windows side.
#
#   start.ps1 -Exe PATH [-CmdArgs STRING] -Dir DIR -Out FILE -Err FILE
#             [-PidFile FILE] [-WaitMs N]
#
# Prints the pid, and writes it to -PidFile the moment the program exists, so
# a caller can act on it while this is still waiting. -WaitMs 0 waits for the exit, N > 0 waits that long and
# then terminates it; either way the exit code (or "stopped") is a second line.
#
# Why not Start-Process: with its output redirected it creates the program
# inheriting EVERY inheritable handle PowerShell holds, and under WSL interop
# one of those is the pipe the caller is reading -- so the caller waits for
# the program to exit, whatever it was asked. PROC_THREAD_ATTRIBUTE_HANDLE_LIST
# names the two log files as the only handles that cross. The environment is
# PowerShell's own, so $env: set before this is what the program gets.
param(
    [Parameter(Mandatory)][string]$Exe,
    [string]$CmdArgs = '',
    [Parameter(Mandatory)][string]$Dir,
    [Parameter(Mandatory)][string]$Out,
    [Parameter(Mandatory)][string]$Err,
    [string]$PidFile = '',
    [int]$WaitMs = -1
)
$ErrorActionPreference = 'Stop'
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
using System.Text;
public static class PlatrevampLaunch {
    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
    struct STARTUPINFO {
        public int cb; public string lpReserved, lpDesktop, lpTitle;
        public int dwX, dwY, dwXSize, dwYSize, dwXCountChars, dwYCountChars, dwFillAttribute, dwFlags;
        public short wShowWindow, cbReserved2;
        public IntPtr lpReserved2, hStdInput, hStdOutput, hStdError;
    }
    [StructLayout(LayoutKind.Sequential)]
    struct STARTUPINFOEX { public STARTUPINFO StartupInfo; public IntPtr lpAttributeList; }
    [StructLayout(LayoutKind.Sequential)]
    struct PROCESS_INFORMATION { public IntPtr hProcess, hThread; public int dwProcessId, dwThreadId; }
    [StructLayout(LayoutKind.Sequential)]
    struct SECURITY_ATTRIBUTES { public int nLength; public IntPtr lpSecurityDescriptor; public int bInheritHandle; }

    [DllImport("kernel32.dll", SetLastError = true)]
    static extern bool InitializeProcThreadAttributeList(IntPtr list, int count, int flags, ref IntPtr size);
    [DllImport("kernel32.dll", SetLastError = true)]
    static extern bool UpdateProcThreadAttribute(IntPtr list, uint flags, IntPtr attr, IntPtr value,
                                                 IntPtr size, IntPtr prev, IntPtr retSize);
    [DllImport("kernel32.dll")]
    static extern void DeleteProcThreadAttributeList(IntPtr list);
    [DllImport("kernel32.dll", SetLastError = true, CharSet = CharSet.Unicode)]
    static extern bool CreateProcessW(string app, StringBuilder cmd, IntPtr pa, IntPtr ta, bool inherit,
                                      uint flags, IntPtr env, string dir, ref STARTUPINFOEX si,
                                      out PROCESS_INFORMATION pi);
    [DllImport("kernel32.dll", SetLastError = true, CharSet = CharSet.Unicode)]
    static extern IntPtr CreateFileW(string name, uint access, uint share, ref SECURITY_ATTRIBUTES sa,
                                     uint disposition, uint flags, IntPtr template);
    [DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr h);
    [DllImport("kernel32.dll")] static extern uint WaitForSingleObject(IntPtr h, uint ms);
    [DllImport("kernel32.dll")] static extern bool GetExitCodeProcess(IntPtr h, out uint code);
    [DllImport("kernel32.dll")] static extern bool TerminateProcess(IntPtr h, uint code);

    static IntPtr process = IntPtr.Zero;

    static IntPtr Inheritable(string path) {
        var sa = new SECURITY_ATTRIBUTES();
        sa.nLength = Marshal.SizeOf(sa); sa.bInheritHandle = 1;
        // GENERIC_WRITE, shared read+write, CREATE_ALWAYS, normal.
        IntPtr h = CreateFileW(path, 0x40000000, 3, ref sa, 2, 0x80, IntPtr.Zero);
        if (h == new IntPtr(-1)) throw new System.ComponentModel.Win32Exception();
        return h;
    }

    public static int Start(string exe, string args, string dir, string outPath, string errPath) {
        IntPtr ho = Inheritable(outPath), he = Inheritable(errPath);
        IntPtr size = IntPtr.Zero;
        InitializeProcThreadAttributeList(IntPtr.Zero, 1, 0, ref size);
        IntPtr list = Marshal.AllocHGlobal(size);
        IntPtr handles = Marshal.AllocHGlobal(2 * IntPtr.Size);
        try {
            if (!InitializeProcThreadAttributeList(list, 1, 0, ref size))
                throw new System.ComponentModel.Win32Exception();
            Marshal.WriteIntPtr(handles, 0, ho);
            Marshal.WriteIntPtr(handles, IntPtr.Size, he);
            // PROC_THREAD_ATTRIBUTE_HANDLE_LIST
            if (!UpdateProcThreadAttribute(list, 0, new IntPtr(0x20002), handles,
                                           new IntPtr(2 * IntPtr.Size), IntPtr.Zero, IntPtr.Zero))
                throw new System.ComponentModel.Win32Exception();
            var si = new STARTUPINFOEX();
            si.StartupInfo.cb = Marshal.SizeOf(si);
            si.StartupInfo.dwFlags = 0x100;               // STARTF_USESTDHANDLES
            si.StartupInfo.hStdOutput = ho;
            si.StartupInfo.hStdError = he;
            si.lpAttributeList = list;
            var cmd = new StringBuilder("\"" + exe + "\"" + (args.Length > 0 ? " " + args : ""));
            PROCESS_INFORMATION pi;
            // EXTENDED_STARTUPINFO_PRESENT
            if (!CreateProcessW(exe, cmd, IntPtr.Zero, IntPtr.Zero, true, 0x00080000,
                                IntPtr.Zero, dir, ref si, out pi))
                throw new System.ComponentModel.Win32Exception();
            CloseHandle(pi.hThread);
            process = pi.hProcess;
            return pi.dwProcessId;
        } finally {
            DeleteProcThreadAttributeList(list);
            Marshal.FreeHGlobal(list);
            Marshal.FreeHGlobal(handles);
            CloseHandle(ho); CloseHandle(he);
        }
    }

    // -1 still running after ms (and terminated), else the exit code.
    public static long Wait(int ms) {
        uint r = WaitForSingleObject(process, ms <= 0 ? 0xFFFFFFFF : (uint)ms);
        if (r != 0) {
            TerminateProcess(process, 1);
            WaitForSingleObject(process, 0xFFFFFFFF);
            return -1;
        }
        uint code; GetExitCodeProcess(process, out code);
        return code;
    }
}
'@
$id = [PlatrevampLaunch]::Start($Exe, $CmdArgs, $Dir, $Out, $Err)
if ($PidFile) { [IO.File]::WriteAllText($PidFile, "$id`n") }
$id
if ($WaitMs -ge 0) {
    $rc = [PlatrevampLaunch]::Wait($WaitMs)
    if ($rc -eq -1) { 'stopped' } else { $rc }
}
