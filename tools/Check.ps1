#requires -Version 7.2
[CmdletBinding()]
param([switch]$Lab,[switch]$SelfTest)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
if($root -ne 'C:\SteamLibrary\steamapps\common\spore\SporeContinuum'){throw 'Unexpected project location'}
Import-Module "$root\src\profile\Preflight.psm1" -Force
if($Lab){
    Get-Preflight|ConvertTo-Json -Depth 6
    return
}
$manifest=Get-Content -LiteralPath "$root\config\tribe.json" -Raw|ConvertFrom-Json -AsHashtable
$null=Test-ModuleSet $manifest
$mode=if($SelfTest){'selftest'}else{'check'}
$originalPath=$env:Path
try{
    $env:Path='C:\Windows\system32;C:\Windows;C:\Windows\Microsoft.NET\Framework64\v4.0.30319'
    $file="$root\Spore-Continuum.exe"
    if([IO.File]::GetAttributes($file) -band [IO.FileAttributes]::ReparsePoint){throw 'Redirected application'}
    $process=Start-Process -FilePath $file -ArgumentList "--$mode" -WorkingDirectory $root -WindowStyle Hidden -Wait -PassThru
    if($process.ExitCode -notin 0,2){throw 'Launcher verification could not start'}
    Get-Content -LiteralPath "$root\.local\$mode.txt"
    if($process.ExitCode -eq 2){exit 2}
}finally{$env:Path=$originalPath}
