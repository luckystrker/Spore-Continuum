#requires -Version 7.2
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
if($root -notmatch '^C:\\' -or [IO.Path]::GetFullPath($root) -ne $root){throw 'Invalid root'}
$format='%(?!%)(?:[-+ 0#]*)(?:[0-9]+|\*)?(?:\.(?:[0-9]+|\*))?[lhI64]*[disufgxX]'
$patterns='(?:\.t|\.say|\.textPair|T)\(\s*L?"((?:[^"\\]|\\.)*)"\s*,\s*L?"((?:[^"\\]|\\.)*)"\s*\)'
$rows=0
foreach($file in Get-ChildItem -LiteralPath "$root\src" -File -Recurse){
    if($file.Extension -notin '.h','.cpp','.cs'){continue}
    if($file.Attributes -band [IO.FileAttributes]::ReparsePoint){throw 'Redirected source'}
    $text=[IO.File]::ReadAllText($file.FullName, [Text.UTF8Encoding]::new($false,$true))
    foreach($match in [regex]::Matches($text,$patterns)){
        $ru=$match.Groups[1].Value;$en=$match.Groups[2].Value
        if([string]::IsNullOrWhiteSpace($ru) -ne [string]::IsNullOrWhiteSpace($en)){throw "Only one language in $file $ru"}
        $a=([regex]::Matches($ru,$format)|ForEach-Object Value) -join ' '
        $b=([regex]::Matches($en,$format)|ForEach-Object Value) -join ' '
        if($a -cne $b){throw "Different placeholders in $file $ru $en"}
        $rows++
    }
}
if($rows -lt 50){throw 'Unexpected localization coverage'}
"Checked $rows paired strings. Long names, widths and native fonts require in-game checks."
