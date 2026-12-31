#requires -Version 7.2
param([switch]$Public)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
if($root -cne 'C:\SteamLibrary\steamapps\common\spore\SporeContinuum'){throw 'Invalid root'}
function Assert-ReleasePath([string]$Path) {
    if(!$Path.StartsWith("$root\") -or $Path -cne [IO.Path]::GetFullPath($Path)){throw "Path: $Path"}
    $current='C:\'
    foreach($part in $Path.Substring(3).Split('\')){
        $current=[IO.Path]::Combine($current,$part)
        try{if([IO.File]::GetAttributes($current) -band [IO.FileAttributes]::ReparsePoint){throw 'Redirected folder'}}
        catch [IO.DirectoryNotFoundException]{break}
        catch [IO.FileNotFoundException]{break}
    }
}
function Read-ReleaseHash([string]$Path) {
    Assert-ReleasePath $Path
    if(!(Test-Path -LiteralPath $Path -PathType Leaf)){throw "Missing: $Path"}
    (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash
}
$version='0.2.0'
$out="$root\out\dist-$([Guid]::NewGuid().ToString('N'))"
Assert-ReleasePath $out
$dest="$out\Spore-Continuum-$version"
$catalog=[Collections.Generic.List[string]]::new()
$files=[Collections.Generic.List[object]]::new()
$origins=Get-Content -Raw -Encoding utf8 -LiteralPath "$root\config\origins.json"|ConvertFrom-Json
$approval=@{}
if($Public){
    $path="$root\.local\release\approved.json"
    Assert-ReleasePath $path
    if(!(Test-Path -LiteralPath $path)){throw 'Missing exact release approval records'}
    $approval=Get-Content -LiteralPath $path -Raw -Encoding utf8|ConvertFrom-Json -AsHashtable
    if($approval.version -ne $version -or !$approval.qaEvidence -or !$approval.files){throw 'Incomplete release approval'}
}
function Add-ReleaseEntry([string]$Key,[string]$Origin,[string]$InputFile,[bool]$Install=$true) {
    if($Key -match '(^[\\/]|:|\.\.|\.spo$|\.package$|^profiles\\|^\.)' -or ($files|Where-Object key -eq $Key)){throw 'Unexpected entry'}
    $spec=$origins|Where-Object id -eq $Origin
    if(!$spec){throw "No origin for $Key"}
    $hash=Read-ReleaseHash $InputFile
    $distribute=$Origin -ne 'Retail'
    $basis=$spec.notice
    if($Public -and $distribute){
        $record=$approval.files[$Key]
        if(!$record -or $record.sha256 -ne $hash -or !$record.basis -or !$record.notice -or $record.notice -notmatch '^[A-Za-z0-9._-]+\.txt$'){
            throw "Release review required for $Key"
        }
        $notice="$root\.local\release\$($record.notice)"
        if((Read-ReleaseHash $notice) -ne $record.noticeHash){throw 'Changed notice'}
        [void][IO.Directory]::CreateDirectory("$dest\notices")
        [IO.File]::Copy($notice,"$dest\notices\$($record.notice)",$true)
        $basis=$record.basis
    }
    $files.Add([ordered]@{key=$Key;sha256=$hash;origin=$Origin;source=$spec.source;included=$distribute;basis=$basis})
    if($Install){$catalog.Add('        { @"'+$Key+'", "'+$hash+'" },')}
    if($distribute){
        $to=if($Install){"$dest\files\$Key"}else{"$dest\$Key"}
        Assert-ReleasePath $to
        [void][IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($to))
        [IO.File]::Copy($InputFile,$to)
        if((Read-ReleaseHash $to) -ne $hash){throw 'Copy failed'}
    }
}
$kit='Spore ModAPI Launcher.exe','Spore ModAPI Launcher.exe.config','ModAPI.Common.dll','ModAPI.DLLInjector.dll','LICENSE-Kit.txt'
$api='coreLibs\SporeModAPI.march2017.dll','coreLibs\SporeModAPI.lib','SporeModAPI-steam_patched.dll'
$interop='envdte80.dll','Microsoft.VisualStudio.Imaging.Interop.14.0.DesignTime.dll','Microsoft.VisualStudio.Interop.dll'
$owners=[ordered]@{Kit=$kit;ModAPI=$api;Interop=$interop;Json=@('Newtonsoft.Json.dll');Continuum=@('mLibs\Continuum.Tribe.dll')}
foreach($id in $owners.Keys){foreach($file in $owners[$id]){Add-ReleaseEntry "play\Kit\$file" $id "$root\play\Kit\$file"}}
foreach($file in 'SporeApp.exe','steam_api.dll','msvcr90.dll','Microsoft.VC90.CRT.manifest'){
    Add-ReleaseEntry "play\SporebinEP1\$file" 'Retail' "$root\play\SporebinEP1\$file"
}
foreach($file in 'Spore-Continuum.exe','PLAY.md','PLAY.en.md','config\tribe.json'){Add-ReleaseEntry $file 'Continuum' "$root\$file"}
$cs=@('using System.Collections.Generic;','internal static class Catalog {',('    internal const string Version="'+$version+'";'),
    '    internal static readonly Dictionary<string,string> Files=new Dictionary<string,string>{')+$catalog.ToArray()+@('    };','}')
[IO.File]::WriteAllLines("$out\Catalog.cs",$cs)
$compiler='C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\MSBuild\Current\Bin\Roslyn\csc.exe'
$net='C:\Windows\Microsoft.NET\Framework64\v4.0.30319'
$libs='mscorlib','System','System.Core','System.Windows.Forms','System.Drawing'|ForEach-Object {"/r:$net\$_.dll"}
$old=@{}
foreach($key in 'Path','TEMP','TMP'){$old[$key]=[Environment]::GetEnvironmentVariable($key)}
try{
    $env:Path="C:\Windows\System32;C:\Windows;$net"
    $env:TEMP=$env:TMP=$out
    & $compiler /noconfig /nostdlib+ /target:winexe /platform:x64 /utf8output /codepage:65001 /deterministic+ /warnaserror+ /optimize+ /debug- /langversion:latest "/out:$out\Setup.exe" @libs "$out\Catalog.cs" "$root\src\setup\Install.cs"
    if($LASTEXITCODE){throw 'Setup build failed'}
}finally{foreach($key in $old.Keys){[Environment]::SetEnvironmentVariable($key,$old[$key])}}
Add-ReleaseEntry 'Setup.exe' 'Continuum' "$out\Setup.exe" $false
if($Public){
    foreach($file in 'Source.zip','Notices.txt'){
        $src="$root\.local\release\$file"
        if((Read-ReleaseHash $src) -ne $approval.files[$file].sha256){throw 'Release source or notices changed'}
        if($file -eq 'Source.zip'){
            $z=[IO.Compression.ZipFile]::OpenRead($src)
            try{
                if(!$z.Entries.Count){throw 'Empty source'}
                foreach($entry in $z.Entries){
                    if($entry.FullName -match '(?i)(^[/\\]|[:]|(^|[/\\])(\.\.?|out|\.lab|\.local|\.git|profiles|play|steamapps|Steam|DataEP1)([/\\]|$)|\.(package|spo|dll|exe|lib|mp3|wav|ogg|bak|dmp)$)'){throw "Unexpected archive member: $($entry.FullName)"}
                }
            }finally{$z.Dispose()}
        }
        Add-ReleaseEntry $file 'Continuum' $src $false
    }
}
@{version=$version;channel=if($Public){'release-candidate'}else{'local-only'};files=$files}|ConvertTo-Json -Depth 7|Set-Content "$dest\manifest.json" -Encoding utf8
if(!$Public){[IO.File]::WriteAllText("$dest\LOCAL-ONLY.txt",'Local build. Redistribution and gameplay checks pending.')}
[IO.Compression.ZipFile]::CreateFromDirectory($dest,"$out\Continuum-$version.zip",'Optimal',$true)
Get-FileHash -LiteralPath "$out\Continuum-$version.zip"
