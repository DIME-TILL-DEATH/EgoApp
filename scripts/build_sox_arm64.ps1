[CmdletBinding()]
param(
    [string]$OutputDirectory = (Join-Path $PSScriptRoot "..\sox_lib\lib.msvc2022-arm64"),
    [string]$WorkDirectory = (Join-Path $env:TEMP "EgoGIG-SoX-ARM64")
)

$ErrorActionPreference = "Stop"

$SoxRepository = "https://github.com/mansr/sox.git"
$SoxCommit = "0be259eaa9ce3f3fa587a3ef0cf2c0b9c73167a2"
$SoxVersion = "14.4.2"
$SourceDirectory = Join-Path $WorkDirectory "source"
$BuildDirectory = Join-Path $WorkDirectory "build"
$HeaderPath = Join-Path $PSScriptRoot "..\sox_lib\include\sox.h"

function Invoke-Checked {
    param(
        [Parameter(Mandatory = $true)][string]$Executable,
        [Parameter(Mandatory = $true)][string[]]$Arguments
    )

    & $Executable @Arguments
    if ($LASTEXITCODE -ne 0) {
        throw "$Executable failed with exit code $LASTEXITCODE."
    }
}

if (-not (Test-Path $HeaderPath)) {
    throw "The tracked SoX public header is missing: $HeaderPath"
}

$header = Get-Content -Raw $HeaderPath
if ($header -notmatch 'SOX_LIB_VERSION_CODE\s+SOX_LIB_VERSION\(14,\s*4,\s*2\)') {
    throw "The tracked SoX header is not API version $SoxVersion. Review the upstream source pin before rebuilding."
}

if (-not (Test-Path (Join-Path $SourceDirectory ".git"))) {
    New-Item -ItemType Directory -Force -Path $WorkDirectory | Out-Null
    Invoke-Checked -Executable "git" -Arguments @("clone", "--filter=blob:none", "--no-checkout", $SoxRepository, $SourceDirectory)
}

Invoke-Checked -Executable "git" -Arguments @("-C", $SourceDirectory, "fetch", "--depth", "1", "origin", $SoxCommit)
Invoke-Checked -Executable "git" -Arguments @("-C", $SourceDirectory, "checkout", "--detach", $SoxCommit)

$upstreamConfig = Get-Content -Raw (Join-Path $SourceDirectory "src\soxconfig.h.cmake")
if ($upstreamConfig -notmatch '#define PACKAGE_VERSION "14\.4\.2"') {
    throw "The pinned SoX source no longer identifies itself as $SoxVersion."
}

$cmakeVersionText = (& cmake --version | Select-Object -First 1)
if ($LASTEXITCODE -ne 0 -or $cmakeVersionText -notmatch '(\d+)\.(\d+)\.') {
    throw "Unable to determine the installed CMake version."
}
$cmakeMajor = [int]$Matches[1]

$configureArguments = @(
    "-S", $SourceDirectory,
    "-B", $BuildDirectory,
    "-G", "Visual Studio 17 2022",
    "-A", "ARM64"
)
if ($cmakeMajor -ge 4) {
    $configureArguments += "-DCMAKE_POLICY_VERSION_MINIMUM=3.5"
}
Invoke-Checked -Executable "cmake" -Arguments $configureArguments

Invoke-Checked -Executable "cmake" -Arguments @(
    "--build", $BuildDirectory,
    "--config", "Release",
    "--target", "libsox", "gsm", "lpc10",
    "--parallel", "4"
)

function Find-ReleaseLibrary {
    param([Parameter(Mandatory = $true)][string]$Name)

    $candidate = Get-ChildItem -Path $BuildDirectory -Filter $Name -File -Recurse |
        Where-Object { $_.FullName -match '[\\/]Release[\\/]' } |
        Select-Object -First 1
    if (-not $candidate) {
        throw "The SoX ARM64 build did not produce $Name."
    }
    return $candidate.FullName
}

$dumpbinCommand = Get-Command "dumpbin.exe" -ErrorAction SilentlyContinue
if ($dumpbinCommand) {
    $dumpbin = $dumpbinCommand.Source
}
else {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
    if (-not (Test-Path $vswhere)) {
        throw "Unable to locate Visual Studio Installer's vswhere.exe."
    }
    $vsInstallPath = (& $vswhere -latest -products "*" -property installationPath | Select-Object -First 1)
    if (-not $vsInstallPath) {
        throw "Unable to locate a Visual Studio installation."
    }
    $dumpbinCommand = Get-ChildItem -Path (Join-Path $vsInstallPath "VC\Tools\MSVC") -Filter "dumpbin.exe" -File -Recurse |
        Where-Object { $_.FullName -match '[\\/]arm64[\\/]dumpbin\.exe$' } |
        Select-Object -First 1
$libraryMap = @{
    "libsox.lib" = (Find-ReleaseLibrary "libsox.lib")
    "libgsm.lib" = (Find-ReleaseLibrary "gsm.lib")
    "liblpc10.lib" = (Find-ReleaseLibrary "lpc10.lib")
}

New-Item -ItemType Directory -Force -Path $OutputDirectory | Out-Null
$manifest = @(
    "SoX $SoxVersion ARM64 static libraries",
    "Upstream: $SoxRepository",
    "Commit: $SoxCommit",
    "Built with: Visual Studio 2022 / CMake / ARM64",
    ""
)

foreach ($entry in $libraryMap.GetEnumerator()) {
    $destination = Join-Path $OutputDirectory $entry.Key
    Copy-Item -LiteralPath $entry.Value -Destination $destination -Force

    $headers = (& $dumpbin /headers $destination 2>&1 | Out-String)
    if ($LASTEXITCODE -ne 0 -or $headers -notmatch 'AA64 machine \(ARM64\)' -or $headers -match '8664 machine') {
        throw "$($entry.Key) does not contain only ARM64 COFF objects."
    }

    $hash = (Get-FileHash -LiteralPath $destination -Algorithm SHA256).Hash
    $manifest += "$($entry.Key) SHA-256: $hash"
}

Set-Content -LiteralPath (Join-Path $OutputDirectory "BUILD-MANIFEST.txt") -Value $manifest -Encoding utf8
Write-Host "Built and verified SoX $SoxVersion ARM64 libraries in $OutputDirectory"
 } |
        Select-Object -First 1
    if (-not $dumpbinCommand) {
        throw "Unable to locate the ARM64-targeting dumpbin.exe."
    }
    $dumpbin = $dumpbinCommand.FullName
}
$libraryMap = @{
    "libsox.lib" = (Find-ReleaseLibrary "libsox.lib")
    "libgsm.lib" = (Find-ReleaseLibrary "gsm.lib")
    "liblpc10.lib" = (Find-ReleaseLibrary "lpc10.lib")
}

New-Item -ItemType Directory -Force -Path $OutputDirectory | Out-Null
$manifest = @(
    "SoX $SoxVersion ARM64 static libraries",
    "Upstream: $SoxRepository",
    "Commit: $SoxCommit",
    "Built with: Visual Studio 2022 / CMake / ARM64",
    ""
)

foreach ($entry in $libraryMap.GetEnumerator()) {
    $destination = Join-Path $OutputDirectory $entry.Key
    Copy-Item -LiteralPath $entry.Value -Destination $destination -Force

    $headers = (& $dumpbin /headers $destination 2>&1 | Out-String)
    if ($LASTEXITCODE -ne 0 -or $headers -notmatch 'AA64 machine \(ARM64\)' -or $headers -match '8664 machine') {
        throw "$($entry.Key) does not contain only ARM64 COFF objects."
    }

    $hash = (Get-FileHash -LiteralPath $destination -Algorithm SHA256).Hash
    $manifest += "$($entry.Key) SHA-256: $hash"
}

Set-Content -LiteralPath (Join-Path $OutputDirectory "BUILD-MANIFEST.txt") -Value $manifest -Encoding utf8
Write-Host "Built and verified SoX $SoxVersion ARM64 libraries in $OutputDirectory"
 } |
        Select-Object -First 1
$libraryMap = @{
    "libsox.lib" = (Find-ReleaseLibrary "libsox.lib")
    "libgsm.lib" = (Find-ReleaseLibrary "gsm.lib")
    "liblpc10.lib" = (Find-ReleaseLibrary "lpc10.lib")
}

New-Item -ItemType Directory -Force -Path $OutputDirectory | Out-Null
$manifest = @(
    "SoX $SoxVersion ARM64 static libraries",
    "Upstream: $SoxRepository",
    "Commit: $SoxCommit",
    "Built with: Visual Studio 2022 / CMake / ARM64",
    ""
)

foreach ($entry in $libraryMap.GetEnumerator()) {
    $destination = Join-Path $OutputDirectory $entry.Key
    Copy-Item -LiteralPath $entry.Value -Destination $destination -Force

    $headers = (& $dumpbin /headers $destination 2>&1 | Out-String)
    if ($LASTEXITCODE -ne 0 -or $headers -notmatch 'AA64 machine \(ARM64\)' -or $headers -match '8664 machine') {
        throw "$($entry.Key) does not contain only ARM64 COFF objects."
    }

    $hash = (Get-FileHash -LiteralPath $destination -Algorithm SHA256).Hash
    $manifest += "$($entry.Key) SHA-256: $hash"
}

Set-Content -LiteralPath (Join-Path $OutputDirectory "BUILD-MANIFEST.txt") -Value $manifest -Encoding utf8
Write-Host "Built and verified SoX $SoxVersion ARM64 libraries in $OutputDirectory"
 } |
        Select-Object -First 1
    if (-not $dumpbinCommand) {
        throw "Unable to locate the ARM64-targeting dumpbin.exe."
    }
    $dumpbin = $dumpbinCommand.FullName
}
$libraryMap = @{
    "libsox.lib" = (Find-ReleaseLibrary "libsox.lib")
    "libgsm.lib" = (Find-ReleaseLibrary "gsm.lib")
    "liblpc10.lib" = (Find-ReleaseLibrary "lpc10.lib")
}

New-Item -ItemType Directory -Force -Path $OutputDirectory | Out-Null
$manifest = @(
    "SoX $SoxVersion ARM64 static libraries",
    "Upstream: $SoxRepository",
    "Commit: $SoxCommit",
    "Built with: Visual Studio 2022 / CMake / ARM64",
    ""
)

foreach ($entry in $libraryMap.GetEnumerator()) {
    $destination = Join-Path $OutputDirectory $entry.Key
    Copy-Item -LiteralPath $entry.Value -Destination $destination -Force

    $headers = (& $dumpbin /headers $destination 2>&1 | Out-String)
    if ($LASTEXITCODE -ne 0 -or $headers -notmatch 'AA64 machine \(ARM64\)' -or $headers -match '8664 machine') {
        throw "$($entry.Key) does not contain only ARM64 COFF objects."
    }

    $hash = (Get-FileHash -LiteralPath $destination -Algorithm SHA256).Hash
    $manifest += "$($entry.Key) SHA-256: $hash"
}

Set-Content -LiteralPath (Join-Path $OutputDirectory "BUILD-MANIFEST.txt") -Value $manifest -Encoding utf8
Write-Host "Built and verified SoX $SoxVersion ARM64 libraries in $OutputDirectory"
