#requires -Version 7.2
Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
function Test-ModuleSet($Manifest) {
    if($Manifest.schema -ne 1 -or $Manifest.profile -cne 'continuum' -or
       @($Manifest.loader).Count -ne 1 -or $Manifest.loader.name -cne 'ModAPI Launcher Kit' -or
       $Manifest.loader.version -cne '1.5.14'){throw 'Unsupported loader'}
    $versions=@{}
    $owners=@{}
    foreach ($m in $Manifest.modules) {
        if ($m.id -notmatch '^[A-Za-z0-9._-]+$' -or $versions.ContainsKey($m.id)) {throw 'Duplicate or invalid module'}
        foreach ($dep in $m.requires.Keys) {
            if ($versions[$dep] -ne $m.requires[$dep] -or !$versions.ContainsKey($dep)) {throw "Required earlier: $dep $($m.requires[$dep])"}
        }
        foreach ($key in $m.owns) {
            if ($owners.ContainsKey($key)) {throw "Conflict: $key"}
            $owners[$key]=$m.id
        }
        if($m.ContainsKey('resources')){
            foreach($key in $m.resources){
                if($key -notmatch '^[0-9a-f]{8}:[0-9a-f]{8}:[0-9a-f]{8}$'){throw "Invalid resource $key"}
                $resource="DBPF.$key"
                if($owners.ContainsKey($resource)){throw "Conflict: $resource"}
                $owners[$resource]=$m.id
            }
        }
        $versions[$m.id]=$m.version
    }
    foreach ($rule in $Manifest.rules) {
        if (!@($rule.together|Where-Object {!$versions.ContainsKey($_)}).Count -and !$versions.ContainsKey($rule.needs)) {throw "Missing patch: $($rule.needs)"}
    }
    if ($versions.ContainsKey('Continuum.Tribe')) {
        if($versions['Continuum.Tribe'] -ne '0.2.0' -or $versions.Count -ne 1 -or
           $owners['Resource.Paths.RegisterDirectory'] -ne 'Continuum.Tribe' -or
           $owners['Simulator.Strategy.C0727602'] -ne 'Continuum.Tribe' -or
           $owners['Simulator.Strategy.C0727610'] -ne 'Continuum.Tribe' -or
           $owners['Simulator.Strategy.C0727601'] -ne 'Continuum.Tribe'){throw 'Invalid tribe preset'}
    } elseif ($versions['Continuum.ProfileProbe'] -ne '0.1.0' -or $owners['Resource.Paths.RegisterDirectory'] -ne 'Continuum.ProfileProbe'){throw 'Missing profile probe'}
    return $true
}
function Test-LocalEntry([string]$Path) {
    if ($Path -notmatch '^C:\\' -or $Path -ne [IO.Path]::GetFullPath($Path)) {return $false}
    $dir='C:\'
    foreach ($part in $Path.Substring(3).Split('\')) {
        $dir=[IO.Path]::Combine($dir,$part)
        try {if ([IO.File]::GetAttributes($dir) -band [IO.FileAttributes]::ReparsePoint){return $false}}catch{return $false}
    }
    return $true
}
function Get-Preflight {
    $project=Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
    $game=Split-Path -Parent $project
    if ($game -ne 'C:\SteamLibrary\steamapps\common\spore' -or !(Test-LocalEntry $project) -or ![Environment]::Is64BitProcess) {throw 'Unexpected environment'}
    $manifest=Get-Content -Raw -LiteralPath "$project\config\lab.json" | ConvertFrom-Json -AsHashtable
    $errors=[Collections.Generic.List[string]]::new()
    $exe="$game\SporebinEP1\SporeApp.exe"
    foreach ($file in $exe,"$game\Data\Spore_Game.package","$game\DataEP1\Spore_EP1_Data.package","$game\SporebinEP1\steam_api.dll") {
        if (!(Test-LocalEntry $file)) {throw "Missing or redirected: $file"}
    }
    $item=Get-Item -LiteralPath $exe
    $hash=(Get-FileHash -LiteralPath $exe).Hash
    if ($hash -ne $manifest.game.sha256 -or $item.Length -ne $manifest.game.bytes -or $item.VersionInfo.FileVersion -ne $manifest.game.version) {$errors.Add('GA_VERSION')}
    $vdf="C:\SteamLibrary\steamapps\appmanifest_24720.acf"
    if(Test-LocalEntry $vdf){
        $lines=[IO.File]::ReadAllText($vdf)
        if ($lines -notmatch '"appid"\s+"24720"' -or $lines -notmatch '"installdir"\s+"spore"'){$errors.Add('STEAM_GAME')}
    } else {$errors.Add('STEAM_GAME')}
    $names=@{'SPORE'='Data';'SPORE_EP1'='DataEP1';'SPORE Creepy and Cute Parts Pack'='bp1content';'SPORE(TM) Creepy & Cute Parts Pack'='bp1content'}
    foreach ($name in $names.Keys) {
        $wanted=$names[$name]
        $values=@(foreach($prefix in 'SOFTWARE','SOFTWARE\WOW6432Node'){
            $value=try {Get-ItemPropertyValue -LiteralPath "HKLM:\$prefix\Electronic Arts\$name" -Name 'DataDir' -ErrorAction SilentlyContinue} catch [System.Security.SecurityException] {$errors.Add('REGISTRY_UNREADABLE');$null}
            if ($value){$value.TrimEnd('\')}
        })
        if (!$values.Count -and $wanted -ne 'bp1content'){$errors.Add("MISSING_$wanted")}
        foreach ($value in $values) {if ($value -ne "$game\$wanted"){$errors.Add("REGISTRY_MISMATCH_$wanted")}}
    }
    if(Test-Path -LiteralPath "$game\SporebinEP1\dinput8.dll"){$errors.Add('CHECK_SECOND_LOADER')}
    $null=Test-ModuleSet $manifest
    $probe="$project\out\Continuum.ProfileProbe.dll"
    $probeHash=if(Test-LocalEntry $probe){(Get-FileHash -LiteralPath $probe).Hash}else{$errors.Add('PROBE_NOT_BUILT');$null}
    $errors.Add('NO_VERIFIED_PRIVATE_KIT')
    $errors.Add('EARLY_FILE_ACCESS_NOT_VERIFIED')
    [pscustomobject]@{
        gameVersion=$item.VersionInfo.FileVersion;gameSha256=$hash
        creepAndCuteFolder=(Test-LocalEntry "$game\bp1content")
        plannedLoader=$manifest.loader.name;plannedVersion=$manifest.loader.version
        probeSha256=$probeHash;blocks=@($errors|Sort-Object -Unique)
        launchAllowed=$false
    }
}
Export-ModuleMember -Function Test-ModuleSet,Get-Preflight
