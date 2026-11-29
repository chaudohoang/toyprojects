# Deploys a mod folder to every YFM Re-Decomp game folder of the right build on this PC and the LAN PCs.
#   .\deploy_all_pcs.ps1                         # best-deck, buildid ebe530a3 (BOTG V4)
#   .\deploy_all_pcs.ps1 -Mod <mod folder> -BuildId <id> [-WhatIf]
# A game folder = a folder with `buildid` and YUGIOHBATTLEOFTHEGODS.exe or memories-pc.exe, found two levels
# deep under each drive share (\\pc\C ... \\pc\G; victus16 keeps them in E:\GGG). It only writes into game
# folders that already exist and have a mods folder — never creates one: VersionSwitcher renames the version
# being played to ...\yfm-redecomp and back, and a stray yfm-redecompN would block that. Hashes are checked.
param(
    [string]$Mod = (Join-Path $PSScriptRoot "..\best-deck"),
    [string]$BuildId = "ebe530a3",
    [string[]]$Pcs = @("i5-2500", "i5-3470", "i5-3570", "i5-4670", "i3-9100f", "tp550ld", "vpcca15fg", "victus16"),
    [string[]]$Local = @("C:\", "D:\", "E:\", "F:\", "G:\"),
    [switch]$WhatIf
)
$ErrorActionPreference = "Stop"
$Mod = (Resolve-Path $Mod).Path
$manifest = Get-Content (Join-Path $Mod "mod.json") -Raw | ConvertFrom-Json
$id = if ($manifest.id) { $manifest.id } else { Split-Path $Mod -Leaf }
$files = @("mod.json") + @(Get-ChildItem $Mod -File -Filter "*.o" | ForEach-Object Name)
$want = @{}
foreach ($f in $files) { $want[$f] = (Get-FileHash (Join-Path $Mod $f)).Hash }
"Mod $id $($manifest.version): $($files -join ', ')"

$roots = @($Local | Where-Object { Test-Path $_ })
$jobs = foreach ($root in @($roots) + @($Pcs | ForEach-Object { "\\$_" })) {
    Start-ThreadJob -ArgumentList $root, $BuildId, $id, $files, $want, $Mod, [bool]$WhatIf -ScriptBlock {
        param($root, $BuildId, $id, $files, $want, $Mod, $WhatIf)
        $rows = @()
        $shares = @($root)
        if ($root.StartsWith("\\")) {
            $pc = $root.TrimStart("\")
            if (-not (Test-Connection -TargetName $pc -Count 1 -TimeoutSeconds 2 -Quiet -ErrorAction SilentlyContinue)) {
                return [pscustomobject]@{ Target = $pc; Result = "offline"; Before = "" }
            }
            $shares = @("C", "D", "E", "F", "G" | ForEach-Object { "$root\$_" } | Where-Object { Test-Path $_ -ErrorAction SilentlyContinue })
        }
        foreach ($share in $shares) {
            $cands = @()
            foreach ($top in Get-ChildItem $share -Directory -ErrorAction SilentlyContinue) {
                $cands += $top; $cands += Get-ChildItem $top.FullName -Directory -ErrorAction SilentlyContinue
            }
            foreach ($d in $cands) {
                $t = $d.FullName
                if (-not (Test-Path "$t\buildid")) { continue }
                if (-not ((Test-Path "$t\YUGIOHBATTLEOFTHEGODS.exe") -or (Test-Path "$t\memories-pc.exe"))) { continue }
                if ((Get-Content "$t\buildid" | Select-Object -First 1).Trim() -ne $BuildId) { continue }
                $r = [ordered]@{ Target = $t; Result = ""; Before = "(none)" }
                try {
                    if (-not (Test-Path "$t\mods" -PathType Container)) { throw "no mods folder" }
                    $dst = "$t\mods\$id"
                    if (Test-Path "$dst\mod.json") {
                        $r.Before = ((Get-Content "$dst\mod.json" -Raw) | Select-String '"version":\s*"([^"]+)"').Matches.Groups[1].Value
                    }
                    if ($WhatIf) { $r.Result = "would deploy" }
                    else {
                        New-Item -ItemType Directory -Force $dst | Out-Null
                        foreach ($f in $files) { Copy-Item (Join-Path $Mod $f) "$dst\$f" -Force -ErrorAction Stop }
                        $bad = @($files | Where-Object { (Get-FileHash "$dst\$_").Hash -ne $want[$_] })
                        $r.Result = if ($bad.Count) { "HASH MISMATCH: " + ($bad -join ", ") } else { "OK ($($files.Count) files, hashes match)" }
                    }
                } catch { $r.Result = "FAILED: " + $_.Exception.Message }
                $rows += [pscustomobject]$r
            }
        }
        if (-not $rows) { $rows = [pscustomobject]@{ Target = $root; Result = "no $BuildId game folder"; Before = "" } }
        $rows
    }
}
$jobs | Wait-Job -Timeout 400 | Out-Null
$jobs | Receive-Job | Sort-Object Target | Format-Table -AutoSize | Out-String -Width 200
$jobs | Where-Object State -ne "Completed" | ForEach-Object { "timed out: job $($_.Id)" }
$jobs | Remove-Job -Force
