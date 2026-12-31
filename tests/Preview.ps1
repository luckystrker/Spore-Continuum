# Diagnostic hit boxes only. These diagrams contain no in-game artwork or fonts.
# Files stay in .lab/quality. They are never presented as screenshots.
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$work="$root\.lab\quality"
if($root -ne 'C:\SteamLibrary\steamapps\common\spore\SporeContinuum'){throw 'Only C project supported'}
foreach($folder in ($root,"$root\.lab",$work)){
    if([IO.File]::GetAttributes($folder) -band [IO.FileAttributes]::ReparsePoint){throw 'Redirected folder'}
}
$pages=@{}
foreach($file in 'models','game-panels'){
    $data="$work\$file.tsv"
    if([IO.File]::GetAttributes($data) -band [IO.FileAttributes]::ReparsePoint){throw 'Redirected report'}
    foreach($line in [IO.File]::ReadLines($data)){
        $item=$line.Split([char]9)
        if($item[0] -eq '#'){
            $current=@{w=[int]$item[2];h=[int]$item[3];rows=[Collections.Generic.List[object]]::new()}
            $pages[$item[1]]=$current
        }else{$current.rows.Add($item)}
    }
}
function Export-HitBoxes([string]$Key,[string]$Name){
    $model=$pages[$Key];if(!$model){throw "Missing panel $Key"}
    $w=$model.w;$h=$model.h+52
    $svg=[Text.StringBuilder]::new()
    [void]$svg.AppendLine(('<svg xmlns="http://www.w3.org/2000/svg" width="{0}" height="{1}" viewBox="0 0 {0} {1}">' -f $w,$h))
    [void]$svg.AppendLine('<rect width="100%" height="100%" fill="white"/>')
    [void]$svg.AppendLine('<text x="12" y="20" font-family="monospace" font-size="12" font-weight="bold">ОТЛАДКА · Границы полей. Не кадр из Spore</text>')
    [void]$svg.AppendLine(('<text x="12" y="38" font-family="monospace" font-size="11">{0} / {1} × {2} px</text>' -f $Key,$w,$model.h))
    [void]$svg.AppendLine('<g transform="translate(0 52)" font-family="sans-serif" font-size="12">')
    foreach($row in $model.rows){
        $x=[int]$row[1];$y=[int]$row[2];$bw=[int]$row[3];$bh=[int]$row[4]
        $txt=[Security.SecurityElement]::Escape($row[9])
        $stroke=if($row[0] -eq '0'){'#bbb'}else{'#222'}
        $dash=if($row[5] -eq '0'){'3 2'}else{'none'}
        [void]$svg.AppendLine(('<rect x="{0}" y="{1}" width="{2}" height="{3}" stroke="{4}" stroke-dasharray="{5}" fill="none"/>' -f $x,$y,$bw,$bh,$stroke,$dash))
        [void]$svg.AppendLine(('<text x="{0}" y="{1}">{2}</text>' -f ($x+3),($y+16),$txt))
    }
    [void]$svg.AppendLine('</g></svg>')
    $target="$work\debug-bounds-$Name.svg"
    if([IO.File]::Exists($target) -and ([IO.File]::GetAttributes($target) -band [IO.FileAttributes]::ReparsePoint)){throw 'Redirected diagram'}
    [IO.File]::WriteAllText($target,$svg.ToString())
    $parsed=[xml][IO.File]::ReadAllText($target)
    if($parsed.svg.g.rect.Count -ne $model.rows.Count){throw 'Wrong number of controls'}
}
Export-HitBoxes 'RU/fight/0/0/0' 'Creature'
Export-HitBoxes 'RU/combat/0/0/0' 'Creature-Land'
Export-HitBoxes 'RU/combat/0/0/7' 'Grip'
Export-HitBoxes 'RU/dogfight/0/0/1' 'Reload'
Export-HitBoxes 'RU/dogfight/0/0/0' 'Flight'
Export-HitBoxes 'RU/creature/1/1/0' 'Ocean'
Export-HitBoxes 'RU/tribe/0/0/1' 'Tribe'
Export-HitBoxes 'RU/cities/0/0/1' 'City'
Export-HitBoxes 'RU/space/6/2/1' 'Equipment'
