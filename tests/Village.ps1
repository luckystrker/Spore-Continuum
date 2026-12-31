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
    $env:INCLUDE+=";$root\src\tribe"
    $flags=@('/nologo','/std:c++17','/EHsc','/MT','/O2','/DNDEBUG','/DWIN32','/D_WINDOWS','/DUNICODE','/D_UNICODE','/utf-8','/W4')
    & "$x86\cl.exe" @flags "$root\tests\VillageTest.cpp" "/Fo$out\TestVillage.obj" "/Fe$out\TestVillage.exe" /link /Brepro
    if($LASTEXITCODE){throw 'Village tests could not build'}
    $work="$root\.lab\capture"
    [void][IO.Directory]::CreateDirectory($work)
    Push-Location -LiteralPath $work
    try {
        & "$out\TestVillage.exe"
        if($LASTEXITCODE){throw 'Village tests failed'}
    } finally {Pop-Location}
} finally {
    foreach ($key in $old.Keys){[Environment]::SetEnvironmentVariable($key,$old[$key])}
}
