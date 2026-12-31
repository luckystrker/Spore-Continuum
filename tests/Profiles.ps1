#requires -Version 7.2
Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$module="$root\src\profile\Store.psm1"
$hostExe="$root\out\ProfileHost.exe"
$script:passed=0
function Check([bool]$ok,[string]$name) {
    if (!$ok){throw "FAIL $name"}
    $script:passed++
    Write-Output "ok $script:passed - $name"
}
function Reject([scriptblock]$action,[string]$message) {
    try {& $action|Out-Null} catch {
        if ($_.Exception.Message -like "*$message*"){return $true}
        throw
    }
    return $false
}
Import-Module $module -Force
foreach ($p in 'control','continuum') {Initialize-LabProfile $p}
foreach ($p in 'control','continuum','control') {
    & $hostExe $p
    Check ($LASTEXITCODE -eq 0) "x86 shared routing $p"
}
$lock=[IO.File]::Open("$root\.lab\profiles\continuum\session.lock",'Open','ReadWrite','None')
try {
    & $hostExe continuum
    Check ($LASTEXITCODE -eq 3) 'native host blocked by writer'
    & $hostExe control
    Check ($LASTEXITCODE -eq 0) 'other profile remains accessible'
} finally {$lock.Dispose()}
& $hostExe '..\outside'
Check ($LASTEXITCODE -eq 2) 'invalid profile rejected'

$run=[guid]::NewGuid()
Import-Module $module -Force -ArgumentList $run
$lab="$root\.lab\runs\$run"
$galaxy=[guid]::NewGuid()
$other=[guid]::NewGuid()
function Seed([string]$name) {
    Initialize-LabProfile $name
    $base="$lab\$name"
    [void][IO.Directory]::CreateDirectory("$base\AppData\Games\Game0")
    [void][IO.Directory]::CreateDirectory("$base\AppData\Preferences")
    [IO.File]::WriteAllText("$base\AppData\Games\Game0\star.mock","$name-star-1")
    [IO.File]::WriteAllText("$base\AppData\Preferences\settings.mock","$name-RU")
    [IO.File]::WriteAllText("$base\Creations\Существо.mock","$name-species")
    [IO.File]::WriteAllText("$base\Temp\omit.mock",'temporary')
}
function Fingerprint([string]$dir){
    ((Get-ChildItem -LiteralPath $dir -File -Recurse -Force|Sort-Object FullName|ForEach-Object {$_.FullName+(Get-FileHash -LiteralPath $_.FullName).Hash}) -join '|')
}
Seed control
Seed continuum
$world=@{campaigns=@(@{id='a';planet='Ocean';species='first'},@{id='b';planet='Ocean';species='second'});events=@('hunt');mods=@{probe='1'}}
Check ((Save-LabWorld control $other @{events=@('control')} 0) -eq 1) 'control generation'
$unchanged=Fingerprint "$lab\control"
Check ((Save-LabWorld continuum $galaxy $world 0) -eq 1) 'paired checkpoint'
$one=(Get-LabRecovery continuum $galaxy).world
Check ($one.state.campaigns.Count -eq 2 -and $one.state.campaigns[1].species -eq 'second') 'same planet names in separate campaigns'
$dir="$lab\continuum"
$history="$dir\history"
$star="$dir\AppData\Games\Game0\star.mock"
[IO.File]::WriteAllText($star,'continuum-star-2')
$world.events+=@('trade')
Check (Reject {Save-LabWorld continuum $galaxy $world 1 -SimulateCrash} 'Interrupted before') 'fault injected after game copy'
Import-Module $module -Force -ArgumentList $run
$result=@(Get-LabRecovery continuum $galaxy)
Check ($result.Count -eq 1 -and $result[0].valid -and $result[0].world.state.events.Count -eq 1) 'reopen ignores unfinished copy'
Check (Reject {Save-LabWorld continuum $galaxy $world 0} 'Stale write') 'stale writer blocked'
Check (Reject {Save-LabWorld continuum $other $world 1} 'Wrong identity') 'foreign galaxy blocked'
Check ((Save-LabWorld continuum $galaxy $world 1) -eq 2) 'retry publishes second generation'
Check ((Get-LabRecovery continuum $galaxy)[0].world.state.events.Count -eq 2) 'retry has one trade'
$commit="$history\g00000002\commit.json"
$original=[IO.File]::ReadAllBytes($commit)
$meta=[IO.File]::ReadAllText($commit)|ConvertFrom-Json -AsHashtable
$meta.schema=999
[IO.File]::WriteAllText($commit,($meta|ConvertTo-Json -Depth 20))
$unknown=Fingerprint "$history\g00000002"
Check (Reject {Save-LabWorld continuum $galaxy $world 2} 'Unsupported schema') 'newer schema stops save'
Check ($unknown -eq (Fingerprint "$history\g00000002")) 'unknown schema untouched'
[IO.File]::WriteAllBytes($commit,$original)
[IO.File]::WriteAllText("$history\g00000002\payload\AppData\Games\Game0\star.mock",'broken')
$result=@(Get-LabRecovery continuum $galaxy)
Check (!$result[0].valid -and $result[1].valid) 'only earlier generation accepted'
Check (Reject {Restore-LabWorld continuum $galaxy 2} 'Checksum mismatch') 'damaged restore refused'
$restored=Restore-LabWorld continuum $galaxy 1
Check (([IO.File]::ReadAllText("$restored\payload\AppData\Games\Game0\star.mock") -eq 'continuum-star-1') -and ([IO.File]::ReadAllText("$restored\payload\Creations\Существо.mock") -eq 'continuum-species')) 'star and creation restored together'
Check (([IO.File]::ReadAllText("$restored\payload\AppData\Preferences\settings.mock") -eq 'continuum-RU') -and !(Test-Path "$restored\payload\Temp")) 'preferences included, temporary files excluded'
Check ([IO.File]::ReadAllText($star) -eq 'continuum-star-2') 'restore does not replace live tree'
Check ($unchanged -ceq (Fingerprint "$lab\control")) 'control profile remained byte-identical'
Write-Output "PASS $script:passed | $run"
