$ErrorActionPreference='Stop'
$project=Split-Path -Parent $PSScriptRoot
$root="$project\.lab"
if($project -ne 'C:\SteamLibrary\steamapps\common\spore\SporeContinuum'){throw 'Invalid build root'}
$vs='C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools'
$msbuild="$vs\MSBuild\Current\Bin\MSBuild.exe"
$sdk="$root\sdk\Spore ModAPI"
$source=[IO.File]::ReadAllText("$sdk\Spore ModAPI.vcxproj")
# Upstream has a developer-specific include directory and a C file only used by the core DLL.
$source=$source -replace '(?i);[A-Z]:\\Detours\\include\\',''
$source=$source.Replace('<ClCompile Include="3rdParty\zydis\Zydis.c" />','')
$source=$source.Replace('<ResourceCompile Include="SourceCode\DLL\VersionInfo.rc" />','')
if($source -match '(?i)[a-z]:\\'){throw 'Unexpected absolute path in SDK project'}
$source=$source.Replace('<WholeProgramOptimization>true</WholeProgramOptimization>','<WholeProgramOptimization>false</WholeProgramOptimization>')
$source=$source.Replace('<PreprocessorDefinitions>WIN32;NDEBUG;_LIB;', '<MultiProcessorCompilation>true</MultiProcessorCompilation><ProcessorNumber>4</ProcessorNumber><PreprocessorDefinitions>WIN32;NDEBUG;_LIB;')
$prj="$sdk\ContinuumBase.vcxproj"
[IO.File]::WriteAllText($prj,$source)
$originalPath=$env:Path
try {
    $env:Path="$vs\MSBuild\Current\Bin;C:\Windows\System32;C:\Windows;C:\Windows\Microsoft.NET\Framework\v4.0.30319"
    & $msbuild $prj /nologo /nr:false /v:minimal /p:Platform=Win32 /p:Configuration=Release /p:WindowsTargetPlatformVersion=10.0.22621.0 "/p:ForceImportBeforeCppTargets=$PSScriptRoot\KitCompile.props" *> "$root\base-build.log"
    if($LASTEXITCODE){
        Get-Content -LiteralPath "$root\base-build.log" |Select-String 'error|ошибка' |Select-Object -First 10
        throw 'SDK library build failed'
    }
    Get-Item "$root\sdk\lib\Release\SporeModAPIBase.lib" |Select-Object FullName,Length
} finally {$env:Path=$originalPath}
