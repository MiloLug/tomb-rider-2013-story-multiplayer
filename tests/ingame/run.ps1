# In-game self-test: builds the Autotest DLL, starts the game through Steam, waits for trcoop-selftest.txt.
# A running TombRaider.exe is ended first (unsaved progress is lost). Afterwards the previous non-Autotest DLL (else the Release build) is put back.
# Exit: 0 pass; 1 fail, or the game vanished after a step was logged; 2 timeout, skip, foreground lost,
# or the game vanished before the test started.
param(
    [string]$GameDir = 'D:\Games\Steam\steamapps\common\Tomb Raider',
    [int]$TimeoutSec = 420,
    [int]$Slot = 0,   # save slot to continue from; 0 picks the least complete save
    [switch]$CopySlot1, # continue from a copy of the player's save, which is in slot 2 only for this run
    [switch]$GoOn, # slot 2 as the last run left it, not as at the start of the tests
    [int]$Scene = -1, # scene of the level to play in the scene steps; -1 leaves the choice to the test
    [string]$Level = 'mountain_climb', # the save's level, to know which level pieces its scenes were made for
    [int]$Seed = 0,   # of the random choices; 0 takes a new one
    [ValidateSet('basic', 'moves', 'scene')][string]$Set = 'basic',
    [string]$Script, # a file of tests/ingame/scripts to play instead of a set
    [switch]$Foreground, # the old way: the game takes the focus and the test waits while it has none
    [switch]$NoBuild
)
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path $PSScriptRoot)
. "$PSScriptRoot\input.ps1"
. "$PSScriptRoot\saves.ps1"

$stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
$runDir = Join-Path $root "local-tmp\runs\$stamp"
$backupDir = Join-Path $root "local-tmp\backups\runs\$stamp"
$dllOut = Join-Path $root 'local-tmp\out\Autotest\faultrep.dll'
$logFile = Join-Path $GameDir 'trcoop.log'
$resultFile = Join-Path $GameDir 'trcoop-selftest.txt'
$bonesFile = Join-Path $GameDir 'trcoop-selftest-bones.csv'
# The player's own save, and the one tests start from. Both are copied there by hand, once.
$playersSave = Join-Path $root 'local-tmp\backups\slot1-keep'
$testSave = Join-Path $root 'local-tmp\backups\slot2-start'
# There while a run may have changed the saves, with the latest time it could and the run's backup; it stays when run.ps1 is killed.
$unfinished = Join-Path $root 'local-tmp\backups\run-unfinished'
$code = 2
$game = $null
$played = $Set
if ($Script) { $Script = (Resolve-Path $Script).Path; $played = 'script' }
$autotestInstalled = $false
$slot2Changed = $false
$started = $null
$previousDll = $null
if ($CopySlot1 -and $GoOn) { throw '-CopySlot1 and -GoOn both name what is in slot 2' }
if ($CopySlot1 -or $GoOn) { $Slot = 2 }
$mayWrite = '^\s*(save|save-part|level|story|watch|may-leave|node-in|node-out)\b'

function Say($text) { Write-Host ("{0:HH:mm:ss} {1}" -f (Get-Date), $text) }

# One step of putting things back: its error is told and raises the exit code, and the next step still runs.
function Step($name, [scriptblock]$do) {
    try { & $do } catch { Say "$name failed: $($_.Exception.Message)"; $script:code = 2; $script:stepFailed = $true }
}

function Get-SaveDir {
    $steam = (Get-ItemProperty 'HKCU:\Software\Valve\Steam').SteamPath
    Get-ChildItem "$steam\userdata\*\203160\remote" -Directory -ErrorAction SilentlyContinue |
        Sort-Object LastWriteTime -Descending | Select-Object -First 1
}

# Steam ids are personal data; runs/ is local but its files get shared in bug reports.
function Save-Redacted($from, $to) {
    if (Test-Path $from) { (Get-Content $from -Raw) -replace '7656119\d{10}', '<steamid>' | Set-Content $to -NoNewline }
}

function Restore-PlayersSave {
    if ($saveDir) { foreach ($name in Restore-Saves $playersSave $saveDir.FullName) { Say "PUT BACK the player's $name, a run had changed it" } }
}

function Restore-Slot2 { if (-not $GoOn) { Restore-Saves $testSave $saveDir.FullName | Out-Null } }

function Read-Result {
    if (-not (Test-Path $resultFile)) { return $null }
    try { Get-Content $resultFile -Raw -ErrorAction Stop } catch { $null }
}

$saveDir = Get-SaveDir
try {
    if ($CopySlot1 -and -not $saveDir) { throw 'no save folder of the game found' }
    if ($Script -and $Slot -lt 2 -and (Select-String -Path $Script -Pattern $mayWrite -Quiet)) { throw 'this script can save, and slot 1 is the player''s own: name another with -Slot' }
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
    Remove-Item $logFile, $resultFile, $bonesFile -ErrorAction SilentlyContinue
    if ((Test-Path $logFile) -or (Test-Path $resultFile)) { throw 'could not delete the old log or result' }
    $installed = Join-Path $GameDir 'faultrep.dll'
    $previousDll = Join-Path $runDir 'previous-faultrep.dll'
    if ((Test-Path $installed) -and (Get-Content $installed -Raw -Encoding Latin1) -notmatch 'selftest: menu: ') {
        Copy-Item $installed $previousDll
    }
    $autotestInstalled = $true
    Copy-Item $dllOut $installed -Force
    if (-not $Seed) { $Seed = Get-Random -Minimum 1 -Maximum 1000000 }
    $shotsDir = Join-Path $runDir 'shots'
    New-Item -ItemType Directory -Force $shotsDir | Out-Null
    # The level pieces every scene of the levels in this run was made for.
    $levels = @($Level) + @(if ($Script) { Select-String -Path $Script -Pattern '^\s*(?:level|story)\s+(\w+)' | ForEach-Object { $_.Matches[0].Groups[1].Value } })
    $pieces = foreach ($name in $levels | Select-Object -Unique) {
        & python (Join-Path $root 'tools\scene_layers.py') $GameDir $name --level --mask
        if ($LASTEXITCODE) { throw "could not read the level pieces of the scenes of $name" }
    }
    Set-Content (Join-Path $GameDir 'trcoop-selftest-pieces.txt') $pieces
    # How to come to each scene in the state of the story, for the scripts that ask for one.
    $storyFile = Join-Path $GameDir 'trcoop-selftest-story.txt'
    if ($Script -and (Select-String -Path $Script -Pattern '^\s*(story\s|level\s+\w+\s+\d)' -Quiet)) {
        $story = & python (Join-Path $root 'tools\scene_story.py') $GameDir @($levels | Select-Object -Unique)
        if ($LASTEXITCODE) { throw 'could not read how the scenes are reached' }
        Set-Content $storyFile $story
    } else { Remove-Item -LiteralPath $storyFile -ErrorAction SilentlyContinue }
    Set-Content (Join-Path $GameDir 'trcoop-selftest-options.txt') "slot=$Slot`nscene=$Scene`nseed=$Seed`nset=$played`nshots=$shotsDir`nbackground=$(if ($Foreground) { 0 } else { 1 })`n" -NoNewline

    if ($Script) { Copy-Item $Script (Join-Path $GameDir 'trcoop-selftest-script.txt') }

    # The DLL continues from the least complete save, which sets the profile's current slot: keep a copy.
    if ($saveDir) {
        $killed = if (Test-Path $unfinished) { Get-Content $unfinished | Select-Object -Skip 1 }
        if ($killed) { foreach ($name in Restore-Others (Join-Path $killed 'remote') $saveDir.FullName $unfinished) { Say "$name is as before the run that was killed" } }
        New-Item -ItemType Directory -Force $backupDir | Out-Null
        Copy-Item $saveDir.FullName (Join-Path $backupDir 'remote') -Recurse
        Copy-Item (Join-Path $saveDir.Parent.FullName 'remotecache.vdf') $backupDir
        Say "saves backed up to $backupDir"
        if (Compare-Saves $playersSave $saveDir.FullName) {
            if (-not (Test-RunWrote (Join-Path $saveDir.FullName 'save1.dat') $unfinished)) {
                throw "the player's save is not the kept one, and no run changed it: copy the new one to $playersSave first"
            }
            Restore-PlayersSave
        }
        if (-not $GoOn) { foreach ($name in Restore-Saves $testSave $saveDir.FullName) { Say "$name is as at the start of the tests" } }
    }
    Set-Content $unfinished (Get-Date).AddSeconds($TimeoutSec + 120).ToString('o'), $backupDir
    if ($CopySlot1) {
        $slot2Changed = $true
        Set-SaveCopy $playersSave $testSave $saveDir.FullName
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
            if ($Foreground) { Set-GameForeground $game; Send-GameKey $game.Id Enter }
            elseif ($game.MainWindowHandle -ne 0) { [void][TrInput]::PostEnter($game.MainWindowHandle) }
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
    # First what the player must get back, then what is only kept of the run.
    Step 'ending the game' {
        foreach ($seconds in 120, 60) {
            if (-not $game -or $game.HasExited) { break }
            Stop-Process -InputObject $game -Force -ErrorAction SilentlyContinue
            $game.WaitForExit($seconds * 1000) | Out-Null
        }
        if ($game -and -not $game.HasExited) { throw "pid $($game.Id) still runs" }
    }
    $running = $game -and -not $game.HasExited
    $stepFailed = $false
    if ($game -and -not $running) {
        Step "putting back the player's save" { Restore-PlayersSave }
        Step 'putting back the progress of all slots' { foreach ($name in Restore-Others (Join-Path $backupDir 'remote') $saveDir.FullName $unfinished) { Say "$name is as before the run" } }
    }
    if (($slot2Changed -or $started) -and -not $running) {
        Step 'putting back slot 2' { Restore-Slot2 }
        if (-not $stepFailed) { Step 'removing run-unfinished' { Remove-Item -LiteralPath $unfinished } }
    }
    # The Autotest DLL replays kills and presses Continue on every game start: never leave it installed.
    if ($autotestInstalled) {
        Step 'putting back the DLL' {
            if ($running) { throw 'the game still runs, the Autotest DLL stays installed' }
            $release = Join-Path $root 'local-tmp\out\Release\faultrep.dll'
            $restore = if ($previousDll -and (Test-Path $previousDll)) { $previousDll } elseif (Test-Path $release) { $release }
            if (-not $restore) { throw 'there is no DLL to put back, the Autotest DLL stays installed' }
            # After a crash the error reporter keeps the DLL open for some seconds.
            for ($i = 1; ; $i++) {
                try { Copy-Item $restore $installed -Force; break }
                catch { if ($i -eq 30) { throw "the Autotest DLL stays installed: $($_.Exception.Message)" }; Start-Sleep 1 }
            }
            Say "restored $restore"
        }
    }

    if (Test-Path $runDir) {
        Step 'copying the log' { Save-Redacted $logFile (Join-Path $runDir 'trcoop.log') }
        Step 'converting the pictures' {
            Add-Type -AssemblyName System.Drawing
            foreach ($shot in Get-ChildItem (Join-Path $runDir 'shots') -Filter *.bmp -ErrorAction SilentlyContinue) {
                $picture = $null
                try {
                    $picture = [Drawing.Image]::FromFile($shot.FullName)
                    $picture.Save([IO.Path]::ChangeExtension($shot.FullName, 'jpg'), [Drawing.Imaging.ImageFormat]::Jpeg)
                    $picture.Dispose()
                    Remove-Item -LiteralPath $shot.FullName
                } catch { Say "picture $($shot.Name) not converted: $($_.Exception.Message)" }
            }
        }
        Step 'copying the result' { Save-Redacted $resultFile (Join-Path $runDir 'trcoop-selftest.txt') }
        Step 'comparing the bones' {
            if (-not (Test-Path $bonesFile)) { return }
            $bones = Join-Path $runDir 'bones.csv'
            Copy-Item $bonesFile $bones
            if (-not (Select-String -Path $bones -Pattern '^scene,' -Quiet)) { return }
            $report = & python (Join-Path $root 'tools\scene_compare.py') $GameDir $bones 2>&1
            $compared = $LASTEXITCODE
            $report | Set-Content (Join-Path $runDir 'bones.txt')
            Say "scene bones: $($report | Select-Object -Last 1)"
            if ($compared) {
                if ($script:code -eq 0) { $script:code = 1 }
                Add-Content (Join-Path $runDir 'trcoop-selftest.txt') "BONES FAIL $($report | Select-Object -Last 1)"
            }
        }
        foreach ($place in $GameDir, "$env:LOCALAPPDATA\CrashDumps") {
            Step 'copying the dumps' {
                Get-ChildItem $place -Filter 'TombRaider*.dmp' -ErrorAction SilentlyContinue |
                    Where-Object { $started -and $_.LastWriteTime -gt $started } | Copy-Item -Destination $runDir
            }
        }
    }
    if ($autotestInstalled) {
        Remove-Item (Join-Path $GameDir 'trcoop-selftest-options.txt'), (Join-Path $GameDir 'trcoop-selftest-script.txt'), (Join-Path $GameDir 'trcoop-selftest-pieces.txt'), (Join-Path $GameDir 'trcoop-selftest-story.txt'), $bonesFile -ErrorAction SilentlyContinue
    }
    Say "exit $code, artifacts in $runDir"
}
exit $code
