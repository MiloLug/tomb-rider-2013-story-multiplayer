# In-game self-test: builds the Autotest DLL, starts the game through Steam, waits for trcoop-selftest.txt.
# A running TombRaider.exe is ended first (unsaved progress is lost). Afterwards the previous non-Autotest DLL (else the Release build) is put back.
# Exit: 0 pass; 1 fail, or the game vanished after a step was logged; 2 timeout, skip, foreground lost,
# or the game vanished before the test started.
param(
    [string]$GameDir = 'D:\Games\Steam\steamapps\common\Tomb Raider',
    [int]$TimeoutSec = 240,
    [int]$Slot = 0,   # save slot to continue from; 0 picks the least complete save
    [switch]$NoBuild
)
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path $PSScriptRoot)
. "$PSScriptRoot\input.ps1"

$stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
$runDir = Join-Path $root "local-tmp\runs\$stamp"
$backupDir = Join-Path $root "local-tmp\backups\runs\$stamp"
$dllOut = Join-Path $root 'local-tmp\out\Autotest\faultrep.dll'
$logFile = Join-Path $GameDir 'trcoop.log'
$resultFile = Join-Path $GameDir 'trcoop-selftest.txt'
$code = 2
$game = $null
$autotestInstalled = $false

function Say($text) { Write-Host ("{0:HH:mm:ss} {1}" -f (Get-Date), $text) }

function Get-SaveDir {
    $steam = (Get-ItemProperty 'HKCU:\Software\Valve\Steam').SteamPath
    Get-ChildItem "$steam\userdata\*\203160\remote" -Directory -ErrorAction SilentlyContinue |
        Sort-Object LastWriteTime -Descending | Select-Object -First 1
}

# Steam ids are personal data; runs/ is local but its files get shared in bug reports.
function Save-Redacted($from, $to) {
    if (Test-Path $from) { (Get-Content $from -Raw) -replace '7656119\d{10}', '<steamid>' | Set-Content $to -NoNewline }
}

function Read-Result {
    if (-not (Test-Path $resultFile)) { return $null }
    try { Get-Content $resultFile -Raw -ErrorAction Stop } catch { $null }
}

try {
    $old = @(Get-Process TombRaider -ErrorAction SilentlyContinue)
    if ($old) {
        Say "ending the running game (pid $($old.Id -join ', '))"
        $old | Stop-Process -Force
        foreach ($p in $old) { if (-not $p.WaitForExit(20000)) { throw "pid $($p.Id) did not exit" } }
        Start-Sleep 5   # Steam notices the exit and syncs cloud saves
    }

    if (-not $NoBuild) {
        $built = & pwsh -NoProfile -File (Join-Path $root 'tools\build.ps1') -Mode Autotest | Select-Object -Last 1
        if ($LASTEXITCODE) { throw 'build failed' }
        Say $built
    }
    if ((Get-Content $dllOut -Raw -Encoding Latin1) -notmatch 'selftest: menu: ') { throw "$dllOut is not an Autotest build" }
    $expectedId = [regex]::Match("$built", '\(Autotest, (\d{8}-\d{4})\)').Groups[1].Value

    New-Item -ItemType Directory -Force $runDir | Out-Null
    Remove-Item $logFile, $resultFile -ErrorAction SilentlyContinue
    if ((Test-Path $logFile) -or (Test-Path $resultFile)) { throw 'could not delete the old log or result' }
    $installed = Join-Path $GameDir 'faultrep.dll'
    $previousDll = Join-Path $runDir 'previous-faultrep.dll'
    if ((Test-Path $installed) -and (Get-Content $installed -Raw -Encoding Latin1) -notmatch 'selftest: menu: ') {
        Copy-Item $installed $previousDll
    }
    Copy-Item $dllOut (Join-Path $GameDir 'faultrep.dll') -Force
    $autotestInstalled = $true
    $slotFile = Join-Path $GameDir 'trcoop-selftest-slot.txt'
    if ($Slot) { Set-Content $slotFile "$Slot" -NoNewline } else { Remove-Item $slotFile -ErrorAction SilentlyContinue }

    # The DLL continues from the least complete save, which sets the profile's current slot: keep a copy.
    $saveDir = Get-SaveDir
    if ($saveDir) {
        New-Item -ItemType Directory -Force $backupDir | Out-Null
        Copy-Item $saveDir.FullName (Join-Path $backupDir 'remote') -Recurse
        Copy-Item (Join-Path $saveDir.Parent.FullName 'remotecache.vdf') $backupDir
        Say "saves backed up to $backupDir"
    }

    $started = Get-Date
    Start-Process 'steam://rungameid/203160'
    for ($i = 0; $i -lt 60 -and -not $game; $i++) { Start-Sleep 1; $game = Get-Process TombRaider -ErrorAction SilentlyContinue | Select-Object -First 1 }
    if (-not $game) { throw 'the game did not start' }
    Say "game pid $($game.Id)"

    # The launcher window comes first; the DLL ticks only after "Играть" is pressed.
    for ($i = 0; $i -lt 60 -and -not (Test-Path $logFile); $i++) { Start-Sleep 1 }
    Start-Sleep 3
    $pressed = 0
    $deadline = (Get-Date).AddSeconds($TimeoutSec)
    $final = $null
    while ((Get-Date) -lt $deadline) {
        $game.Refresh()
        $text = Read-Result
        if ($text -match 'RESULT (PASS|FAIL|SKIP)') { $final = $text; break }
        if ($game.HasExited) { break }
        $log = if (Test-Path $logFile) { Get-Content $logFile -Raw } else { '' }
        if ($log -notmatch 'tick: first' -and $pressed -lt 3 -and ((Get-Date) - $started).TotalSeconds -gt (10 + 15 * $pressed)) {
            Set-GameForeground $game
            Send-GameKey $game.Id Enter
            $pressed++
            Say "launcher: Enter ($pressed)"
        }
        Start-Sleep 2
    }
    if (-not $final -and $game.HasExited) { $final = Read-Result }

    if (-not $final) { Say 'timeout: no result'; $code = 2 }
    else {
        $idLine = [regex]::Match($final, 'build (\S+)').Groups[1].Value
        if ($expectedId -and $idLine -ne $expectedId) { Say "stale result: build $idLine, expected $expectedId"; $code = 2 }
        elseif ($final -match 'RESULT PASS') { $code = 0 }
        elseif ($final -match 'RESULT FAIL') { $code = 1 }
        elseif ($final -match 'RESULT SKIP') { $code = 2 }
        elseif ($final -match 'STEP ') { $code = 1 }
        else { $code = 2 }
    }
    if ($final) { Say ($final.TrimEnd() -split "`r?`n" | Select-Object -Last 8 | Out-String).TrimEnd() }
}
catch {
    Say "aborted: $($_.Exception.Message)"
    $code = 2
}
finally {
    if (Test-Path $runDir) {
        Save-Redacted $logFile (Join-Path $runDir 'trcoop.log')
        Save-Redacted $resultFile (Join-Path $runDir 'trcoop-selftest.txt')
        foreach ($place in $GameDir, "$env:LOCALAPPDATA\CrashDumps") {
            try {
                Get-ChildItem $place -Filter 'TombRaider*.dmp' -ErrorAction SilentlyContinue |
                    Where-Object { $started -and $_.LastWriteTime -gt $started } | Copy-Item -Destination $runDir
            } catch { Say "dump copy failed: $($_.Exception.Message)" }
        }
    }
    if ($game -and -not $game.HasExited) {
        Stop-Process -Id $game.Id -ErrorAction SilentlyContinue
        $game.WaitForExit(15000) | Out-Null
    }
    # The Autotest DLL replays kills and presses Continue on every game start: never leave it installed.
    if ($autotestInstalled) {
        Remove-Item (Join-Path $GameDir 'trcoop-selftest-slot.txt') -ErrorAction SilentlyContinue
        $release = Join-Path $root 'local-tmp\out\Release\faultrep.dll'
        $restore = if ($previousDll -and (Test-Path $previousDll)) { $previousDll } elseif (Test-Path $release) { $release }
        if ($restore -and $game -and -not $game.HasExited) { Say 'game still running; the Autotest DLL stays installed' }
        elseif ($restore) { try { Copy-Item $restore (Join-Path $GameDir 'faultrep.dll') -Force; Say "restored $restore" } catch { Say "restore failed: $($_.Exception.Message)" } }
    }
    Say "exit $code, artifacts in $runDir"
}
exit $code
