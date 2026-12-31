$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
if ($root -ne 'C:\SteamLibrary\steamapps\common\spore\SporeContinuum') {throw 'Unexpected project location'}
$vc='C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Tools\MSVC\14.50.35717'
$kit='C:\Program Files (x86)\Windows Kits\10'
$ver='10.0.22621.0'
$sdk="$root\.lab\sdk"
$x86="$vc\bin\Hostx64\x86"
$ea="$sdk\EASTL-3.02.01"
$old=@{}
foreach ($key in 'Path','INCLUDE','LIB','TEMP','TMP','CL','LINK','_CL_','_LINK_') {$old[$key]=[Environment]::GetEnvironmentVariable($key)}
try {
    $env:Path="$x86;C:\Windows\System32;C:\Windows"
    $env:CL=$env:LINK=$env:_CL_=$env:_LINK_=$null
    $env:INCLUDE="$root\src\profile;$vc\include;$kit\Include\$ver\ucrt;$kit\Include\$ver\shared;$kit\Include\$ver\um;$sdk\Spore ModAPI;$sdk\Detours\include;$ea\include;$ea\test\packages\EABase\include\Common;$ea\test\packages\EAAssert\include;$ea\test\packages\EAStdC\include"
    $env:LIB="$vc\lib\x86;$kit\Lib\$ver\ucrt\x86;$kit\Lib\$ver\um\x86;$sdk\Detours\lib.X86;$root\.lab"
    $out="$root\out"
    [void][IO.Directory]::CreateDirectory($out)
    $env:TEMP=$env:TMP=$out
    $flags=@('/nologo','/std:c++17','/EHsc','/MT','/O2','/DNDEBUG','/DWIN32','/D_WINDOWS','/DUNICODE','/D_UNICODE','/source-charset:.1252')
    & "$x86\cl.exe" @flags "$root\tests\ProfileHost.cpp" "/Fo$out\Host.obj" "/Fe$out\ProfileHost.exe" /link /Brepro
    if($LASTEXITCODE){throw 'Host build failed'}
    & "$x86\cl.exe" @flags /LD /D_USRDLL /DEXECUTABLE_TYPE=SPORE_STEAM /DPATCHED_SPORE=1 "$root\src\profile\ProfileProbe.cpp" "/Fo$out\Probe.obj" "/Fe$out\Continuum.ProfileProbe.dll" /link /Brepro detours.lib SporeModAPI.lib user32.lib
    if($LASTEXITCODE){throw 'Probe build failed'}
    & "$x86\dumpbin.exe" /nologo /dependents "$out\Continuum.ProfileProbe.dll"
    if($LASTEXITCODE){throw 'Import check failed'}
} finally {
    foreach ($key in $old.Keys){[Environment]::SetEnvironmentVariable($key,$old[$key])}
}
