[CmdletBinding()]
param()

$ErrorActionPreference = "Stop"
$root = (Resolve-Path (Join-Path $PSScriptRoot "..\..")).Path
$cmakePath = Join-Path $root "MainApplication\CMakeLists.txt"
$templatePath = Join-Path $root "deploy_windows\template_script.iss"
$workflowPath = Join-Path $root ".github\workflows\ci.yml"

$cmake = Get-Content -LiteralPath $cmakePath -Raw
$template = Get-Content -LiteralPath $templatePath -Raw
$workflow = Get-Content -LiteralPath $workflowPath -Raw

$requiredCMakeContracts = @(
    'MATCHES "\^\(arm64\|aarch64\)\$"',
    'set\(EGOGIG_WINDOWS_ARCH "arm64"\)',
    'set\(EGOGIG_INNO_ARCHITECTURE "arm64"\)',
    'MATCHES "\^\(x64\|amd64\|x86_64\)\$"',
    'set\(EGOGIG_WINDOWS_ARCH "x64"\)',
    'set\(EGOGIG_INNO_ARCHITECTURE "x64"\)',
    'VC_redist\.\$\{EGOGIG_WINDOWS_ARCH\}\.exe',
    'EGOGIG_VC_REDIST_PATH'
)
foreach ($pattern in $requiredCMakeContracts) {
    if ($cmake -notmatch $pattern) {
        throw "CMake Windows packaging contract is missing: $pattern"
    }
}

$requiredInstallerContracts = @(
    'VCRedistFileName "@EGOGIG_VC_REDIST_NAME@"',
    'ArchitecturesAllowed=@EGOGIG_INNO_ARCHITECTURE@',
    'ArchitecturesInstallIn64BitMode=@EGOGIG_INNO_ARCHITECTURE@',
    'OutputBaseFilename=EgoGIG_Setup-@EGOGIG_WINDOWS_ARCH@',
    'VisualStudio\\14\.0\\VC\\Runtimes\\@EGOGIG_WINDOWS_ARCH@',
    "case ResultCode of",
    '3010: NeedsRestart := True',
    '1638:'
)
foreach ($pattern in $requiredInstallerContracts) {
    if ($template -notmatch $pattern) {
        throw "Inno Setup architecture/runtime contract is missing: $pattern"
    }
}

if ($workflow -notmatch 'windows-11-arm') {
    throw "CI must retain native Windows ARM64 validation."
}
if ($workflow -notmatch 'EgoGIG_Setup-arm64\.exe') {
    throw "CI must verify the ARM64 installer artifact."
}
if ($workflow -notmatch 'VC_redist\.arm64\.exe') {
    throw "CI must verify the ARM64 VC++ redistributable."
}

Write-Host "Windows installer architecture/runtime contract tests passed."
