# Build the best-deck mod (and optionally test / install it).
#   .\build.ps1            build best-deck*.o next to this script
#   .\build.ps1 -Test      also compile and run test\harness.c (fake cards, no game needed;
#                          checks the score against the game's own Fusion_Plan / Fusion_Step)
#   .\build.ps1 -Install   also copy mod.json + objects into the game's mods\best-deck
# Needs the game's source at the commit the installed game was built from
# (buildid ebe530a3 = commit 663626b1d) with llvm-mingw in its tmp\pc\llvm-mingw.
param(
    [string]$GameSrc = "E:\Github\yfm-src-663626b",
    [string]$GameDir = "F:\Games\yfm-redecomp3",
    [switch]$Test,
    [switch]$Install
)
$ErrorActionPreference = "Stop"
$here = $PSScriptRoot
$clang = Join-Path $GameSrc "tmp\pc\llvm-mingw\bin\clang.exe"
if (-not (Test-Path $clang)) { throw "No clang at $clang (see README: Cai dat cong cu)" }

python (Join-Path $GameSrc "tools\pc\build_mod.py") $here
if ($LASTEXITCODE) { throw "build_mod failed" }

if ($Test) {
    $exe = Join-Path $env:TEMP "best-deck-harness.exe"
    # fusion.c is the game's own planner (the Fusion helper's), the reference the harness checks against
    # 32-bit, as the game, so the Build Deck workspace from the game's headers has the game's layout
    & $clang --target=i686-w64-mingw32 -O2 -w -I (Join-Path $GameSrc "src") -o $exe (Join-Path $here "test\harness.c") (Join-Path $GameSrc "src\pc\cards\fusion.c")
    if ($LASTEXITCODE) { throw "harness did not compile" }
    Push-Location $env:TEMP
    try { & $exe; if ($LASTEXITCODE) { throw "harness failed" } } finally { Pop-Location }
}

if ($Install) {
    # VersionSwitcher renames the version being played to F:\Games\yfm-redecomp while the game runs and
    # renames it back on exit, refusing if the old name is taken. So never create the game folder (a stray
    # yfm-redecompN with only mods\ in it blocks that rename), and do not install while the game runs.
    if (-not (Test-Path (Join-Path $GameDir "YUGIOHBATTLEOFTHEGODS.exe")) -and -not (Test-Path (Join-Path $GameDir "memories-pc.exe"))) {
        throw "$GameDir has no game executable (renamed by VersionSwitcher while the game runs?). Close the game, or pass -GameDir."
    }
    if (Get-Process -Name "YUGIOHBATTLEOFTHEGODS", "memories-pc" -ErrorAction SilentlyContinue) {
        throw "The game is running: close it first (VersionSwitcher has the folder renamed until it exits)."
    }
    $dst = Join-Path $GameDir "mods\best-deck"
    New-Item -ItemType Directory -Force $dst | Out-Null
    Copy-Item (Join-Path $here "mod.json"), (Join-Path $here "best-deck*.o") $dst -Force
    "Installed to $dst"
}
