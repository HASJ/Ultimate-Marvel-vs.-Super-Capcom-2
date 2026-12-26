<#
.SYNOPSIS
  Makes a worktree ready: builds tools/c and the port, and installs into ports/build-dist, from nothing.

.DESCRIPTION
  A new worktree has none of what git leaves out: the build folders, SDL3 (ports/build-deps) and the game's disc data
  (ports/build-dist/disc). In this order it

    builds   tools/c, as the install needs its programs (sign_patch_manifest, char_dat_build, state_list_check)
    builds   the port, with the SDL3 of this checkout's ports/build-deps or else of the main checkout's
    copies   the disc data of the main checkout, 632 MB, when there is none here: a copy, as the install writes the
             characters' data into it
    installs the port into ports/build-dist

  It can be run again: what is there is kept, and only what changed is built. A step that fails stops it with exit code 1.

.PARAMETER Root
  The checkout to make ready; by default the one this script lies in.
.PARAMETER NoDisc
  Copy no disc data: enough to build, but nothing that starts the game can run.
#>
param(
    [string]$Root = (Join-Path $PSScriptRoot '../..'),
    [switch]$NoDisc
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

function Invoke-Step([string]$What, [string]$Exe, [string[]]$Arguments) {
    Write-Host "== $What"
    & $Exe @Arguments
    if ($LASTEXITCODE -ne 0) { throw "$What failed with exit code $LASTEXITCODE" }
}

$Root = (Resolve-Path -LiteralPath $Root).Path
$common = & git -C $Root rev-parse --path-format=absolute --git-common-dir
if ($LASTEXITCODE -ne 0) { throw "$Root is no git checkout" }
$main = Split-Path -Parent $common                              # the git folder of every worktree lies in the main checkout

$gcc = 'C:/msys64/mingw32/bin/gcc.exe'
if (-not (Test-Path -LiteralPath $gcc)) { throw "no compiler at ${gcc}: install MSYS2's mingw32 (ports/README.md)" }
$env:PATH = 'C:\msys64\mingw32\bin;' + $env:PATH

$tools = Join-Path $Root 'tools/c'
$toolsBuild = Join-Path $tools 'build'
if (-not (Test-Path -LiteralPath (Join-Path $toolsBuild 'build.ninja'))) {
    Invoke-Step 'configure tools/c' 'cmake' @('-G', 'Ninja', '-S', $tools, '-B', $toolsBuild, "-DCMAKE_C_COMPILER=$gcc")
}
Invoke-Step 'build tools/c' 'cmake' @('--build', $toolsBuild)

$ports = Join-Path $Root 'ports'
$build = Join-Path $ports 'build'
if (-not (Test-Path -LiteralPath (Join-Path $build 'build.ninja'))) {
    $configure = @('-G', 'Ninja', '-S', $ports, '-B', $build, "-DCMAKE_C_COMPILER=$gcc", '-DCMAKE_CXX_COMPILER=C:/msys64/mingw32/bin/g++.exe')
    $sdl = foreach ($from in $Root, $main) {
        Get-ChildItem -Path (Join-Path ([WildcardPattern]::Escape($from)) 'ports/build-deps/SDL3-*/i686-w64-mingw32') -Directory -ErrorAction SilentlyContinue |
            Sort-Object { [version]($_.Parent.Name -replace '^SDL3-', '') } -Descending
    }
    $sdl = @($sdl)
    if ($sdl.Count) { $configure += "-DCMAKE_PREFIX_PATH=$($sdl[0].FullName.Replace('\', '/'))" }
    else { Write-Host "no SDL3 in ports/build-deps here or in ${main}: MSYS2's own is tried" }
    Invoke-Step 'configure the port' 'cmake' $configure
}
Invoke-Step 'build the port' 'cmake' @('--build', $build)

$dist = Join-Path $ports 'build-dist'
$disc = Join-Path $dist 'disc'
if (-not $NoDisc -and -not (Test-Path -LiteralPath $disc)) {
    $from = Join-Path $main 'ports/build-dist/disc'
    if (-not (Test-Path -LiteralPath $from)) { throw "no disc data in ${main}: put the game's files in $disc (ports/README.md), or give -NoDisc" }
    Write-Host "== copy the disc data from $from"
    $half = Join-Path $dist 'disc.part'                         # renamed when whole, so that a copy cut off is not taken for one
    if (Test-Path -LiteralPath $half) { Remove-Item -LiteralPath $half -Recurse -Force }
    $null = New-Item -ItemType Directory -Force $dist
    Copy-Item -LiteralPath $from -Destination $half -Recurse
    Rename-Item -LiteralPath $half -NewName 'disc'
}
Invoke-Step 'install the port' 'cmake' @('--install', $build, '--prefix', $dist)
Write-Host "ready: $dist"
