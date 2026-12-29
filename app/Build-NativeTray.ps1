param([string]$Output)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$compiler = Join-Path $root 'app\toolchain\zig-x86_64-windows-0.15.2\zig.exe'
if (!(Test-Path -LiteralPath $compiler)) { throw 'Portable Zig 0.15.2 is missing; see app/README.md.' }
if (!$Output) { $Output = Join-Path $root 'LLM Server.exe' }
$Output = [IO.Path]::GetFullPath($Output)
$build = Join-Path $root 'app\build'
New-Item -ItemType Directory -Path $build -Force | Out-Null
$previousCache = $env:ZIG_GLOBAL_CACHE_DIR
$env:ZIG_GLOBAL_CACHE_DIR = Join-Path $build 'zig-cache'
Push-Location (Join-Path $root 'app')
try {
    & $compiler rc /fo build/app.res app.rc
    if ($LASTEXITCODE -ne 0) { throw 'Resource compilation failed.' }
    & $compiler c++ -std=c++17 -Os -DNDEBUG -target x86_64-windows-gnu -municode main.cpp build/app.res '-Wl,--subsystem,windows' -o $Output -lwinhttp -lws2_32 -lshell32 -lole32 -luuid -ladvapi32 -lgdi32 -s
    if ($LASTEXITCODE -ne 0) { throw 'Native tray compilation failed.' }
    Write-Output "Built $Output"
} finally {
    Pop-Location
    $env:ZIG_GLOBAL_CACHE_DIR = $previousCache
}
