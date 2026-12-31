#requires -Version 7.2
param([guid]$TestRun=[guid]::Empty)
Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
$script:project=Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
if ($script:project -ne 'C:\SteamLibrary\steamapps\common\spore\SporeContinuum') {throw 'Unexpected project location'}
$script:lab="$script:project\.lab\profiles"
if($TestRun -ne [guid]::Empty){$script:lab="$script:project\.lab\runs\$TestRun"}

function Confirm-LabPath([string]$Path,[switch]$Create) {
    if (!$Path.StartsWith("$script:lab\",[StringComparison]::Ordinal) -or
        $Path -cne [IO.Path]::GetFullPath($Path) -or $Path.Substring(3) -match '[:*?"<>|/]' ) {throw 'Outside lab'}
    $current='C:\'
    foreach ($part in $Path.Substring(3).Split('\')) {
        if (!$part -or $part.EndsWith('.') -or $part.EndsWith(' ')){throw 'Invalid segment'}
        $current=[IO.Path]::Combine($current,$part)
        try {$attr=[IO.File]::GetAttributes($current)} catch [IO.FileNotFoundException],[IO.DirectoryNotFoundException] {
            if (!$Create){throw}
            [void][IO.Directory]::CreateDirectory($current)
            $attr=[IO.File]::GetAttributes($current)
        }
        if ($attr -band [IO.FileAttributes]::ReparsePoint) {throw 'Redirected lab path'}
    }
}
function Initialize-LabProfile([ValidateSet('control','continuum')] [string]$Profile) {
    foreach ($dir in 'AppData','Creations','Temp','history') {Confirm-LabPath "$script:lab\$Profile\$dir" -Create}
}
function Open-ProfileLock([string]$Root) {
    Confirm-LabPath "$Root\history"
    $file="$Root\session.lock"
    if (Test-Path -LiteralPath $file){Confirm-LabPath $file}
    [IO.File]::Open($file,'OpenOrCreate','ReadWrite','None')
}
function Write-FreshFile([string]$File,[byte[]]$Bytes) {
    $stream=[IO.File]::Open($File,'CreateNew','Write','None')
    try {$stream.Write($Bytes,0,$Bytes.Length);$stream.Flush($true)} finally {$stream.Dispose()}
}
function Write-FreshJson([string]$File,$Value) {
    Write-FreshFile $File ([Text.Encoding]::UTF8.GetBytes((ConvertTo-Json -InputObject $Value -Depth 30 -Compress)))
}
function Get-LabTree([string]$Dir,[string]$Prefix='') {
    Confirm-LabPath $Dir
    foreach($item in Get-ChildItem -LiteralPath $Dir -Force) {
        if ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) {throw 'Redirected entry'}
        if ($item.PSIsContainer) {Get-LabTree $item.FullName "$Prefix$($item.Name)\"}
        else { "$Prefix$($item.Name)" }
    }
}
function Copy-LabTree([string]$From,[string]$To) {
    foreach($relative in Get-LabTree $From) {
        $dest="$To\$relative"
        Confirm-LabPath ([IO.Path]::GetDirectoryName($dest)) -Create
        $inputStream=[IO.File]::Open("$From\$relative",'Open','Read','Read')
        try {
            $outputStream=[IO.File]::Open($dest,'CreateNew','Write','None')
            try {$inputStream.CopyTo($outputStream); $outputStream.Flush($true)} finally {$outputStream.Dispose()}
        } finally {$inputStream.Dispose()}
    }
}
function Get-LabInventory([string]$Path) {
    $files=[ordered]@{}
    foreach($entry in (Get-LabTree $Path | Sort-Object -CaseSensitive)) {
        $files[$entry]=(Get-FileHash -LiteralPath "$Path\$entry" -Algorithm SHA256).Hash
    }
    return $files
}
function Read-Checkpoint([string]$Dir,[string]$Profile,[string]$Galaxy,[int]$Number) {
    Confirm-LabPath "$Dir\commit.json"
    $meta=[IO.File]::ReadAllText("$Dir\commit.json")|ConvertFrom-Json -AsHashtable
    if($meta.schema -ne 1){throw 'Unsupported schema'}
    if ($meta.profile -cne $Profile -or $meta.galaxy -cne $Galaxy -or $meta.generation -ne $Number){throw 'Wrong identity'}
    $files=Get-LabInventory "$Dir\payload"
    if ($files.Count -ne $meta.files.Count -or !$files.Contains('world.json')){throw 'Missing file'}
    foreach ($file in $files.Keys) {
        if ($files[$file] -cne $meta.files[$file]) {throw "Checksum mismatch ($file)"}
    }
    $world=[IO.File]::ReadAllText("$Dir\payload\world.json")|ConvertFrom-Json -AsHashtable
    if($world.schema -ne 1 -or $world.profile -cne $Profile -or $world.galaxy -cne $Galaxy -or $world.generation -ne $Number){throw 'Unpaired state'}
    return $world
}
function Get-Generations([string]$Root) {
    Get-ChildItem -LiteralPath "$Root\history" -Directory -Force | Where-Object {$_.Name -cmatch '^g[0-9]{8}$'} | Sort-Object Name -Descending
}
function Save-LabWorld {
    param([Parameter(Mandatory)][ValidateSet('control','continuum')][string]$Profile,
          [Parameter(Mandatory)][guid]$Galaxy,[Parameter(Mandatory)][hashtable]$State,
          [Parameter(Mandatory)][int]$ExpectedGeneration,[switch]$SimulateCrash)
    $root="$script:lab\$Profile"
    $lock=Open-ProfileLock $root
    try {
        $last=Get-Generations $root|Select-Object -First 1
        $n=if($last){[int]$last.Name.Substring(1)}else{0}
        if ($ExpectedGeneration -ne $n -or $n -ge 99999999){throw 'Stale write'}
        if ($last){$null=Read-Checkpoint $last.FullName $Profile $Galaxy $n}
        $n++
        $pending="$root\history\.pending-$([guid]::NewGuid())"
        $data="$pending\payload"
        Confirm-LabPath $data -Create
        foreach ($area in 'AppData','Creations') {
            Copy-LabTree "$root\$area" "$data\$area"
        }
        if(!(@(Get-LabTree "$data\AppData\Games\Game0").Count)){throw 'Empty Game0'}
        if ($SimulateCrash) {throw 'Interrupted before world.json'}
        $id=[ordered]@{schema=1;profile=$Profile;galaxy=$Galaxy.ToString();generation=$n}
        Write-FreshJson "$data\world.json" ($id+@{state=$State})
        Write-FreshJson "$pending\commit.json" ($id+@{files=Get-LabInventory $data})
        $null=Read-Checkpoint $pending $Profile $Galaxy $n
        [IO.Directory]::Move($pending,("$root\history\g{0:D8}" -f $n))
        return $n
    } finally {$lock.Dispose()}
}
function Get-LabRecovery {
    param([Parameter(Mandatory)][ValidateSet('control','continuum')][string]$Profile,[Parameter(Mandatory)][guid]$Galaxy)
    $root="$script:lab\$Profile"
    $lock=Open-ProfileLock $root
    try {
        foreach ($folder in Get-Generations $root) {
            $n=[int]$folder.Name.Substring(1)
            try {
                $world=Read-Checkpoint $folder.FullName $Profile $Galaxy $n
                [pscustomobject]@{generation=$n;valid=$true;reason='OK';world=$world}
            } catch {
                [pscustomobject]@{generation=$n;valid=$false;reason=$_.Exception.Message;world=$null}
            }
        }
    } finally {$lock.Dispose()}
}
function Restore-LabWorld {
    param([Parameter(Mandatory)][ValidateSet('control','continuum')][string]$Profile,
          [Parameter(Mandatory)][guid]$Galaxy,[Parameter(Mandatory)][int]$Generation)
    $root="$script:lab\$Profile"
    $lock=Open-ProfileLock $root
    try {
        $source="$root\history\g{0:D8}" -f $Generation
        $null=Read-Checkpoint $source $Profile $Galaxy $Generation
        $id=[guid]::NewGuid()
        $pending="$root\.restore-$id"
        $new="$root\recovered-$id"
        Confirm-LabPath $pending -Create
        Copy-LabTree $source $pending
        $null=Read-Checkpoint $pending $Profile $Galaxy $Generation
        [IO.Directory]::Move($pending,$new)
        return $new
    } finally {$lock.Dispose()}
}
Export-ModuleMember -Function Initialize-LabProfile,Save-LabWorld,Get-LabRecovery,Restore-LabWorld
