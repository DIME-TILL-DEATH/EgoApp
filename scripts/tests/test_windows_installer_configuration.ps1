[CmdletBinding()]
param()

$ErrorActionPreference = "Stop"
$root = (Resolve-Path (Join-Path $PSScriptRoot "..\..")).Path
$cmakePath = Join-Path $root "MainApplication\CMakeLists.txt"
$converterCmakePath = Join-Path $root "WavConverterShell\CMakeLists.txt"
$converterLibCmakePath = Join-Path $root "WavConverterLib\CMakeLists.txt"
$iconsQrcPath = Join-Path $root "MainApplication\icons.qrc"
$mainCppPath = Join-Path $root "MainApplication\main.cpp"
$templatePath = Join-Path $root "deploy_windows\template_script.iss"
$workflowPath = Join-Path $root ".github\workflows\ci.yml"

$cmake = Get-Content -LiteralPath $cmakePath -Raw
$converterCmake = Get-Content -LiteralPath $converterCmakePath -Raw
$converterLibCmake = Get-Content -LiteralPath $converterLibCmakePath -Raw
$iconsQrc = Get-Content -LiteralPath $iconsQrcPath -Raw
$mainCpp = Get-Content -LiteralPath $mainCppPath -Raw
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

$releaseOutputContract = 'RUNTIME_OUTPUT_DIRECTORY_RELEASE'
foreach ($source in @($cmake, $converterCmake, $converterLibCmake)) {
    if ($source -notmatch $releaseOutputContract) {
        throw "Windows runtime targets must emit Release binaries directly into deploy_windows/release."
    }
}
if ($converterLibCmake -notmatch 'ARCHIVE_OUTPUT_DIRECTORY_RELEASE') {
    throw "The Windows converter import library must use the Release deployment directory."
}

$deployPathContract = '\$\{CMAKE_SOURCE_DIR\}/deploy_windows'
foreach ($source in @($cmake, $converterCmake, $converterLibCmake)) {
    if ($source -notmatch $deployPathContract) {
        throw "Every Windows packaging target must stage into the repository deploy_windows directory."
    }
    if ($source -match '\$\{CMAKE_BINARY_DIR\}/deploy_windows') {
        throw "Windows Release artifacts must not be staged under the build directory."
    }
}

if ($iconsQrc -notmatch 'icons/EgoGig-App\.ico' -or
    $mainCpp -notmatch 'setWindowIcon\(QIcon\(QStringLiteral\(":/icons/EgoGig-App\.ico"\)\)\)') {
    throw "The EgoGIG application icon must be available through Qt resources and set on QGuiApplication."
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

if ($workflow -match 'build-release/deploy_windows|build-arm64-release/deploy_windows') {
    throw "CI must inspect Windows installer outputs in the repository deploy_windows directory."
}
if ($workflow -notmatch 'deploy_windows/bin/EgoGIG_Setup-x64\.exe' -or
    $workflow -notmatch 'deploy_windows/bin/EgoGIG_Setup-arm64\.exe') {
    throw "CI must verify x64 and ARM64 installers in deploy_windows/bin."
}
if ($workflow -notmatch 'converter_core_tests') {
    throw "CI must build and run the converter lifecycle regression test."
}

Write-Host "Windows installer staging, icon, architecture, and runtime contract tests passed."
