# Builds faultrep.dll (local-tmp\out\<Mode>) and the checks (local-tmp\out); -Test also runs the checks.
# Release: what players get. Dev: plus the F10/F11 keys. Autotest: Dev plus the in-game self-test.
param([switch]$Test, [ValidateSet('Release', 'Dev', 'Autotest')][string]$Mode = 'Release',
      [string]$Game = 'D:\Games\Steam\steamapps\common\Tomb Raider\TombRaider.exe')
$ErrorActionPreference = 'Stop'

$root = Split-Path $PSScriptRoot
$zig = Join-Path $root 'local-tmp\tools\zig\zig.exe'
$out = Join-Path $root 'local-tmp\out'
$modeOut = Join-Path $out $Mode
if (-not (Test-Path $zig)) { throw "Zig not found at $zig (unpack the current x86_64-windows zip from ziglang.org there)" }
New-Item -ItemType Directory -Force $modeOut | Out-Null
$env:ZIG_LOCAL_CACHE_DIR = Join-Path $root 'local-tmp\tools\zig-cache'
$env:ZIG_GLOBAL_CACHE_DIR = $env:ZIG_LOCAL_CACHE_DIR

$id = Get-Date -Format 'yyyyMMdd-HHmm'
$flags = '-target', 'x86-windows-gnu', '-std=c++17', '-O2', '-s', '-Wall', '-Wextra', '-fno-exceptions', '-fno-rtti',
         "-DBUILD_ID=$id", "-I$root\src"
if ($Mode -ne 'Release') { $flags += '-DTRCOOP_DEV' }
if ($Mode -eq 'Autotest') { $flags += '-DTRCOOP_AUTOTEST' }

function Invoke-Zig($name, $arguments) {
    Write-Host "building $name"
    & $zig c++ @flags @arguments -o (Join-Path $out $name)
    if ($LASTEXITCODE) { throw "build of $name failed" }
}

$mod = Get-ChildItem "$root\src\*.cpp" | Where-Object { $Mode -eq 'Autotest' -or $_.Name -ne 'selftest.cpp' } | ForEach-Object FullName
Invoke-Zig "$Mode\faultrep.dll" (@('-shared') + $mod + @("$root\src\faultrep.def", '-lgdi32', '-luser32'))
Invoke-Zig 'link_test.exe' @("$root\tests\link_test.cpp", "$root\src\link.cpp")
Invoke-Zig 'peers_test.exe' @("$root\tests\peers_test.cpp", "$root\src\peers.cpp", "$root\src\link.cpp")
Invoke-Zig 'killlog_test.exe' @("$root\tests\killlog_test.cpp", "$root\src\killlog.cpp", "$root\src\peers.cpp", "$root\src\link.cpp")
Invoke-Zig 'capture_test.exe' @("$root\tests\capture_test.cpp", "$root\src\capture.cpp")
Invoke-Zig 'model_state_test.exe' @("$root\tests\model_state_test.cpp")
Invoke-Zig 'selftest_test.exe' @("$root\tests\selftest_test.cpp")
Invoke-Zig 'animation_test.exe' @("$root\tests\animation_test.cpp", "$root\src\animation.cpp", "$root\src\animation_capture.cpp")
Invoke-Zig 'capture_probe.exe' @("$root\tests\capture_probe.cpp", "$root\src\capture.cpp", "$root\src\game.cpp", "$root\src\animation.cpp", "$root\src\animation_capture.cpp")
Invoke-Zig 'overlay_test.exe' @("$root\tests\overlay_test.cpp", "$root\src\overlay.cpp", "$root\src\log.cpp", '-ld3d11', '-lgdi32', '-luser32')
Invoke-Zig 'dll_test.exe' @("$root\tests\dll_test.cpp", "$root\src\game.cpp", "$root\src\capture.cpp", "$root\src\models.cpp", "$root\src\log.cpp", "$root\src\link.cpp", "$root\src\peers.cpp", "$root\src\kills.cpp", "$root\src\killlog.cpp", "$root\src\animation.cpp", "$root\src\animation_capture.cpp")
Invoke-Zig "$Mode\load_test.exe" @("$root\tests\load_test.cpp", '-lfaultrep')

if ($Test) {
    & "$out\link_test.exe"
    if ($LASTEXITCODE) { throw 'link_test failed' }
    & "$out\peers_test.exe"
    if ($LASTEXITCODE) { throw 'peers_test failed' }
    & "$out\killlog_test.exe"
    if ($LASTEXITCODE) { throw 'killlog_test failed' }
    & "$out\capture_test.exe"
    if ($LASTEXITCODE) { throw 'capture_test failed' }
    & "$out\model_state_test.exe"
    if ($LASTEXITCODE) { throw 'model_state_test failed' }
    & "$out\selftest_test.exe"
    if ($LASTEXITCODE) { throw 'selftest_test failed' }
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
"built $modeOut\faultrep.dll ($Mode, $id)"
