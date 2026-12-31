[CmdletBinding()]
param([string]$Root=(Join-Path (Split-Path -Parent $PSScriptRoot) 'assets'))
$ErrorActionPreference='Stop'
function Check-AssetLocal([string]$InputPath) {
    $target=[IO.Path]::GetFullPath($InputPath)
    if(-not $target.StartsWith('C:\',[StringComparison]::OrdinalIgnoreCase) -or $target.Substring(3).Contains(':')) {throw 'Expected a local C path'}
    $path='C:\'
    foreach($piece in $target.Substring(3).Split('\',[StringSplitOptions]::RemoveEmptyEntries)){
        $path=[IO.Path]::Combine($path,$piece)
        if(([IO.File]::GetAttributes($path) -band [IO.FileAttributes]::ReparsePoint) -ne 0){throw 'Asset link rejected'}
    }
    return $target
}
$folder=Check-AssetLocal $Root
$manifest=Check-AssetLocal (Join-Path $folder 'provenance.json')
$declared=@{}
$records=@(Get-Content -LiteralPath $manifest -Encoding UTF8 -Raw|ConvertFrom-Json)
foreach($r in $records){
    if($r.file -notmatch '^[a-z0-9][a-z0-9_.-]*\.(svg|obj)$' -or $declared.ContainsKey($r.file) -or
       -not $r.creator -or -not $r.purpose -or -not $r.source){throw 'Invalid asset record'}
    $permitted=if($r.file.EndsWith('.svg')){@('hand-authored-svg')}else{@('hand-modelled','procedural-geometry')}
    if($r.method -notin $permitted){throw "Unsupported method for $($r.file)"}
    $file=Check-AssetLocal (Join-Path $folder $r.file)
    if($r.source -notmatch '^[a-z0-9][a-z0-9_.-]*\.(svg|obj|ps1)$'){throw 'Missing asset source'}
    $null=Check-AssetLocal (Join-Path $folder $r.source)
    $declared[$r.file]=$true
    $declared[$r.source]=$true
    if($r.file.EndsWith('.svg')){
        $opts=[Xml.XmlReaderSettings]::new()
        $opts.DtdProcessing=[Xml.DtdProcessing]::Prohibit
        $opts.XmlResolver=$null
        $reader=[Xml.XmlReader]::Create($file,$opts)
        try{
            while($reader.Read()){
                if($reader.NodeType -ne [Xml.XmlNodeType]::Element){continue}
                if($reader.LocalName -notin 'svg','title','desc','path','circle','line','polygon','g','rect','ellipse'){throw 'Only simple vector shapes are supported'}
                if($reader.LocalName -eq 'svg' -and $reader.GetAttribute('viewBox') -ne "0 0 $($r.width) $($r.height)"){throw 'SVG dimensions differ from the manifest'}
                if($reader.MoveToFirstAttribute()){
                    do {
                        if($reader.LocalName -match '^(on|style|href)' -or $reader.Value -match '(url\s*\(|data:|javascript:)'){throw 'Embedded or external asset'}
                    }while($reader.MoveToNextAttribute())
                    $null=$reader.MoveToElement()
                }
            }
        }finally{$reader.Dispose()}
    }else{
        if(Select-String -LiteralPath $file -Pattern '^\s*(mtllib|call|csh|usemap|shadow_obj|trace_obj)\s' -Quiet){throw 'External geometry reference'}
    }
    [pscustomobject]@{File=$r.file;Creator=$r.creator;Method=$r.method;SHA256=(Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash}
}
foreach($entry in Get-ChildItem -LiteralPath $folder -Force){
    if($entry.PSIsContainer -or ($entry.Name -ne 'provenance.json' -and -not $declared.ContainsKey($entry.Name))){throw "Missing source for $($entry.Name)"}
}
