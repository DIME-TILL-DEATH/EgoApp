[CmdletBinding()]
param()
$ErrorActionPreference = "Stop"
$patcher = Join-Path $PSScriptRoot "..\patch_sox_arm64_sources.ps1"
$temp = Join-Path ([System.IO.Path]::GetTempPath()) ("egogig-sox-source-patch-" + [guid]::NewGuid().ToString("N"))
try {
    $source = Join-Path $temp "source"
    $src = Join-Path $source "src"
    New-Item -ItemType Directory -Force -Path $src | Out-Null
    $cmake = Join-Path $src "CMakeLists.txt"
    @'
set(effects_srcs
  dither
  downsample
  earwax
  silence
  sinc
)
set(formats_srcs
  cvsd-fmt
  dat
  dvms-fmt
)
'@ | Set-Content -LiteralPath $cmake -Encoding utf8
    & $patcher -SourceDirectory $source
    $patched = Get-Content -LiteralPath $cmake -Raw
    foreach ($entry in @(
        @{ List = "effects_srcs"; Source = "dop" },
        @{ List = "effects_srcs"; Source = "sdm" },
        @{ List = "formats_srcs"; Source = "dsdiff" },
        @{ List = "formats_srcs"; Source = "dsf" }
    )) {
        $listPattern = "(?ms)set\($($entry.List)\s*\r?\n(.*?)(?:\r?\n\))"
        $match = [regex]::Match($patched, $listPattern)
        if (-not $match.Success) {
            throw "Expected source list '$($entry.List)' was not found."
        }
        $count = @($match.Groups[1].Value -split '\r?\n' | Where-Object { $_.Trim() -eq $entry.Source }).Count
        if ($count -ne 1) {
            throw "Expected exactly one '$($entry.Source)' entry in '$($entry.List)', found $count."
        }
    }
    & $patcher -SourceDirectory $source
    $secondPass = Get-Content -LiteralPath $cmake -Raw
    if ($secondPass -ne $patched) {
        throw "Applying the SoX source patch twice must be idempotent."
    }
    $drifted = Join-Path $temp "drifted"
    New-Item -ItemType Directory -Force -Path (Join-Path $drifted "src") | Out-Null
    @'
set(effects_srcs
  dither
  downsample
)
set(formats_srcs
  cvsd-fmt
  unknown-source-anchor
)
'@ | Set-Content -LiteralPath (Join-Path $drifted "src\CMakeLists.txt") -Encoding utf8
    $driftRejected = $false
    try {
        & $patcher -SourceDirectory $drifted
    }
    catch {
        $driftRejected = $true
    }
    if (-not $driftRejected) {
        throw "The patcher must reject an upstream CMake source-list layout it does not recognize."
    }
    Write-Host "SoX ARM64 source integration tests passed."
}
finally {
    Remove-Item -LiteralPath $temp -Recurse -Force -ErrorAction SilentlyContinue
}
