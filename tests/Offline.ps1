#requires -Version 7.2
[CmdletBinding()]
param(
    [ValidateSet('Game','Manager','Installer','Plan','NativeUI','TextMetrics','WindowPath','Panels','Logic','ManagerLayout','StageHeaders','Village','CreatureLogic','Profile','SpaceLogic','Source','All')]
    [string]$Target='All',
    [string]$Until='',
    [switch]$Quiet
)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$portable=$Target -eq 'Source'
if(!$portable -and $root -ne 'C:\SteamLibrary\steamapps\common\spore\SporeContinuum'){throw 'Use -Target Source for a separate checkout on C:'}
if($root -notmatch '^C:\\' -or [IO.Path]::GetFullPath($root) -ne $root){throw 'Only a local project on C: is supported'}
for($folder=$root;$folder.Length -gt 3;$folder=[IO.Path]::GetDirectoryName($folder)){
    if([IO.File]::GetAttributes($folder) -band [IO.FileAttributes]::ReparsePoint){throw 'Redirected source folder'}
}
$out="$root\.lab\quality"
foreach($location in ($root,"$root\.lab",$out)){
    if([IO.Directory]::Exists($location) -and ([IO.File]::GetAttributes($location) -band [IO.FileAttributes]::ReparsePoint)){
        throw 'Redirected build directory'
    }
}
[void][IO.Directory]::CreateDirectory($out)
$vc='C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Tools\MSVC\14.50.35717'
$kit='C:\Program Files (x86)\Windows Kits\10'
$ver='10.0.22621.0'
$sdk="$root\.lab\sdk"
$x86="$vc\bin\Hostx64\x86"
$ea="$sdk\EASTL-3.02.01"
$csc='C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\MSBuild\Current\Bin\Roslyn\csc.exe'
$net='C:\Windows\Microsoft.NET\Framework64\v4.0.30319'
$libs='mscorlib','System','System.Core','System.IO.Compression','System.Windows.Forms','System.Drawing','System.Xml'|ForEach-Object {"/r:$net\$_.dll"}
$common='/nologo','/std:c++17','/EHsc','/MD','/DWIN32','/D_WINDOWS','/DUNICODE','/D_UNICODE','/utf-8','/wd4828','/FC','/diagnostics:column','/bigobj'
$gameFlags='/D_USRDLL','/DEXECUTABLE_TYPE=SPORE_STEAM','/DPATCHED_SPORE=1','/DNDEBUG','/O2'
$dotnet='/noconfig','/nostdlib+','/nologo','/platform:x64','/utf8output','/codepage:65001','/deterministic+','/warnaserror+','/optimize+','/debug-','/langversion:latest'
$source=Get-ChildItem -LiteralPath "$root\src\launcher" -File -Filter '*.cs' |ForEach-Object FullName
$inventory="$out\Inventory.cs"
$payload=[ordered]@{}
. "$PSScriptRoot\QualityBuild.ps1"
function Invoke-OfflineCommand([string]$Name,[string]$Tool,[string[]]$Params){
    if(-not $Tool.StartsWith('C:\',[StringComparison]::OrdinalIgnoreCase)){throw 'Only local tools on C: are permitted'}
    $file="$out\$Name.log"
    & $Tool @Params *> $file
    $code=$LASTEXITCODE
    if($code -or -not $Quiet){
        Get-Content -LiteralPath $file -Encoding utf8|ForEach-Object {$_ -replace [regex]::Escape("$root\"),''}|Select-Object -First 65
    }
    if($code){throw "$Name failed, exit $code. Details in $file"}
    Write-Output "OK $Name"
}
$old=@{}
foreach($key in 'Path','INCLUDE','LIB','TEMP','TMP','CL','LINK','_CL_','_LINK_','VSLANG','NODE_OPTIONS','NODE_PATH'){$old[$key]=[Environment]::GetEnvironmentVariable($key)}
Push-Location -LiteralPath $out
try{
    $env:Path="$x86;C:\Windows\System32;C:\Windows;$net"
    $env:VSLANG='1033'
    $env:CL=$env:LINK=$env:_CL_=$env:_LINK_=$null
    $env:INCLUDE="$root\src\profile;$vc\include;$kit\Include\$ver\ucrt;$kit\Include\$ver\shared;$kit\Include\$ver\um;$sdk\Spore ModAPI;$sdk\Detours\include;$ea\include;$ea\test\packages\EABase\include\Common;$ea\test\packages\EAAssert\include;$ea\test\packages\EAStdC\include;$root\src\tribe;$root\src"
    $env:LIB="$vc\lib\x86;$kit\Lib\$ver\ucrt\x86;$kit\Lib\$ver\um\x86;$sdk\Detours\lib.X86;$root\.lab;$root\.lab\sdk\lib\Release"
    $env:TEMP=$env:TMP=$out
    $env:NODE_OPTIONS=$env:NODE_PATH=$null
    if($Target -in 'NativeUI','All'){
        Invoke-OfflineCommand 'NativeUI' 'C:\Program Files\nodejs\node.exe' @("$root\tests\NativeUI.cjs")
    }
    if($Target -in 'Plan','Source','All'){
        if(!$portable -and (Test-Path -LiteralPath "$root\tests\Plan.ps1")){
            & "$root\tests\Plan.ps1"
        }elseif($Target -eq 'Plan'){throw 'Extra checks are not installed'}
        & "$root\tests\Modules.ps1" |Set-Content -LiteralPath "$out\Modules.log" -Encoding utf8
        & "$root\tests\Locale.ps1" |Set-Content -LiteralPath "$out\Locale.log" -Encoding utf8
        & "$root\tools\CheckAssets.ps1" |ConvertTo-Json |Set-Content -LiteralPath "$out\Assets.json" -Encoding utf8
        Write-Output 'OK Modules, Locale, Assets'
    }
    if($Target -eq 'StageHeaders'){
        if($Until -notmatch '^[a-z]+/[A-Za-z0-9]+\.h$' -or ![IO.File]::Exists("$root\src\$Until")){throw 'Select a real header under src'}
        $entry=[IO.File]::ReadAllText("$root\src\tribe\Tribe.cpp")
        $prefix=$entry.Substring(0,$entry.IndexOf('#include "../campaign/Run.h"'))
        $run=[IO.File]::ReadAllText("$root\src\campaign\Run.h")
        $prefix+=$run.Substring(0,$run.IndexOf('#include "../space/Driver.h"')).Replace('#pragma once','')
        if($Until.StartsWith('space/')){
            $prefix+='#include "space/Trade.h"'+[Environment]::NewLine+'#include "space/Colony.h"'+[Environment]::NewLine
        }
        [IO.File]::WriteAllText("$out\Layer.cpp",$prefix+'#include "'+$Until+'"'+[Environment]::NewLine)
        Invoke-OfflineCommand 'Layer' "$x86\cl.exe" ($common+$gameFlags+('/Zs',"$out\Layer.cpp"))
    }
    $needsManifest=$Target -in 'Manager','Installer','Profile','ManagerLayout','All'
    $refresh=$false
    if($needsManifest){
        $made=[IO.File]::GetLastWriteTimeUtc("$out\Continuum.Tribe.dll")
        $refresh=[bool](Get-ChildItem -LiteralPath "$root\src" -File -Recurse -Include '*.h','*.cpp'|Where-Object LastWriteTimeUtc -GT $made|Select-Object -First 1)
    }
    if($Target -in 'Game','All' -or $refresh){
        Invoke-OfflineCommand 'Game' "$x86\cl.exe" ($common+$gameFlags+('/sourceDependencies',"$out\GameSources.json",'/LD',"$root\src\tribe\Tribe.cpp","/Fo$out\Tribe.obj","/Fe$out\Continuum.Tribe.dll",'/link','/Brepro','detours.lib','SporeModAPIBase.lib','SporeModAPI.lib','user32.lib'))
        Invoke-OfflineCommand 'Dependencies' "$x86\dumpbin.exe" @('/nologo','/dependents',"$out\Continuum.Tribe.dll")
        # A game alert belongs to UTFWin. Check the actual DLL too, including
        # any future code introduced through an indirect library dependency.
        $imports=& "$x86\dumpbin.exe" /nologo /imports:USER32.dll "$out\Continuum.Tribe.dll"
        if($LASTEXITCODE -or !($imports -match 'GetForegroundWindow')){throw 'Unable to inspect Windows UI imports'}
        $foreign=@($imports|Where-Object {$_ -match '\b(MessageBox\w*|CreateWindow\w*|DialogBox\w*|CreateDialog\w*|RegisterClass\w*|DrawText\w*|SendInput|SetForegroundWindow|SetActiveWindow|SetFocus)\s*$'})
        if($foreign.Count){throw "Unexpected game UI or input function: $foreign"}
        Write-Output 'OK Game window and input imports'
    }
    if($Target -in 'Panels','SpaceLogic','All'){
        $runnerFlags=$common+($gameFlags|Where-Object {$_ -ne '/O2'})+('/O1','/DCONTINUUM_OFFLINE','/Gy','/Gw')
        Invoke-OfflineCommand 'IntegrationBuild' "$x86\cl.exe" ($runnerFlags+('/c',"$root\tests\Integration.cpp","/Fo$out\Integration.obj"))
        # Build a fail-fast test double for just the external SDK functions in
        # this object. No client DLL or ModAPI implementation is linked here.
        $sdkNames=[Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
        $members=& "$x86\dumpbin.exe" /nologo /linkermember:1 "$root\.lab\sdk\lib\Release\SporeModAPIBase.lib" "$root\.lab\SporeModAPI.lib"
        if($LASTEXITCODE){throw 'Cannot enumerate the SDK interfaces'}
        foreach($line in $members){
            if($line -match '^\s*[a-f0-9]+\s+([?@_]\S+)'){[void]$sdkNames.Add($Matches[1])}
        }
        $declarations=& "$x86\dumpbin.exe" /nologo /symbols "$out\Integration.obj"
        if($LASTEXITCODE){throw 'Cannot enumerate the test references'}
        $names=[Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
        $stubs=[Collections.Generic.List[string]]::new()
        $stubs.Add('#include <windows.h>')
        $stubs.Add('#include <cstdio>')
        foreach($line in $declarations){
            if($line -notmatch '\bUNDEF\b.*\bExternal\s+\|\s+(\S+)'){continue}
            $sym=$Matches[1]
            if(!$sdkNames.Contains($sym) -or !$names.Add($sym)){continue}
            if($sym -notmatch '^[A-Za-z0-9_?@$.]+$'){throw "Unexpected SDK symbol $sym"}
            $n=$names.Count
            $stubs.Add('extern "C" __declspec(noreturn) void OfflineMissing'+$n+'(){std::fputs("Unexpected engine callback '+$sym+'\n",stderr);std::fflush(stderr);ExitProcess(90);}')
            $alias='_OfflineMissing'+$n
            if($sym.StartsWith('__imp_')){
                $stubs.Add('extern "C" void (*OfflinePointer'+$n+')()=OfflineMissing'+$n+';')
                $alias='_OfflinePointer'+$n
            }
            $stubs.Add('#pragma comment(linker, "/alternatename:'+$sym+'='+$alias+'")')
        }
        if(!$names.Count){throw 'Missing SDK declaration list'}
        [IO.File]::WriteAllLines("$out\OfflineGuards.cpp",$stubs)
        Invoke-OfflineCommand 'IntegrationLink' "$x86\cl.exe" ($common+('/O1',"$out\OfflineGuards.cpp","/Fo$out\Guards.obj","/Fe$out\Integration.exe","$out\Integration.obj",'/link','/Brepro','/STACK:33554432','/OPT:REF','/NODEFAULTLIB:SporeModAPI.lib','/NODEFAULTLIB:SporeModAPIBase.lib','user32.lib','gdi32.lib'))
        Invoke-OfflineCommand 'TestImports' "$x86\dumpbin.exe" @('/nologo','/dependents',"$out\Integration.exe")
        if((Get-Content -Raw -LiteralPath "$out\TestImports.log").Split('delay load')[0] -match 'SporeModAPI\.dll'){throw 'Engine import in offline runner'}
        Invoke-OfflineCommand 'Integration' "$out\Integration.exe" @()
    }
    if($Target -in 'Village','Source','All'){
        Invoke-OfflineCommand 'VillageBuild' "$x86\cl.exe" ($common+('/O2',"$root\tests\VillageTest.cpp","/Fo$out\Village.obj","/Fe$out\Village.exe",'/link','/Brepro','/STACK:8388608'))
        Invoke-OfflineCommand 'Village' "$out\Village.exe" @()
    }
    if($Target -in 'Logic','CreatureLogic','Source','All'){
        Invoke-OfflineCommand 'ModelsBuild' "$x86\cl.exe" ($common+('/O2',"$root\tests\Models.cpp","/Fo$out\Models.obj","/Fe$out\Models.exe",'/link','/Brepro','gdi32.lib','/STACK:8388608'))
        Invoke-OfflineCommand 'Models' "$out\Models.exe" @()
    }
    if($Target -in 'WindowPath','Source','All'){
        $windowFlags=if($portable){@('/DCONTINUUM_SOURCE_TEST')}else{@()}
        Invoke-OfflineCommand 'WindowBuild' "$x86\cl.exe" ($common+$windowFlags+('/O2',"$root\tests\WindowPath.cpp","/Fo$out\WindowPath.obj","/Fe$out\WindowPath.exe",'/link','/Brepro','/STACK:8388608'))
        Invoke-OfflineCommand 'WindowPath' "$out\WindowPath.exe" @()
    }
    if($Target -in 'TextMetrics','All'){
        Invoke-OfflineCommand 'FontMetrics' 'C:\Program Files\nodejs\node.exe' @("$root\tests\NativeUI.cjs",'--metrics')
    }
    if($needsManifest){New-QualityInventory}
    if($Target -in 'Profile','All'){Test-OfflineProfiles}
    if($Target -in 'ManagerLayout','All'){
        Invoke-OfflineCommand 'LayoutBuild' $csc ($dotnet+$libs+('/target:exe','/main:OfflineManager',"/out:$out\Layout.exe",$inventory,"$root\tests\ManagerLayout.cs")+$source)
        Invoke-OfflineCommand 'Layout' "$out\Layout.exe" @()
    }
    if($Target -in 'Manager','Installer','All'){
        Invoke-OfflineCommand 'Manager' $csc ($dotnet+$libs+('/target:winexe',"/out:$out\Spore-Continuum.exe",$inventory)+$source)
    }
    if($Target -in 'Installer','All'){
        New-QualityCatalog
        Invoke-OfflineCommand 'SetupBuild' $csc ($dotnet+$libs+('/target:winexe',"/out:$out\Setup.exe","$out\Catalog.cs","$root\src\setup\Install.cs"))
    }
    if($Target -eq 'All' -and [IO.File]::Exists("$root\tests\Tickets.ps1")){
        . "$root\tests\Tickets.ps1"
        Test-QualitySources
    }
}finally{
    Pop-Location
    foreach($key in $old.Keys){[Environment]::SetEnvironmentVariable($key,$old[$key])}
}
