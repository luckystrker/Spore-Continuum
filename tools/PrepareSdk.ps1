#requires -Version 7.2
$ErrorActionPreference='Stop'
$root=(Split-Path -Parent $PSScriptRoot)+'\.lab'
if ($root -ne 'C:\SteamLibrary\steamapps\common\spore\SporeContinuum\.lab') {throw 'Scope'}
[void][IO.Directory]::CreateDirectory($root)
if ([IO.File]::GetAttributes($root) -band [IO.FileAttributes]::ReparsePoint){throw 'Redirected lab'}
$commit='cd08919a6260ce7e1b1c1ac391cedccdd173e1df'
$zip="$root\sdk-$commit.zip"
if(!(Test-Path -LiteralPath $zip)){Invoke-WebRequest -Uri "https://codeload.github.com/Spore-Community/Spore-ModAPI/zip/$commit" -OutFile $zip -TimeoutSec 90}
if ((Get-FileHash $zip).Hash -ne 'AEB84E4F84DA1DC6FAD717F5B43BA2B5F9089594291C8B3950F8EE3EE02DBEA6') {throw 'SDK hash'}
$z=[IO.Compression.ZipFile]::OpenRead($zip)
foreach ($e in $z.Entries) {
 $prefix="Spore-ModAPI-$commit/"
 if(!$e.FullName.StartsWith($prefix)){throw 'Unexpected archive layout'}
 $path=$e.FullName.Substring($prefix.Length)
 if ($path -notmatch '^(Spore ModAPI|Detours|EASTL-3.02.01)/.*\.(h|hpp|inl|lib|vcxproj|cpp|inc)$'){continue}
 $to=[IO.Path]::GetFullPath("$root\sdk\$path")
 if (!$to.StartsWith("$root\sdk\")){throw 'Invalid SDK path'}
 if([IO.File]::Exists($to)){continue}
 [void][IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($to))
 [IO.Compression.ZipFileExtensions]::ExtractToFile($e,$to,$false)
}
$z.Dispose()
$zip="$root\SporeModAPIdlls.zip"
if(!(Test-Path -LiteralPath $zip)){Invoke-WebRequest -Uri "https://github.com/Spore-Community/Spore-ModAPI/releases/download/v2.5.588/SporeModAPIdlls.zip" -OutFile $zip -TimeoutSec 60}
if ((Get-FileHash $zip).Hash -ne '2c4f56c78b0dbddb902cb5c3dc7b373bb027922e9c48c204cc02700cff211236') {throw 'DLLs hash'}
$z=[IO.Compression.ZipFile]::OpenRead($zip); try {
    if (![IO.File]::Exists("$root\SporeModAPI.lib")) {
        [IO.Compression.ZipFileExtensions]::ExtractToFile($z.GetEntry("SporeModAPI.lib"),"$root\SporeModAPI.lib",$false)
    }
} finally {$z.Dispose()}
