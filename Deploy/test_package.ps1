<#
.SYNOPSIS
    Starts a Windows package once as a stranger would: unpacked into a folder with letters Windows' own code page does
    not have, with an empty data folder of the same kind, hidden and muted.

.DESCRIPTION
    .\Deploy\test_package.ps1 dist\ColdGold-<version>-windows-x64.zip

    Two runs: the menu (the first start) and a downhill run. Each must end by itself with 0, draw its picture (not black),
    miss no file and read nothing from the source tree (the program knows that folder as a fallback). The settings must land
    in the data folder. Exit 0 when all is well. It draws, so on the shared machine run it through gpu_card.py.
#>
param([Parameter(Mandatory = $true)][string]$Zip)
$ErrorActionPreference = "Stop"
$root = Split-Path $PSScriptRoot -Parent
$dir = Join-Path $root "work\package_test"
if (Test-Path -LiteralPath $dir) { Remove-Item -LiteralPath $dir -Recurse -Force }
New-Item -ItemType Directory -Force $dir | Out-Null
& (Join-Path $env:SystemRoot "System32\tar.exe") -x -f $Zip -C $dir
if ($LASTEXITCODE -ne 0) { Write-Host "unpacking failed"; exit 1 }
# "Mueller Lodz Yuki" with their own letters: umlaut, Polish, Japanese (written as codes: this file stays ASCII).
$odd = "M" + [char]0xFC + "ller " + [char]0x141 + [char]0xF3 + "d" + [char]0x17A + " " + [char]0x96EA
$home2 = Join-Path $dir $odd
Rename-Item -LiteralPath (Get-ChildItem $dir -Directory | Select-Object -First 1).FullName -NewName $odd
$data = Join-Path $dir ("Data " + $odd)
New-Item -ItemType Directory -Force $data | Out-Null
foreach ($f in "ColdGold.exe", "README.txt", "CREDITS.txt", "assets\fonts\Barlow-OFL.txt", "assets\models\quaternius\LICENSE.txt") {
    if (-not (Test-Path -LiteralPath (Join-Path $home2 $f))) { Write-Host "not in the package: $f"; exit 1 }
}
$env:APPDATA = $data
$runs = @(
    @{ Name = "menu";     Args = @("--shot-at", "4", "--quit-after", "5") },
    @{ Name = "downhill"; Args = @("--sport", "1", "--demo", "--shot-at", "8", "--quit-after", "9") }
)
foreach ($run in $runs) {
    $shot = Join-Path $dir ($run.Name + ".png")
    $log = Join-Path $dir ($run.Name + ".log")
    $list = @("--mute", "--size", "1280x720", "--screenshot", "`"$shot`"") + $run.Args
    $p = Start-Process -FilePath (Join-Path $home2 "ColdGold.exe") -WorkingDirectory $env:SystemRoot -PassThru -WindowStyle Hidden `
        -ArgumentList $list -RedirectStandardOutput $log -RedirectStandardError "$log.err"
    $null = $p.Handle   # without it ExitCode stays empty
    if (-not $p.WaitForExit(120000)) { $p.Kill(); Write-Host "$($run.Name): it did not end"; exit 1 }
    if ($p.ExitCode -ne 0) { Write-Host ("{0}: it ended with {1:X}" -f $run.Name, $p.ExitCode); exit 1 }
    if (-not (Test-Path $shot) -or (Get-Item $shot).Length -lt 200KB) { Write-Host "$($run.Name): no picture (or a black one)"; exit 1 }
    $bad = @(Select-String -Path $log -Pattern "Failed to|are missing|not found")
    if ($bad.Count -gt 0) { $bad | Select-Object -First 5 | ForEach-Object { Write-Host "$($run.Name): $($_.Line)" }; exit 1 }
    $away = @(Select-String -Path $log -Pattern ([regex]::Escape(($root -replace '\\', '/') + "/assets")))
    if ($away.Count -gt 0) { Write-Host "$($run.Name): reads from the source tree: $($away[0].Line)"; exit 1 }
}
if (-not (Test-Path -LiteralPath (Join-Path $data "ColdGold"))) { Write-Host "no data folder in APPDATA"; exit 1 }
Write-Host "the Windows package starts: $dir\menu.png, downhill.png"
exit 0
