#requires -Version 7.2
# Validate Kit's own version selection. No game, registry or client calls.
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
if($root -ne 'C:\SteamLibrary\steamapps\common\spore\SporeContinuum'){throw 'Invalid test root'}
$play="$root\play"
$kit="$play\Kit"
$file="$kit\ModAPI.Common.dll"
foreach($item in $play,$kit,$file,"$play\SporebinEP1","$play\SporebinEP1\SporeApp.exe") {
    if([IO.File]::GetAttributes($item) -band [IO.FileAttributes]::ReparsePoint){throw 'Redirected artifact'}
}
$assembly=[Reflection.Assembly]::Load([IO.File]::ReadAllBytes($file))
$version=$assembly.GetType("ModAPI.Common.GameVersion",$true)
$type=$version::DetectVersion("$play\SporebinEP1\SporeApp.exe")
if($type.ToString() -ne 'Steam_October2024'){throw "Unsupported type $type"}
if($version::RequiresModAPIFix($type)){throw 'Unexpected additional runtime'}
if($version::GetExecutableFileName($type) -ne 'SporeApp.exe'){throw 'Wrong executable selected'}
$legacy="$kit\SporeModAPI-$($version::GetVersionName($type)).dll"
$core="$kit\coreLibs\$($version::GetNewDLLName($type))"
foreach($f in $core,$legacy,"$kit\coreLibs\SporeModAPI.lib","$kit\mLibs\Continuum.Tribe.dll"){
    if(![IO.File]::Exists($f)){throw 'Required library missing'}
}
$names=@(Get-ChildItem "$kit\mLibs" -File -Filter '*.dll'|Where-Object Name -ne 'SporeModAPI.dll')
if($names.Count -ne 1 -or $names[0].Name -ne 'Continuum.Tribe.dll'){throw 'Unexpected loaded mod'}
"PASS Kit selected $type, $([IO.Path]::GetFileName($core)), $([IO.Path]::GetFileName($legacy)) and a single gameplay mod."
