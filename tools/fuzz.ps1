# Cold Gold: the random player (--fuzz) over many seeds. Every seed is a run in a hidden window with its own settings folder
# (nothing of yours is touched or saved); a seed fails on a soft-lock, a bad number, a crash or a hang.
# Usage:  powershell -File tools\fuzz.ps1 [-Exe build\msvc\Release\ColdGold.exe] [-Seeds 20] [-First 1] [-Seconds 180] [-Out fuzz-report.txt]
param( [string]$Exe = "build\msvc\Release\ColdGold.exe", [int]$Seeds = 20, [int]$First = 1, [int]$Seconds = 180,
       [string]$Out = "fuzz-report.txt" )
$data = Join-Path $env:TEMP "coldgold-fuzz-appdata"
New-Item -ItemType Directory -Force -Path ( Join-Path $data "ColdGold" ) | Out-Null
$env:APPDATA = $data
$crashFile = Join-Path $data "ColdGold\crash.log"
$bad = 0
$report = @()
for ( $seed = $First; $seed -lt $First + $Seeds; ++$seed ) {
    $log = Join-Path $env:TEMP "coldgold-fuzz-$seed.txt"
    $p = Start-Process -FilePath $Exe -ArgumentList "--fuzz $Seconds $seed --mute" -NoNewWindow -PassThru -RedirectStandardOutput $log
    $null = $p.Handle   # keeps the exit code readable after the wait
    # A hang is a finding too: four times the game seconds in real time is far more than a run needs (it takes about a fifth).
    if ( -not $p.WaitForExit( $Seconds * 1000 * 4 ) ) { $p.Kill(); $code = -1 } else { $code = $p.ExitCode }
    $lines = @( Select-String -Path $log -Pattern "^FUZZ seed" | ForEach-Object { $_.Line } )
    $crash = Test-Path $crashFile
    if ( $code -eq 0 -and -not $crash ) { $verdict = "ok" } else { $bad++; $verdict = "FAIL (exit $code)" }
    $block = @( "seed ${seed}: $verdict" ) + $lines
    if ( $crash ) { $block += Get-Content $crashFile; Remove-Item $crashFile }
    $block | ForEach-Object { Write-Host $_ }
    $report += $block
}
$report += "$bad of $Seeds seeds failed"
Write-Host $report[-1]
$report | Set-Content -Path $Out -Encoding utf8
exit $bad
