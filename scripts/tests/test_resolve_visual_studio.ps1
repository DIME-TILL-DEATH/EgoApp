[CmdletBinding()]
param()

$ErrorActionPreference = "Stop"
$helper = Join-Path $PSScriptRoot "..\resolve_visual_studio.ps1"
$temp = Join-Path ([System.IO.Path]::GetTempPath()) ("egogig-vs-resolver-" + [guid]::NewGuid().ToString("N"))

try {
    New-Item -ItemType Directory -Force -Path $temp | Out-Null
    $mockVsWhere = Join-Path $temp "vswhere.ps1"
    @'
param([switch]$latest, [string]$products, [string]$format)
@([pscustomobject]@{
    installationVersion = $env:EGOGIG_TEST_VS_VERSION
    installationPath = $env:EGOGIG_TEST_VS_PATH
}) | ConvertTo-Json -Compress
'@ | Set-Content -LiteralPath $mockVsWhere -Encoding utf8

    foreach ($case in @(
        @{ Version = "17.10.35207.163"; Expected = "Visual Studio 17 2022" },
        @{ Version = "18.12.12412.261"; Expected = "Visual Studio 18 2026" }
    )) {
        $install = Join-Path $temp ("vs-" + $case.Version)
        $msbuild = Join-Path $install "MSBuild\Current\Bin\MSBuild.exe"
        $dumpbin = Join-Path $install "VC\Tools\MSVC\14.44.35207\bin\HostARM64\arm64\dumpbin.exe"
        New-Item -ItemType Directory -Force -Path (Split-Path $msbuild), (Split-Path $dumpbin) | Out-Null
        New-Item -ItemType File -Force -Path $msbuild, $dumpbin | Out-Null

        $env:EGOGIG_TEST_VS_VERSION = $case.Version
        $env:EGOGIG_TEST_VS_PATH = $install
        $resultJson = & $helper -VSWherePath $mockVsWhere -RequireArm64
        $result = $resultJson | ConvertFrom-Json
        if ($result.Generator -ne $case.Expected) {
            throw "Expected '$($case.Expected)', got '$($result.Generator)'."
        }
        if ($result.Toolset -ne "v143" -or $result.Dumpbin -ne $dumpbin -or $result.MSBuild -ne $msbuild) {
            throw "Visual Studio $($case.Version) did not resolve the expected ARM64 v143 tools."
        }
    }

    $env:EGOGIG_TEST_VS_VERSION = "20.0.1.0"
    $unsupportedRejected = $false
    try {
        $null = & $helper -VSWherePath $mockVsWhere
    }
    catch {
        $unsupportedRejected = $true
    }
    if (-not $unsupportedRejected) {
        throw "An unsupported Visual Studio major version was accepted."
    }

    Write-Host "Visual Studio resolver tests passed."
}
finally {
    Remove-Item Env:EGOGIG_TEST_VS_VERSION -ErrorAction SilentlyContinue
    Remove-Item Env:EGOGIG_TEST_VS_PATH -ErrorAction SilentlyContinue
    Remove-Item -LiteralPath $temp -Recurse -Force -ErrorAction SilentlyContinue
}
