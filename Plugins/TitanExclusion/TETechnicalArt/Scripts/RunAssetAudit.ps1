[CmdletBinding()]
param(
    [string]$Editor,
    [string[]]$Paths = @('/Game','/TEShaderLibrary','/TEWeatherSystem'),
    [switch]$IncludeLegacy
)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '../../../..')).Path
$project = Join-Path $root 'TitanExclusion.uproject'
if (-not $Editor) {
    $install = Get-ItemProperty -LiteralPath 'HKLM:/SOFTWARE/EpicGames/Unreal Engine/5.8' -ErrorAction SilentlyContinue
    if ($install.InstalledDirectory) { $Editor = Join-Path $install.InstalledDirectory 'Engine/Binaries/Win64/UnrealEditor-Cmd.exe' }
    elseif ($env:UE_ENGINE_ROOT) { $Editor = Join-Path $env:UE_ENGINE_ROOT 'Engine/Binaries/Win64/UnrealEditor-Cmd.exe' }
    else { $Editor = 'E:/A_UnrealEngine/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe' }
}
if (-not (Test-Path -LiteralPath $Editor)) { throw '请使用 -Editor 指定 UE 5.8 UnrealEditor-Cmd.exe。' }
$log = Join-Path $root ('Saved/Logs/TitanAssetAudit-' + [Guid]::NewGuid().ToString('N') + '.log')
$extra = @()
if ($IncludeLegacy) { $extra += '-IncludeLegacy' }
& $Editor $project @extra '-run=TitanAssetAudit' "-AuditPaths=$($Paths -join ',')" '-unattended' '-nop4' '-nosound' '-AllowCommandletRendering' "-abslog=$log"
$code = $LASTEXITCODE
if (-not (Test-Path $log) -or -not (Select-String -LiteralPath $log -SimpleMatch 'TitanAssetAudit scanned=' -Quiet)) { exit 2 }
# 0 = clean or warnings only, 1 = rule violations, 2 = run/export failure
exit $code
