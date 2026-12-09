# Cold Gold: frame times of every discipline at each graphics level (high, medium, low), the computer playing.
# Usage:  powershell -File tools\bench.ps1 [-Exe bin\msvc\ColdGold.exe] [-Seconds 20] [-Size 1280x800]
param( [string]$Exe = "bin\msvc\ColdGold.exe", [int]$Seconds = 20, [string]$Size = "1280x800" )
$names = @{ 0 = "ski jumping"; 1 = "downhill"; 2 = "bobsleigh"; 3 = "curling"; 6 = "biathlon" }
$log = Join-Path $env:TEMP "coldgold-bench.txt"
foreach ( $g in 2, 1, 0 ) {
    foreach ( $s in 0, 1, 2, 3, 6 ) {
        $a = "--sport $s --demo --mute --bench --graphics $g --quit-after $Seconds --size $Size"
        Start-Process -FilePath $Exe -ArgumentList $a -Wait -NoNewWindow -RedirectStandardOutput $log
        $line = Select-String -Path $log -Pattern "^BENCH" | Select-Object -Last 1
        "{0,-12} graphics {1}: {2}" -f $names[$s], $g, ( $line.Line -replace "^BENCH ", "" )
    }
}
