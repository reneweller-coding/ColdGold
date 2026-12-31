<#
.SYNOPSIS
    Packs Cold Gold for handing out: dist\ColdGold-<version>-windows-x64.zip and, through WSL, the Linux archive.

.DESCRIPTION
    .\Deploy\build_release.ps1 [-NoBuild] [-NoLinux]

    Builds the Release (build.ps1), stages the game with its assets, the player's guide (docs\README-player.txt as
    README.txt) and the credits (docs\CREDITS.txt) in work\release and zips them into dist. The Linux archive comes from
    Deploy/build_linux.sh in WSL (glibc 2.35 and newer, the Steam Deck included); without WSL it is skipped.

    Afterwards start each package once: Deploy\test_package.ps1 and Deploy/test_package.sh (they draw a picture, so on
    the shared machine they go through G:\Tools\Games\gpu_card.py).

    -NoBuild   pack what bin\msvc holds
    -NoLinux   only the Windows archive

.EXAMPLE
    .\Deploy\build_release.ps1
#>
param(
    [switch]$NoBuild,
    [switch]$NoLinux
)
$ErrorActionPreference = "Stop"
$root = Split-Path $PSScriptRoot -Parent
$version = (Select-String -Path (Join-Path $root "CMakeLists.txt") -Pattern 'project\( ColdGold VERSION ([0-9.]+)').Matches[0].Groups[1].Value
Write-Host "Cold Gold $version"

if (-not $NoBuild) {
    & (Join-Path $root "build.ps1")
    if ($LASTEXITCODE -ne 0) { throw "build failed" }
}
$exe = Join-Path $root "bin\msvc\ColdGold.exe"
$built = (Get-Item $exe).VersionInfo.ProductVersion
if ($built -ne $version) { throw "bin\msvc holds version $built, not $version" }

# Windows: the exe (static runtime) and the assets beside it.
$name = "ColdGold-$version-windows-x64"
$stage = Join-Path $root "work\release\$name"
if (Test-Path $stage) { Remove-Item -Recurse -Force $stage }
New-Item -ItemType Directory -Force $stage | Out-Null
Copy-Item $exe $stage
& robocopy (Join-Path $root "assets") (Join-Path $stage "assets") /E /NFL /NDL /NJH /NJS /NP | Out-Null
if ($LASTEXITCODE -ge 8) { throw "copying the assets failed" }
Copy-Item (Join-Path $root "docs\README-player.txt") (Join-Path $stage "README.txt")
Copy-Item (Join-Path $root "docs\CREDITS.txt") $stage
$dist = Join-Path $root "dist"
New-Item -ItemType Directory -Force $dist | Out-Null
$zip = Join-Path $dist "$name.zip"
if (Test-Path $zip) { Remove-Item -Force $zip }
# Windows' own tar (bsdtar; another tar may come first on the PATH) zips faster than Compress-Archive.
& (Join-Path $env:SystemRoot "System32\tar.exe") -a -c -f $zip -C (Join-Path $root "work\release") $name
if ($LASTEXITCODE -ne 0) { throw "zip failed" }
Remove-Item -Recurse -Force $stage
Write-Host ("{0}  {1:N0} MB" -f $zip, ((Get-Item $zip).Length / 1MB))

# Linux through WSL: the source is reached as /mnt/<drive>/...
if (-not $NoLinux) {
    if (-not (Get-Command wsl.exe -ErrorAction SilentlyContinue)) {
        Write-Host "no WSL: no Linux archive"
    } else {
        $wslRoot = "/mnt/" + $root.Substring(0, 1).ToLower() + ($root.Substring(2) -replace '\\', '/')
        & wsl.exe -- bash "$wslRoot/Deploy/build_linux.sh"
        if ($LASTEXITCODE -ne 0) { throw "Linux build failed" }
    }
}
exit 0
