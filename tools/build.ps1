# Builds faultrep.dll (local-tmp\out\<Mode>) and the checks (local-tmp\out); -Test also runs the checks.
# Release: what players get. Dev: plus the F4/F10/F11 keys. Autotest: Dev plus the in-game self-test.
param([switch]$Test, [ValidateSet('Release', 'Dev', 'Autotest')][string]$Mode = 'Release',
      [string]$Game = 'D:\Games\Steam\steamapps\common\Tomb Raider\TombRaider.exe',
      [string]$BuildId = (Get-Date -Format 'yyyyMMdd-HHmm'))
$ErrorActionPreference = 'Stop'

$root = Split-Path $PSScriptRoot
$zig = Join-Path $root 'local-tmp\tools\zig\zig.exe'
$out = Join-Path $root 'local-tmp\out'
$modeOut = Join-Path $out $Mode
if (-not (Test-Path $zig)) { throw "Zig not found at $zig (unpack the current x86_64-windows zip from ziglang.org there)" }
New-Item -ItemType Directory -Force $modeOut | Out-Null
$env:ZIG_LOCAL_CACHE_DIR = Join-Path $root 'local-tmp\tools\zig-cache'
$env:ZIG_GLOBAL_CACHE_DIR = $env:ZIG_LOCAL_CACHE_DIR

$flags = '-target', 'x86-windows-gnu', '-std=c++17', '-O2', '-s', '-Wall', '-Wextra', '-fno-exceptions', '-fno-rtti',
         "-I$root\src"
if ($Mode -ne 'Release') { $flags += '-DTRCOOP_DEV' }
if ($Mode -eq 'Autotest') { $flags += '-DTRCOOP_AUTOTEST' }

# Who may include what in src/; see CLAUDE.md.
$allowed = @{
    core = 'core'; platform = 'core', 'platform'; engine = 'core', 'engine', 'platform/log.h'
    features = 'core', 'engine', 'features', 'platform/log.h'; app = 'core', 'engine', 'features', 'platform', 'app'
    selftest = 'core', 'engine', 'features', 'platform', 'app', 'selftest'
}
$wrong = foreach ($file in Get-ChildItem "$root\src" -Recurse -Include *.cpp, *.h) {
    $folder = $file.Directory.Name
    $open = [System.Collections.Generic.Stack[string]]::new()
    $number = 0
    foreach ($line in Get-Content $file) {
        ++$number
        $at = "$folder/$($file.Name) line ${number}: $line"
        if ($line -match '^\s*#\s*if') { $open.Push($line.Trim()) }
        elseif ($line -match '^\s*#\s*(else|elif)') { $null = $open.Pop(); $open.Push('else') }
        elseif ($line -match '^\s*#\s*endif') { $null = $open.Pop() }
        elseif ($line -match '^\s*#\s*include\s*<windows\.h>' -and $folder -eq 'core') { $at }
        elseif ($line -match '^\s*#\s*include\s*"([^"]+)"') {
            $path = $Matches[1]
            $fits = $path -in $allowed[$folder] -or ($path.Contains('/') -and $path.Split('/')[0] -in $allowed[$folder])
            if (-not $fits -and -not ($path -like 'selftest/*' -and $open.Contains('#ifdef TRCOOP_AUTOTEST'))) { $at }
        }
    }
}
if ($wrong) { throw "not allowed by the folder rules:`n$($wrong -join "`n")" }

$targets = [System.Collections.Generic.List[object]]::new()
function Add-Target($name, $arguments) { $targets.Add(@{ name = $name; arguments = @($arguments) }) }

$mod = Get-ChildItem "$root\src" -Recurse -Filter *.cpp | Where-Object { $Mode -eq 'Autotest' -or $_.Directory.Name -ne 'selftest' } |
    Sort-Object Name | ForEach-Object FullName
Add-Target "$Mode\faultrep.dll" (@('-shared', "-DBUILD_ID=$BuildId") + $mod + @("$root\src\app\faultrep.def", '-lgdi32', '-luser32'))
Add-Target 'link_test.exe' @("$root\tests\link_test.cpp", "$root\src\core\link.cpp")
Add-Target 'peers_test.exe' @("$root\tests\peers_test.cpp", "$root\src\core\scene.cpp", "$root\src\core\world.cpp", "$root\src\core\peers.cpp", "$root\src\core\link.cpp")
Add-Target 'world_test.exe' @("$root\tests\world_test.cpp", "$root\src\core\world.cpp", "$root\src\core\peers.cpp", "$root\src\core\link.cpp")
Add-Target 'scene_fit_test.exe' @("$root\tests\scene_fit_test.cpp", "$root\src\core\scene_fit.cpp")
Add-Target 'gifts_test.exe' @("$root\tests\gifts_test.cpp", "$root\src\core\gifts.cpp")
Add-Target 'scene_test.exe' @("$root\tests\scene_test.cpp", "$root\src\core\scene.cpp", "$root\src\core\world.cpp", "$root\src\core\peers.cpp", "$root\src\core\link.cpp")
Add-Target 'soak_test.exe' @("$root\tests\soak_test.cpp", "$root\src\core\scene.cpp", "$root\src\core\world.cpp", "$root\src\core\peers.cpp", "$root\src\core\link.cpp")
Add-Target 'capture_test.exe' @("$root\tests\capture_test.cpp", "$root\src\core\capture.cpp")
Add-Target 'model_state_test.exe' @("$root\tests\model_state_test.cpp")
Add-Target 'costume_test.exe' @("$root\tests\costume_test.cpp")
Add-Target 'mesh_users_test.exe' @("$root\tests\mesh_users_test.cpp")
Add-Target 'selftest_test.exe' @("$root\tests\selftest_test.cpp")
Add-Target 'track_test.exe' @("$root\tests\track_test.cpp")
Add-Target 'script_test.exe' @("$root\tests\script_test.cpp", "$root\src\selftest\script.cpp")
Add-Target 'animation_test.exe' @("$root\tests\animation_test.cpp", "$root\src\core\animation.cpp", "$root\src\core\animation_capture.cpp")
Add-Target 'capture_probe.exe' @("$root\tests\capture_probe.cpp", "$root\src\core\capture.cpp", "$root\src\engine\game.cpp", "$root\src\engine\engine.cpp", "$root\src\core\animation.cpp", "$root\src\core\animation_capture.cpp")
Add-Target 'overlay_test.exe' @("$root\tests\overlay_test.cpp", "$root\src\platform\overlay.cpp", "$root\src\platform\log.cpp", '-ld3d11', '-lgdi32', '-luser32')
Add-Target 'dll_test.exe' (@("$root\tests\dll_test.cpp", "$root\src\platform\log.cpp") +
    (Get-ChildItem "$root\src\core\*.cpp", "$root\src\engine\*.cpp", "$root\src\features\*.cpp" | ForEach-Object FullName))

# load_test links the import library that the DLL build writes, so it comes last.
$failed = $targets | ForEach-Object -ThrottleLimit 5 -Parallel {
    $name = $_.name
    $output = & $using:zig c++ @using:flags @($_.arguments) -o (Join-Path $using:out $name) 2>&1
    if ($output) { $output | ForEach-Object { Write-Host "$_" } }
    if ($LASTEXITCODE) { $name }
}
if ($failed) { throw "build failed: $($failed -join ', ')" }
& $zig c++ @flags "$root\tests\load_test.cpp" '-lfaultrep' -o "$modeOut\load_test.exe"
if ($LASTEXITCODE) { throw 'build failed: load_test.exe' }

# Test code must not reach players.
if ($Mode -ne 'Autotest') {
    $bytes = [IO.File]::ReadAllBytes("$modeOut\faultrep.dll")
    $text = [Text.Encoding]::Latin1.GetString($bytes).Replace("`0", '')
    $words = @('selftest', 'sharedtest', 'simpeer', 'sceneprobe', 'simulated', 'background:') + $(if ($Mode -eq 'Release') { 'preview' })
    $found = $words | Where-Object { $text.Contains($_, 'OrdinalIgnoreCase') }
    if ($found) { throw "test code in the $Mode DLL: $($found -join ', ')" }
}

if ($Test) {
    & "$out\link_test.exe"
    if ($LASTEXITCODE) { throw 'link_test failed' }
    & "$out\peers_test.exe"
    if ($LASTEXITCODE) { throw 'peers_test failed' }
    & "$out\world_test.exe"
    if ($LASTEXITCODE) { throw 'world_test failed' }
    & "$out\scene_test.exe"
    if ($LASTEXITCODE) { throw 'scene_test failed' }
    & "$out\scene_fit_test.exe"
    if ($LASTEXITCODE) { throw 'scene_fit_test failed' }
    & "$out\gifts_test.exe"
    if ($LASTEXITCODE) { throw 'gifts_test failed' }
    & "$out\soak_test.exe"
    if ($LASTEXITCODE) { throw 'soak_test failed' }
    & "$out\capture_test.exe"
    if ($LASTEXITCODE) { throw 'capture_test failed' }
    & "$out\model_state_test.exe"
    if ($LASTEXITCODE) { throw 'model_state_test failed' }
    & "$out\costume_test.exe"
    if ($LASTEXITCODE) { throw 'costume_test failed' }
    & "$out\mesh_users_test.exe"
    if ($LASTEXITCODE) { throw 'mesh_users_test failed' }
    & "$out\selftest_test.exe"
    if ($LASTEXITCODE) { throw 'selftest_test failed' }
    & "$out\track_test.exe"
    if ($LASTEXITCODE) { throw 'track_test failed' }
    & python "$root\tests\scene_story_test.py"
    if ($LASTEXITCODE) { throw 'scene_story_test failed' }
    & "$out\script_test.exe"
    if ($LASTEXITCODE) { throw 'script_test failed' }
    & "$out\animation_test.exe"
    if ($LASTEXITCODE) { throw 'animation_test failed' }
    & "$out\overlay_test.exe"
    if ($LASTEXITCODE) { throw 'overlay_test failed' }
    & "$out\dll_test.exe" "$modeOut\faultrep.dll" $Game
    if ($LASTEXITCODE) { throw 'dll_test failed' }
    # This layer loads AcGenral, the shim Windows applies to the game.
    $env:__COMPAT_LAYER = '256Color'
    & "$modeOut\load_test.exe"
    $code = $LASTEXITCODE
    Remove-Item Env:__COMPAT_LAYER
    if ($code) { throw 'load_test failed' }
}
"built $modeOut\faultrep.dll ($Mode, $BuildId)"
