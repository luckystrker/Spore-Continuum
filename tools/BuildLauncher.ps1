#requires -Version 7.2
$ErrorActionPreference='Stop'
$project=Split-Path -Parent $PSScriptRoot
if($project -ne 'C:\SteamLibrary\steamapps\common\spore\SporeContinuum'){throw 'Invalid build root'}
if(Get-Process -Name 'Spore-Continuum' -ErrorAction SilentlyContinue){throw 'Close the Continuum launcher first'}
$csc='C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\MSBuild\Current\Bin\Roslyn\csc.exe'
$net='C:\Windows\Microsoft.NET\Framework64\v4.0.30319'
$libs='mscorlib','System','System.Core','System.IO.Compression','System.Windows.Forms','System.Drawing','System.Xml'|ForEach-Object {"/r:$net\$_.dll"}
$source=Get-ChildItem -LiteralPath "$project\src\launcher" -File -Filter '*.cs' |ForEach-Object FullName
$old=$env:Path
try{
    $env:Path="C:\Windows\System32;C:\Windows;$net"
    $temp="$project\out\Spore-Continuum.exe"
    & $csc /noconfig /nostdlib+ /nologo /target:winexe /platform:x64 /utf8output /codepage:65001 /deterministic+ /warnaserror+ /optimize+ /debug- /langversion:latest "/out:$temp" @libs "$project\out\Inventory.cs" @source
    if($LASTEXITCODE){throw 'Launcher build failed'}
    $final="$project\Spore-Continuum.exe"
    if((Test-Path -LiteralPath $final) -and ([IO.File]::GetAttributes($final) -band [IO.FileAttributes]::ReparsePoint)){throw 'Redirected launcher'}
    [IO.File]::Move($temp,$final,$true)
    Get-FileHash -LiteralPath $final
} finally {$env:Path=$old}
