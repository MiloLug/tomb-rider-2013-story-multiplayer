# Foreground-checked scancode input for the in-game test runner.
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
using System.Text;
public static class TrInput {
    [StructLayout(LayoutKind.Sequential)] struct KEYBDINPUT { public ushort vk, scan; public uint flags, time; public IntPtr extra; }
    [StructLayout(LayoutKind.Sequential)] struct MOUSEINPUT { public int dx, dy; public uint data, flags, time; public IntPtr extra; }
    [StructLayout(LayoutKind.Explicit)] struct INPUT {
        [FieldOffset(0)] public uint type;
        [FieldOffset(8)] public KEYBDINPUT ki;
        [FieldOffset(8)] public MOUSEINPUT mi;
    }
    [DllImport("user32.dll")] static extern uint SendInput(uint n, INPUT[] inputs, int size);
    [DllImport("user32.dll")] static extern bool PostMessage(IntPtr hwnd, uint message, IntPtr w, IntPtr l);
    public static bool PostEnter(IntPtr hwnd) { return PostMessage(hwnd, 0x100, (IntPtr)0xD, (IntPtr)0x1C0001); }
    [DllImport("user32.dll")] static extern IntPtr GetForegroundWindow();
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr hwnd, out uint pid);
    [DllImport("user32.dll")] static extern int GetWindowText(IntPtr hwnd, StringBuilder text, int max);
    [DllImport("user32.dll")] static extern bool SetForegroundWindow(IntPtr hwnd);
    [DllImport("user32.dll")] static extern bool ShowWindow(IntPtr hwnd, int command);
    [DllImport("user32.dll")] static extern void keybd_event(byte vk, byte scan, uint flags, UIntPtr extra);

    public static uint ForegroundPid() { uint pid; GetWindowThreadProcessId(GetForegroundWindow(), out pid); return pid; }
    public static string ForegroundTitle() { var s = new StringBuilder(256); GetWindowText(GetForegroundWindow(), s, 256); return s.ToString(); }

    // Windows refuses focus changes from a background process unless it just saw input. F24 counts and
    // does nothing: a lone Alt tap opens the launcher's system menu.
    public static bool Focus(IntPtr hwnd) {
        ShowWindow(hwnd, 9);
        keybd_event(0x87, 0, 0, UIntPtr.Zero);
        keybd_event(0x87, 0, 2, UIntPtr.Zero);
        return SetForegroundWindow(hwnd);
    }

    // Scancode press and release; arrows and other extended keys carry the E0 prefix.
    public static uint Tap(ushort scan, bool extended, int holdMs) {
        uint flags = 0x8 | (extended ? 0x1u : 0u);
        var down = new INPUT[1]; down[0].type = 1; down[0].ki.scan = scan; down[0].ki.flags = flags;
        var up = new INPUT[1]; up[0].type = 1; up[0].ki.scan = scan; up[0].ki.flags = flags | 0x2;
        int size = Marshal.SizeOf(typeof(INPUT));
        uint sent = SendInput(1, down, size);
        System.Threading.Thread.Sleep(holdMs);
        sent += SendInput(1, up, size);
        return sent;
    }
}
'@

$script:Keys = @{ Enter = @(0x1C, $false) }

# Best effort, up to 5 tries: brings the game's main window to the front; Send-GameKey still checks the result.
function Set-GameForeground([System.Diagnostics.Process]$Game) {
    for ($i = 0; $i -lt 5; $i++) {
        $Game.Refresh()
        if ($Game.MainWindowHandle -ne 0) { [void][TrInput]::Focus($Game.MainWindowHandle) }
        Start-Sleep -Milliseconds 300
        if ([TrInput]::ForegroundPid() -eq $Game.Id) { return }
    }
}

# Presses a key only while the foreground window belongs to $ProcessId; throws otherwise.
function Send-GameKey([int]$ProcessId, [string]$Key, [int]$HoldMs = 80) {
    $fg = [TrInput]::ForegroundPid()
    if ($fg -ne $ProcessId) { throw "foreground lost: '$([TrInput]::ForegroundTitle())' (pid $fg) is not the game (pid $ProcessId)" }
    $sent = [TrInput]::Tap($script:Keys[$Key][0], $script:Keys[$Key][1], $HoldMs)
    if ($sent -ne 2) { throw "SendInput accepted $sent of 2 events (blocked by a higher-privilege window?)" }
}
