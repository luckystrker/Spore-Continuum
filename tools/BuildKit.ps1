$ErrorActionPreference='Stop'
$project=Split-Path -Parent $PSScriptRoot
$root="$project\.lab"
if($project -ne 'C:\SteamLibrary\steamapps\common\spore\SporeContinuum'){throw 'Invalid build root'}
$kit="$root\ModAPI-Launcher-Kit-1.5.14"
# Rebuild only the project-local edition. Checked replacements keep the
# maintained Steam launch and loading implementation in upstream Kit.
function Format-KitForContinuum([string]$Kit,[string]$Archive) {
    $z=[IO.Compression.ZipFile]::OpenRead($Archive)
    try{
        $file='Spore ModAPI Launcher/Program.cs'
        $sr=[IO.StreamReader]::new($z.GetEntry("ModAPI-Launcher-Kit-1.5.14/$file").Open())
        try {$cs=$sr.ReadToEnd()} finally {$sr.Dispose()}
        $oldPath='SporebinPath = SporePath.GetSporebinEP1Path();'
        $updates='UpdateManager.CheckForUpdates();'
        if(!$cs.Contains($oldPath) -or !$cs.Contains($updates)){throw 'Unexpected Kit revision'}
        $guard='if (string.IsNullOrEmpty(Environment.GetEnvironmentVariable("CONTINUUM_SESSION")) || Permissions.IsAdministrator()) return;'
        $cs=$cs.Replace($updates,$guard)
        $cs=$cs.Replace($oldPath,'SporebinPath = Path.GetFullPath(Path.Combine(this.LauncherKitPath, "..", "SporebinEP1"));')
        [IO.File]::WriteAllText("$Kit\$file",$cs)
    } finally {$z.Dispose()}
}
Format-KitForContinuum $kit "$root\Kit-v1.5.14.zip"
$vs='C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools'
$msbuild="$vs\MSBuild\Current\Bin\MSBuild.exe"
$ref="$kit\packages\microsoft.netframework.referenceassemblies.net48.1.0.3\build\"
$originalPath=$env:Path
try {
    $env:Path="$vs\MSBuild\Current\Bin;C:\Windows\System32;C:\Windows;C:\Windows\Microsoft.NET\Framework\v4.0.30319"
    $flags=@('/nologo','/nr:false','/v:minimal','/p:Configuration=Release','/p:UseSharedCompilation=false','/p:WindowsTargetPlatformVersion=10.0.22621.0')
    & $msbuild "$kit\ModAPI.DLLInjector\ModAPI.DLLInjector.vcxproj" @flags /p:Platform=Win32 "/p:ForceImportBeforeCppTargets=$PSScriptRoot\KitCompile.props"
    if($LASTEXITCODE){throw 'Kit native dependency build failed'}
    & $msbuild "$kit\Spore ModAPI Launcher\Spore ModAPI Launcher.csproj" @flags /p:Platform=AnyCPU "/p:TargetFrameworkRootPath=$ref" /p:GenerateResourceMSBuildArchitecture=CurrentArchitecture /p:GenerateResourceMSBuildRuntime=CurrentRuntime
    if($LASTEXITCODE){throw 'Kit application build failed'}
} finally {$env:Path=$originalPath}
