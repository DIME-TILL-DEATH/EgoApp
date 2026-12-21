[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [string]$SourceDirectory
)
$ErrorActionPreference = "Stop"
$cmakePath = Join-Path $SourceDirectory "src\CMakeLists.txt"
if (-not (Test-Path -LiteralPath $cmakePath)) {
    throw "The pinned SoX source is missing src/CMakeLists.txt: $cmakePath"
}
function Add-SourceToList {
    param(
        [Parameter(Mandatory = $true)][string]$Content,
        [Parameter(Mandatory = $true)][string]$ListName,
        [Parameter(Mandatory = $true)][string]$SourceName,
        [Parameter(Mandatory = $true)][string]$AfterSource
    )
    $pattern = "(?ms)(set\($([regex]::Escape($ListName))\s*\r?\n)(.*?)(\r?\n\))"
    $match = [regex]::Match($Content, $pattern)
    if (-not $match.Success) {
        throw "The pinned SoX CMake file no longer contains the expected '$ListName' source list."
    }
    $lines = @($match.Groups[2].Value -split '\r?\n')
    if (@($lines | Where-Object { $_.Trim() -eq $SourceName }).Count -gt 0) {
        return $Content
    }
    $anchorIndex = -1
    for ($i = 0; $i -lt $lines.Count; $i++) {
        if ($lines[$i].Trim() -eq $AfterSource) {
            $anchorIndex = $i
            break
        }
    }
    if ($anchorIndex -lt 0) {
        throw "The pinned SoX '$ListName' list no longer contains insertion anchor '$AfterSource'."
    }
    $newline = [string][char]10
    if ($Content.Contains([string][char]13 + [string][char]10)) {
        $newline = [string][char]13 + [string][char]10
    }
    $updatedLines = [System.Collections.Generic.List[string]]::new()
    for ($i = 0; $i -lt $lines.Count; $i++) {
        $updatedLines.Add($lines[$i])
        if ($i -eq $anchorIndex) {
            $updatedLines.Add("  $SourceName")
        }
    }
    $replacement = $match.Groups[1].Value +
        [string]::Join($newline, $updatedLines) +
        $match.Groups[3].Value
    return $Content.Substring(0, $match.Index) +
        $replacement +
        $Content.Substring($match.Index + $match.Length)
}
$content = Get-Content -LiteralPath $cmakePath -Raw
$original = $content
# This SoX CMake snapshot omits modules that are nevertheless registered by
# formats.c/effects.c. Include the existing upstream sources; do not alter them.
$content = Add-SourceToList -Content $content -ListName "effects_srcs" -SourceName "dop" -AfterSource "downsample"
$content = Add-SourceToList -Content $content -ListName "effects_srcs" -SourceName "sdm" -AfterSource "silence"
$content = Add-SourceToList -Content $content -ListName "formats_srcs" -SourceName "dsdiff" -AfterSource "dat"
$content = Add-SourceToList -Content $content -ListName "formats_srcs" -SourceName "dsf" -AfterSource "dsdiff"
if ($content -ne $original) {
    $encoding = [System.Text.UTF8Encoding]::new($false)
    [System.IO.File]::WriteAllText($cmakePath, $content, $encoding)
    Write-Host "Added the missing SoX DSD/DoP/Sigma-Delta source files to src/CMakeLists.txt."
}
else {
    Write-Host "SoX DSD/DoP/Sigma-Delta source files are already registered."
}
