[CmdletBinding()]
param(
    [string]$VSWherePath,
    [switch]$RequireArm64
)

$ErrorActionPreference = "Stop"

if (-not $VSWherePath) {
    $vsWhereCandidates = @(
        (Join-Path ([Environment]::GetFolderPath("ProgramFilesX86")) "Microsoft Visual Studio\Installer\vswhere.exe"),
        (Join-Path $env:ProgramFiles "Microsoft Visual Studio\Installer\vswhere.exe")
    )
    $VSWherePath = $vsWhereCandidates | Where-Object { Test-Path $_ } | Select-Object -First 1
}
if (-not $VSWherePath -or -not (Test-Path $VSWherePath)) {
    throw "Unable to locate Visual Studio Installer's vswhere.exe."
}

$instancesJson = & $VSWherePath -latest -products "*" -format json
if ($LASTEXITCODE -is [int] -and $LASTEXITCODE -ne 0) {
    throw "vswhere failed with exit code $LASTEXITCODE."
}
$instances = @($instancesJson | ConvertFrom-Json)
if ($instances.Count -eq 0) {
    throw "No Visual Studio installation was found."
}

$instance = $instances | Select-Object -First 1
$majorVersion = [int]($instance.installationVersion.Split('.')[0])
$year = switch ($majorVersion) {
    17 { 2022 }
    18 { 2026 }
    19 { 2027 }
    default { throw "Unsupported Visual Studio major version '$majorVersion'." }
}
$generator = "Visual Studio $majorVersion $year"
$installPath = $instance.installationPath
$msbuild = Join-Path $installPath "MSBuild\Current\Bin\MSBuild.exe"
if (-not (Test-Path $msbuild)) {
    throw "Visual Studio MSBuild was not found at '$msbuild'."
}

$toolset = "v143"
$dumpbin = $null
if ($RequireArm64) {
    $msvcRoot = Join-Path $installPath "VC\Tools\MSVC"
    $toolsetDirectories = @(Get-ChildItem -Path $msvcRoot -Directory -ErrorAction SilentlyContinue |
        Where-Object { $_.Name -match '^14\.(3[0-9]|4[0-9])\.' } |
        Sort-Object Name -Descending)
    foreach ($directory in $toolsetDirectories) {
        $candidate = Get-ChildItem -Path $directory.FullName -Filter "dumpbin.exe" -File -Recurse |
            Where-Object { $_.FullName -match '[\\/]HostARM64[\\/]arm64[\\/]dumpbin\.exe$' } |
            Select-Object -First 1
        if ($candidate) {
            $dumpbin = $candidate.FullName
            break
        }
    }
    if (-not $dumpbin) {
        throw "The ARM64 MSVC v143 toolset and ARM64 dumpbin.exe were not found in '$msvcRoot'."
    }
}

[ordered]@{
    Version = $instance.installationVersion
    Generator = $generator
    Toolset = $toolset
    InstallPath = $installPath
    MSBuild = $msbuild
    Dumpbin = $dumpbin
} | ConvertTo-Json -Compress
