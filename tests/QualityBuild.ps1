# Lists only trusted, explicitly named project components. Do not copy, load
# or run a launcher, game executable, SDK, installer or optional mod.
function Test-QualityLocation([string]$File){
    $full=[IO.Path]::GetFullPath($File)
    if($full -ne $File -or !$full.StartsWith("$root\",[StringComparison]::OrdinalIgnoreCase)){throw "Outside project: $File"}
    $current=$full
    do{
        if([IO.File]::GetAttributes($current) -band [IO.FileAttributes]::ReparsePoint){throw "Redirected path: $File"}
        $current=[IO.Path]::GetDirectoryName($current)
    }while($current -and $current.Length -gt 3)
}
function New-QualityInventory{
    $parts='Kit\Spore ModAPI Launcher.exe','Kit\Spore ModAPI Launcher.exe.config','Kit\SporeModAPI-steam_patched.dll',
        'Kit\ModAPI.Common.dll','Kit\ModAPI.DLLInjector.dll','Kit\Newtonsoft.Json.dll','Kit\envdte80.dll',
        'Kit\Microsoft.VisualStudio.Imaging.Interop.14.0.DesignTime.dll','Kit\Microsoft.VisualStudio.Interop.dll',
        'Kit\coreLibs\SporeModAPI.march2017.dll','Kit\coreLibs\SporeModAPI.lib','Kit\mLibs\Continuum.Tribe.dll',
        'SporebinEP1\Microsoft.VC90.CRT.manifest','SporebinEP1\msvcr90.dll','SporebinEP1\SporeApp.exe','SporebinEP1\steam_api.dll'
    $entries=foreach($name in $parts){
        $file=if($name -eq 'Kit\mLibs\Continuum.Tribe.dll'){"$out\Continuum.Tribe.dll"}else{"$root\play\$name"}
        Test-QualityLocation $file
        $digest=(Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash
        if($name -eq 'SporebinEP1\SporeApp.exe' -and $digest -ne '3010A413F9A4A05EE9C4DE24756C1C94C7FB218F70CAD29BCF5BC0B4ABFA2466'){throw 'Unsupported local GA build'}
        $payload["play\$name"]=$digest
        '    { @"'+$name+'", "'+$digest+'" },'
    }
    if($entries.Count -ne 16){throw 'Incomplete inventory'}
    $text=@('using System.Collections.Generic;','internal static class Inventory {','internal static readonly Dictionary<string,string> Items = new Dictionary<string,string>(System.StringComparer.OrdinalIgnoreCase) {')+$entries+@('};','}')
    [IO.File]::WriteAllLines($inventory,$text)
    Write-Output 'OK Inventory (16 hashes including the new DLL)'
}
function New-QualityCatalog{
    foreach($name in 'play\Kit\LICENSE-Kit.txt','Spore-Continuum.exe','PLAY.md','PLAY.en.md','config\tribe.json'){
        $file=if($name -eq 'Spore-Continuum.exe'){"$out\$name"}else{"$root\$name"}
        Test-QualityLocation $file
        $payload[$name]=(Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash
    }
    if($payload.Count -ne 21){throw 'Incomplete catalog'}
    $entries=foreach($key in $payload.Keys){'        { @"'+$key+'", "'+$payload[$key]+'" },'}
    $text=@('using System.Collections.Generic;','internal static class Catalog {','    internal const string Version="0.2.0";',
        '    internal static readonly Dictionary<string,string> Files=new Dictionary<string,string>{')+$entries+@('    };','}')
    [IO.File]::WriteAllLines("$out\Catalog.cs",$text)
    Write-Output 'OK Installer catalog (21 hashes, no distribution files)'
}
function Test-OfflineProfiles{
    $native=@($common |Where-Object {$_ -ne '/MD'})+('/MT','/O2','/DNDEBUG')
    Invoke-OfflineCommand 'Probe' "$x86\cl.exe" ($native+('/LD','/D_USRDLL','/DEXECUTABLE_TYPE=SPORE_STEAM','/DPATCHED_SPORE=1',"$root\src\profile\ProfileProbe.cpp","/Fo$out\Probe.obj","/Fe$out\Continuum.ProfileProbe.dll",'/link','/Brepro','detours.lib','SporeModAPI.lib','user32.lib'))
    Invoke-OfflineCommand 'HostBuild' "$x86\cl.exe" ($native+("$root\tests\ProfileHost.cpp","/Fo$out\Host.obj","/Fe$out\ProfileHost.exe",'/link','/Brepro'))
    $fresh="$out\q-$([Guid]::NewGuid().ToString('N').Substring(0,10))"
    if([IO.File]::Exists($fresh) -or [IO.Directory]::Exists($fresh)){throw 'Invalid test root'}
    $location='internal static class QualityPaths { internal const string Game=@"'+$fresh+'"; internal static bool Busy; }'
    [IO.File]::WriteAllText("$out\QualityPaths.cs",$location)
    $dirs=@(('constexpr wchar_t lab[]=LR"('+$fresh+'\SporeContinuum\.lab\profiles\)";'),
        ('constexpr wchar_t saves[]=LR"('+$fresh+'\SporeContinuum\profiles\)";'))
    [IO.File]::WriteAllLines("$out\QualityPaths.h",$dirs)
    Invoke-OfflineCommand 'TestHostBuild' "$x86\cl.exe" ($native+('/DCONTINUUM_PROFILE_SANDBOX',"/I$out","$root\tests\ProfileHost.cpp","/Fo$out\TestHost.obj","/Fe$out\QualityHost.exe",'/link','/Brepro'))
    Invoke-OfflineCommand 'ProfilesBuild' $csc ($dotnet+$libs+('/define:CONTINUUM_PROFILE_SANDBOX','/target:exe','/main:OfflineProfiles',"/out:$out\Profiles.exe",$inventory,"$out\QualityPaths.cs","$root\tests\OfflineProfiles.cs")+$source)
    Invoke-OfflineCommand 'Profiles' "$out\Profiles.exe" @()
}
