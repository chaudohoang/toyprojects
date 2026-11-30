# Finds MSBuild.exe of the newest installed Visual Studio (any edition / version) and runs it
# with the arguments from tasks.json. Lets the same .vscode folder work on every PC.
param([Parameter(ValueFromRemainingArguments = $true)] [string[]] $MsbArgs)

Write-Host "[build.ps1] Looking for MSBuild.exe..."

# 1) Look in the standard Visual Studio install folders directly (fast, no vswhere).
#    Layout: <Program Files>\Microsoft Visual Studio\<18|2022|...>\<Edition>\MSBuild\Current\Bin\MSBuild.exe
$roots = @($env:ProgramFiles, ${env:ProgramFiles(x86)}) | Where-Object { $_ } | Select-Object -Unique
$msbuild = foreach ($r in $roots) {
  Get-ChildItem -Path (Join-Path $r 'Microsoft Visual Studio\*\*\MSBuild\Current\Bin\MSBuild.exe') -ErrorAction SilentlyContinue
}
$msbuild = $msbuild |
  Sort-Object { [version]$_.VersionInfo.FileVersion } -Descending |
  Select-Object -First 1 -ExpandProperty FullName

# 2) Fallback: ask vswhere, but never wait more than 20 s for it.
if (-not $msbuild) {
  $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
  if (Test-Path $vswhere) {
    Write-Host "[build.ps1] Not in the standard folders, asking vswhere..."
    $out = Join-Path $env:TEMP 'vscode-vswhere.txt'
    $p = Start-Process -FilePath $vswhere -NoNewWindow -PassThru -RedirectStandardOutput $out -ArgumentList `
      '-latest', '-prerelease', '-products', '*', '-requires', 'Microsoft.Component.MSBuild', '-find', 'MSBuild\**\Bin\MSBuild.exe'
    if (-not $p.WaitForExit(20000)) { $p.Kill(); Write-Host "error: vswhere did not answer within 20 s"; exit 1 }
    $msbuild = Get-Content $out -ErrorAction SilentlyContinue | Select-Object -First 1
  }
}

if (-not $msbuild) { Write-Host "error: MSBuild.exe not found - is Visual Studio installed?"; exit 1 }

Write-Host "[build.ps1] MSBuild: $msbuild"
Write-Host "[build.ps1] Starting build..."
& $msbuild @MsbArgs
exit $LASTEXITCODE
