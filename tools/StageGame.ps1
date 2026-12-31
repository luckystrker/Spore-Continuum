#requires -Version 7.2
$ErrorActionPreference='Stop'
$project=Split-Path -Parent $PSScriptRoot
$game=Split-Path -Parent $project
$root="$project\.lab"
if($project -ne 'C:\SteamLibrary\steamapps\common\spore\SporeContinuum'){throw 'Invalid build root'}
$kit="$root\ModAPI-Launcher-Kit-1.5.14"
$play="$project\play"
if(Get-Process -Name 'SporeApp','Spore ModAPI Launcher','Spore-Continuum' -ErrorAction SilentlyContinue){throw 'Close the game and launcher before updating'}
function Confirm-Folder([string]$Path) {
    if($Path -ne [IO.Path]::GetFullPath($Path) -or !$Path.StartsWith("$project\")){throw 'Invalid destination'}
    $current=$project
    foreach($part in $Path.Substring($project.Length+1).Split('\')){
        $current=[IO.Path]::Combine($current,$part)
        [void][IO.Directory]::CreateDirectory($current)
        if([IO.File]::GetAttributes($current) -band [IO.FileAttributes]::ReparsePoint){throw 'Redirected folder'}
    }
}
foreach($dir in 'Kit','Kit\mLibs','Kit\coreLibs','SporebinEP1'){Confirm-Folder "$play\$dir"}
function Write-Artifact($File,$Bytes) {
    if(!(Test-Path -LiteralPath $File)){
        $stream=[IO.File]::Open($File,'CreateNew','Write','None')
        try{$stream.Write($Bytes,0,$Bytes.Length)}finally{$stream.Dispose()}
        return
    }
    if([IO.File]::GetAttributes($File) -band [IO.FileAttributes]::ReparsePoint){throw 'Redirected output'}
    if([Convert]::ToHexString([Security.Cryptography.SHA256]::HashData([byte[]]$Bytes)) -eq (Get-FileHash -LiteralPath $File).Hash){return}
    $temp="$File.new-$([guid]::NewGuid())"
    [IO.File]::WriteAllBytes($temp,$Bytes)
    [IO.File]::Move($temp,$File,$true)
}
# Local working copy only. No commercial content goes in the repository or a release.
$steam=@{
    'SporeApp.exe'='3010A413F9A4A05EE9C4DE24756C1C94C7FB218F70CAD29BCF5BC0B4ABFA2466'
    'steam_api.dll'='7AC1090D725DCBD3580909D05258944AA98A6C13BA4FD3A17BD0E67E54252D06'
    'msvcr90.dll'='ED0170D3DE86DA33E02BFA1605EEC8FF6010583481B1C530843867C1939D2185'
    'Microsoft.VC90.CRT.manifest'='9E0220511D4EBDB014CC17ECB8319D57E3B0FEA09681A80D8084AA8647196582'
}
foreach($name in $steam.Keys){
    $original="$game\SporebinEP1\$name"
    if((Get-FileHash -LiteralPath $original).Hash -ne $steam[$name]){throw "Unknown game component: $name"}
    Write-Artifact "$play\SporebinEP1\$name" ([IO.File]::ReadAllBytes($original))
}
foreach ($name in 'envdte80.dll','Microsoft.VisualStudio.Imaging.Interop.14.0.DesignTime.dll','Microsoft.VisualStudio.Interop.dll','ModAPI.Common.dll','ModAPI.DLLInjector.dll','Newtonsoft.Json.dll','Spore ModAPI Launcher.exe','Spore ModAPI Launcher.exe.config') {
    Write-Artifact "$play\Kit\$name" ([IO.File]::ReadAllBytes("$kit\Output\$name"))
}
Write-Artifact "$play\Kit\LICENSE-Kit.txt" ([IO.File]::ReadAllBytes("$kit\LICENSE"))
Write-Artifact "$play\Kit\mLibs\Continuum.Tribe.dll" ([IO.File]::ReadAllBytes("$project\out\Continuum.Tribe.dll"))
foreach($name in 'SporeModAPIdlls','SporeModAPIlegacydlls'){
    $legacy=$name -like '*legacy*'
    $expected=if($legacy){'654c24a726aed27b83cba242d74d0ff345efadeaf52dcfeb34c7d248c7fde97f'}else{'2c4f56c78b0dbddb902cb5c3dc7b373bb027922e9c48c204cc02700cff211236'}
    if((Get-FileHash "$root\$name.zip").Hash -ne $expected){throw 'Unexpected runtime archive'}
    $z=[IO.Compression.ZipFile]::OpenRead("$root\$name.zip")
    try {
        $items=if($legacy){'SporeModAPI-steam_patched.dll'}else{'SporeModAPI.march2017.dll','SporeModAPI.lib'}
        foreach($file in $items) {
            $entry=$z.GetEntry($file);$stream=$entry.Open()
            $buf=[IO.MemoryStream]::new()
            try {
                $stream.CopyTo($buf)
                $dest=if($legacy){"$play\Kit\$file"}else{"$play\Kit\coreLibs\$file"}
                Write-Artifact $dest $buf.ToArray()
            } finally {$buf.Dispose();$stream.Dispose()}
        }
    } finally {$z.Dispose()}
}
# Build a closed list of launch artifacts. Runtime logs and caches are deliberately excluded.
$files=@('Kit\Spore ModAPI Launcher.exe','Kit\Spore ModAPI Launcher.exe.config','Kit\SporeModAPI-steam_patched.dll',
    'Kit\ModAPI.Common.dll','Kit\ModAPI.DLLInjector.dll','Kit\Newtonsoft.Json.dll','Kit\envdte80.dll','Kit\Microsoft.VisualStudio.Imaging.Interop.14.0.DesignTime.dll',
    'Kit\Microsoft.VisualStudio.Interop.dll','Kit\coreLibs\SporeModAPI.march2017.dll','Kit\coreLibs\SporeModAPI.lib','Kit\mLibs\Continuum.Tribe.dll')
$files+=@($steam.Keys|Sort-Object|ForEach-Object {"SporebinEP1\$_"})
$entries=$files|ForEach-Object {'    { @"'+$_+'", "'+(Get-FileHash -LiteralPath "$play\$_").Hash+'" },'}
$content=@('using System.Collections.Generic;','internal static class Inventory {','internal static readonly Dictionary<string,string> Items = new Dictionary<string,string>(System.StringComparer.OrdinalIgnoreCase) {')+$entries+@('};','}')
[IO.File]::WriteAllLines("$project\out\Inventory.cs",$content)
"Staged $($files.Count) components. Original install untouched."
