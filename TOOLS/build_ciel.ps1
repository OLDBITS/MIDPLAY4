# build_ciel.ps1 - MKA, RESSYM, MKB na CIEL; confere UNDEFINED em todos os mapas. -Src fontes, -Out saida
param([string]$Src = 'C:\FTP\MIDPLAY4\_BUILD\V2\SRC', [string]$Out = 'C:\FTP\MIDPLAY4\_BUILD\V2\OUT\C', [switch]$SkipA)
$tools = 'C:\FTP\MIDPLAY4\_BUILD\V2\TOOLS'
$ovl = (2..9 | ForEach-Object { "UIPOV$_.OVL" }) -join ' '
$maps = (2..9 | ForEach-Object { "OV$_.MAP" }) -join ' '
function Invoke-Mk($bat, $export) {
    New-Item -ItemType Directory $Out -Force | Out-Null
    $lines = Get-Content "$Src\$bat" | ForEach-Object { if ($_ -match '>' -or $_ -match '^\s*$') { $_ } else { "$_ >> BLD.LOG" } }
    Set-Content "$Out\ZZBUILD.BAT" (@('set include=a:\include\', 'path \msxc;\msxc\bin;\', 'DEL BLD.LOG') + $lines + @('ECHO FIM-OK')) -Encoding ASCII
    $env:SRC = $Src; $env:WRAP = "$Out\ZZBUILD.BAT"; $env:OUT = $Out; $env:EXPORT = $export
    & "$HOME\.claude\skills\openmsx-teste\run_openmsx.ps1" -Tcl "$tools\build_ciel.tcl" -TimeoutSec 3000 | Select-Object -Last 1
    "$bat : " + (Select-String -Path "$Out\screen.log" -Pattern '^===' | Select-Object -First 1).Line
}
if (-not $SkipA) {
    Invoke-Mk 'MKA.BAT' 'UIP6.COM UIP6.MAP BLD.LOG'
    Copy-Item "$Out\bld.log" "$Out\bld_mka.log" -Force
}
Select-String -Path "$Out\uip6.map" -Pattern 'DATA SIZE|ABORT' | ForEach-Object { $_.Line }
python "$tools\ressym.py" "$Out\uip6.map" "$Src\RESSYM.MAC"
Invoke-Mk 'MKB.BAT' "$ovl UI.OVL $maps BLD.LOG"
foreach ($m in @('uip6.map') + (2..9 | ForEach-Object { "ov$_.map" })) {
    $t = Get-Content "$Out\$m" -Raw
    if ($t -match 'UNDEFINED SYMBOLS:\s*([^\r\n]*\S)\s*[\r\n]' -and $Matches[1] -notmatch 'ABSOLUTE') { "UNDEFINED $m : $($Matches[1])" }
    if ($m -ne 'uip6.map' -and $t -match 'CODE SIZE\s+(\w+)\s+\(0128-(\w+)\)') { $end = $Matches[2]; if ($t -match 'DATA SIZE\s+\w+\s+\(\w+-(\w+)\)') { $end = $Matches[1] }; "$m fim $end (limite 051F)" }
}
foreach ($f in @(@('uip6.com', 'MIDPLAY4.COM'), @('ui.ovl', 'UI.OVL'))) {
    $same = (Get-FileHash "$Out\$($f[0])").Hash -eq (Get-FileHash "C:\FTP\MIDPLAY4\RELEASE\$($f[1])").Hash
    "$($f[1]) $((Get-Item "$Out\$($f[0])").Length) igual a RELEASE: $same"
}
