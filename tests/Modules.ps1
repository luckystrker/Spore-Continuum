#requires -Version 7.2
$ErrorActionPreference='Stop'
$project=Split-Path -Parent $PSScriptRoot
Import-Module "$project\src\profile\Preflight.psm1" -Force
$manifest=Get-Content -Raw -LiteralPath "$project\config\lab.json"|ConvertFrom-Json -AsHashtable
function ModuleSpec($id,$version='1.0',$requires=@{},$owns=@()) {
    @{id=$id;version=$version;requires=$requires;owns=$owns}
}
function Expect-Decision($name,$extra,$reason='') {
    $candidate=$manifest.Clone()
    $candidate.modules=@($manifest.modules)+$extra
    try {$null=Test-ModuleSet $candidate} catch {
        if (!$reason -or !$_.Exception.Message.StartsWith($reason)){throw}
        Write-Output "ok - $name blocked"
        return
    }
    if ($reason){throw "Not rejected: $name"}
    Write-Output "ok - $name accepted"
}
Expect-Decision 'only profile probe' @()
Expect-Decision 'duplicate' @($manifest.modules[0]) 'Duplicate'
$consumer=ModuleSpec 'consumer' '1' @{UPE='1.2.0'}
$upe=ModuleSpec 'UPE' '1.2.0'
Expect-Decision 'wrong UPE' @((ModuleSpec 'UPE' '2'),$consumer) 'Required earlier'
Expect-Decision 'wrong order' @($consumer,$upe) 'Required earlier'
Expect-Decision 'matching UPE' @($upe,$consumer)
$pair=@((ModuleSpec 'DiplomacyAndWarfare'),(ModuleSpec 'SAIC'))
Expect-Decision 'missing patch' $pair 'Missing patch'
Expect-Decision 'patched pair' ($pair+@(ModuleSpec 'SAICPatch'))
Expect-Decision 'same function' @((ModuleSpec 'A' '1' @{} @('IsAllied')),(ModuleSpec 'B' '1' @{} @('IsAllied'))) 'Conflict'
Expect-Decision 'competing profile' @((ModuleSpec 'LocalSavedata' '1' @{} @('Resource.Paths.RegisterDirectory'))) 'Conflict'
$first=ModuleSpec 'A'
$first.resources=@('00000001:0123ABCD:76543210')
$second=ModuleSpec 'B'
$second.resources=@('00000001:0123abcd:76543210')
Expect-Decision 'valid package key' @($first)
Expect-Decision 'same package key with different case' @($first,$second) 'Conflict'
$second.resources=@('00000001:0123abcd:76543210J')
Expect-Decision 'invalid package key' @($second) 'Invalid resource'
$manifest.loader=@($manifest.loader,$manifest.loader)
try {$null=Test-ModuleSet $manifest;throw 'Accepted two loaders'}catch{if($_.Exception.Message -ne 'Unsupported loader'){throw}}
Write-Output 'ok - two loaders blocked'
$manifest=Get-Content -Raw -LiteralPath "$project\config\tribe.json"|ConvertFrom-Json -AsHashtable
Expect-Decision 'Tribe runtime' @()
Expect-Decision 'extra module on custom runtime' @((ModuleSpec 'Other')) 'Invalid tribe preset'
Expect-Decision 'second writer in live preset' @((ModuleSpec 'Writer' '1' @{} @('Resource.Paths.RegisterDirectory'))) 'Conflict'
Expect-Decision 'second owner of campaign block' @((ModuleSpec 'Writer' '1' @{} @('Simulator.Strategy.C0727601'))) 'Conflict'
Write-Output 'PASS 17'
