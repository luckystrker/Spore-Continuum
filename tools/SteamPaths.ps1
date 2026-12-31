# Windows PowerShell 5.1 or later, 64-bit. No Steam or game startup.
[CmdletBinding()]
param([ValidateSet('Inspect','Apply','Restore')] [string]$Action='Inspect')
$ErrorActionPreference='Stop'
Set-StrictMode -Version Latest
if (![Environment]::Is64BitProcess) {throw 'Use 64-bit PowerShell'}
$game='C:\SteamLibrary\steamapps\common\spore'
$project="$game\SporeContinuum"
if ($PSScriptRoot -ne "$project\tools") {throw 'Unexpected project location'}
function Confirm-LocalItem([string]$Path) {
    if (!$Path.StartsWith('C:\') -or $Path -ne [IO.Path]::GetFullPath($Path)) {throw 'Invalid path'}
    $current='C:\'
    foreach ($part in $Path.Substring(3).Split('\')) {
        $current=[IO.Path]::Combine($current,$part)
        if ([IO.File]::GetAttributes($current) -band [IO.FileAttributes]::ReparsePoint) {throw 'Redirected path'}
    }
}
Confirm-LocalItem "$project\tools"
Confirm-LocalItem "$game\Data\Spore_Game.package"
Confirm-LocalItem "$game\DataEP1\Spore_EP1_Data.package"
Confirm-LocalItem "$game\SporebinEP1\SporeApp.exe"
Confirm-LocalItem "$game\24720_install.vdf"
if ((Get-FileHash -LiteralPath "$game\SporebinEP1\SporeApp.exe").Hash -ne '3010A413F9A4A05EE9C4DE24756C1C94C7FB218F70CAD29BCF5BC0B4ABFA2466') {throw 'GA changed'}
$expected=[ordered]@{SPORE="$game\Data\";SPORE_EP1="$game\DataEP1\"}
$prefix='SOFTWARE\WOW6432Node\Electronic Arts\'
$hive=[Microsoft.Win32.Registry]::LocalMachine
$old=[ordered]@{}
foreach($name in $expected.Keys){
    $key=$hive.OpenSubKey($prefix+$name)
    if (!$key) {throw "Missing $name"}
    try {
        if ($key.GetValueKind('DataDir') -ne [Microsoft.Win32.RegistryValueKind]::String) {throw 'Expected REG_SZ'}
        $old[$name]=$key.GetValue('DataDir')
        Write-Output "$name matches target: $($old[$name] -eq $expected[$name])"
    } finally {$key.Close()}
}
if ($Action -eq 'Inspect') {return}
if (Get-Process -Name 'SporeApp','Spore ModAPI Launcher' -ErrorAction SilentlyContinue) {throw 'Close Spore first'}
$dir="$project\.local"
[void][IO.Directory]::CreateDirectory($dir)
Confirm-LocalItem $dir
$backup="$dir\steam-datadir-before.json"
if ($Action -eq 'Apply' -and ![IO.File]::Exists($backup)) {
    $stream=[IO.File]::Open($backup,[IO.FileMode]::CreateNew,[IO.FileAccess]::Write,[IO.FileShare]::None)
    try {
        $bytes=[Text.Encoding]::UTF8.GetBytes(($old | ConvertTo-Json))
        $stream.Write($bytes,0,$bytes.Length)
        $stream.Flush($true)
    } finally {$stream.Dispose()}
}
Confirm-LocalItem $backup
$before=[IO.File]::ReadAllText($backup)|ConvertFrom-Json
$new=@{}
foreach($name in $expected.Keys){
    if ($before.$name -isnot [string] -or $before.$name -notmatch '^[A-Za-z]:\\[^:]+$') {throw 'Invalid original value'}
    if ($old[$name] -ne $before.$name -and $old[$name] -ne $expected[$name]) {throw "Unrelated change to $name"}
    $new[$name]=if($Action -eq 'Apply'){$expected[$name]}else{$before.$name}
}
$keys=@{}
$changed=@()
try {
    foreach ($name in $expected.Keys){
        if($new[$name] -eq $old[$name]){continue}
        $keys[$name]=$hive.OpenSubKey($prefix+$name,$true)
        if(!$keys[$name] -or $keys[$name].GetValue('DataDir') -ne $old[$name]) {throw "Cannot safely edit $name"}
    }
    foreach ($name in $keys.Keys){
        $keys[$name].SetValue('DataDir',$new[$name],[Microsoft.Win32.RegistryValueKind]::String)
        $changed+=$name
        if($keys[$name].GetValue('DataDir') -ne $new[$name]) {throw "Verification failed for $name"}
    }
    Write-Output "Verified. Changed values: $($changed.Count)"
} catch {
    foreach ($name in $changed){
        if($keys[$name].GetValue('DataDir') -eq $new[$name]){$keys[$name].SetValue('DataDir',$old[$name],[Microsoft.Win32.RegistryValueKind]::String)}
    }
    throw
} finally {
    foreach($key in $keys.Values){if($key){$key.Close()}}
}
