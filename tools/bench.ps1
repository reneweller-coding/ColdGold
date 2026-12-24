# Cold Gold: frame times of every discipline at each graphics level (high, medium, low), the computer playing.
# Usage:  powershell -File tools\bench.ps1 [-Exe bin\msvc\ColdGold.exe] [-Seconds 20] [-Size 1280x800] [-Only 1,16] [-Levels 2,1] [-Weather 2]
param( [string]$Exe = "bin\msvc\ColdGold.exe", [int]$Seconds = 20, [string]$Size = "1280x800", [int[]]$Only = @(), [int[]]$Levels = @( 2, 1, 0 ), [int]$Weather = -1 )
$names = [ordered]@{ 0 = "ski jumping"; 1 = "downhill"; 2 = "bobsleigh"; 3 = "curling"; 4 = "giant slalom"; 5 = "skeleton"; 6 = "biathlon"; 9 = "luge"; 11 = "slalom"
    12 = "parallel"; 13 = "ski cross"; 14 = "speed skating"; 15 = "short track"; 16 = "aerials"; 17 = "moguls"; 18 = "ski mountaineering"; 19 = "eisstock"
    21 = "ski sprint"; 22 = "big air"; 23 = "halfpipe"; 25 = "snowboard cross"; 26 = "slopestyle"; 27 = "figure skating" }
$sports = if ( $Only.Count ) { $Only } else { $names.Keys }
$log = Join-Path $env:TEMP "coldgold-bench.txt"
foreach ( $g in $Levels ) {
    foreach ( $s in $sports ) {
        $a = "--sport $s --demo --mute --bench --graphics $g --quit-after $Seconds --size $Size"
        if ( $Weather -ge 0 ) { $a += " --weather $Weather" }
        Start-Process -FilePath $Exe -ArgumentList $a -Wait -NoNewWindow -RedirectStandardOutput $log
        $line = Select-String -Path $log -Pattern "^BENCH" | Select-Object -Last 1
        "{0,-18} graphics {1}: {2}" -f $names[[object][int]$s], $g, ( $line.Line -replace "^BENCH ", "" )
    }
}
