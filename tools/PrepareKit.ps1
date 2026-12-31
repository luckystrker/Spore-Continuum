$ErrorActionPreference='Stop'
$project=Split-Path -Parent $PSScriptRoot
$root="$project\.lab"
if($project -ne 'C:\SteamLibrary\steamapps\common\spore\SporeContinuum' -or ((Get-Item -LiteralPath $root).Attributes -band [IO.FileAttributes]::ReparsePoint)){throw 'Invalid build root'}
$kit="$root\ModAPI-Launcher-Kit-1.5.14"
$packages=[ordered]@{
  'microsoft.netframework.referenceassemblies.net48.1.0.3'='8A7E348538E7EB91351696911689F49E3D4F63F8BAB517432BBE159B8B1104A2'
  'newtonsoft.json.13.0.3'='872FC189E638AB1056555B03AAA38F68BCB54286E221AA646EB1129BABF63C77'
  'microsoft.visualstudio.interop.17.14.40260'='C449BE36A408CED4F27551CCCD0EF49790E7DA092CDE194AEC3F8CD5DD11E14A'
  'envdte80.17.12.40391'='840D73A54AF1EAEE37E857CB3DFAE672AC89B1A7E824ED4B83FE257495629A50'
}
function Get-Archive([string]$File,[string]$Uri,[string]$Hash) {
    if(!(Test-Path -LiteralPath $File)){Invoke-WebRequest -Uri $Uri -OutFile $File -TimeoutSec 90}
    if((Get-FileHash $File).Hash -ne $Hash){throw "Hash mismatch: $File"}
}
Get-Archive "$root\Kit-v1.5.14.zip" 'https://codeload.github.com/Spore-Community/ModAPI-Launcher-Kit/zip/refs/tags/v1.5.14' 'F3165F84B5771DF770CF90EF81AAB31C548137E784DC8BE26B09BDDE2709B6FB'
Get-Archive "$root\SporeModAPIlegacydlls.zip" 'https://github.com/Spore-Community/Spore-ModAPI/releases/download/v2.5.588/SporeModAPIlegacydlls.zip' '654c24a726aed27b83cba242d74d0ff345efadeaf52dcfeb34c7d248c7fde97f'
if(!(Test-Path -LiteralPath $kit)){[IO.Compression.ZipFile]::ExtractToDirectory("$root\Kit-v1.5.14.zip",$root)}
foreach ($pkg in $packages.Keys) {
    if($pkg -notmatch '^(.+)\.(\d+\.\d+\.\d+)$'){throw "Invalid NuGet ID"}
    $url="https://api.nuget.org/v3-flatcontainer/$($Matches[1])/$($Matches[2])/$pkg.nupkg"
    $archive="$root\$pkg.nupkg"
    Get-Archive $archive $url $packages[$pkg]
    $dest="$kit\packages\$pkg"
    if(!(Test-Path -LiteralPath $dest)){[IO.Compression.ZipFile]::ExtractToDirectory($archive,$dest)}
}
