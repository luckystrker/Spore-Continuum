#requires -Version 7.2
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
if($root -ne 'C:\SteamLibrary\steamapps\common\spore\SporeContinuum'){throw 'Unexpected project location'}
$old=$env:Path
try {
$x='C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Tools\MSVC\14.50.35717\bin\Hostx64\x86'
$env:PATH="$x;C:\Windows\System32;C:\Windows"
$dump="$x\dumpbin.exe"
$play="$root\play"
$symbols=& $dump /nologo /exports "$play\Kit\coreLibs\SporeModAPI.march2017.dll"
$required=& $dump /nologo /imports:SporeModAPI.dll "$play\Kit\mLibs\Continuum.Tribe.dll"
$defs=[Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
foreach($l in $symbols){if($l -match '^\s+\d+\s+\w+\s+[0-9A-F]{8}\s+(\S+)'){[void]$defs.Add($Matches[1])}}
$count=0;$missing=0
foreach($l in $required){if($l -match '^\s+[0-9A-F]+\s+([?_\w]+[@]\S+)'){
    $count++
    if(!$defs.Contains($Matches[1])){"Absent: $($Matches[1])";$missing++}
}}
if($missing -or $count -lt 20){throw 'Runtime does not match SDK'}
"Confirmed $count ModAPI imports. $($defs.Count) available exports."

} finally {$env:Path=$old}
