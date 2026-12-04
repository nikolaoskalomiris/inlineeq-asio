param(
    [string]$StagingPath = ""
)

Set-StrictMode -Version 2.0
$ErrorActionPreference = "Stop"

$repoRoot = Split-Path -Parent $PSScriptRoot
$statusExe = Join-Path $repoRoot "production\phase3-control-services-v0.12\build-x64\Release\InlineEqRuntimeStatus.exe"

if ([string]::IsNullOrWhiteSpace($StagingPath)) {
    $stagingRoot = Join-Path $env:LOCALAPPDATA "InlineEQ\Staging"

    if (-not (Test-Path -LiteralPath $stagingRoot)) {
        throw "InlineEQ staging directory does not exist: $stagingRoot"
    }

    $candidate = @(
        Get-ChildItem -LiteralPath $stagingRoot -Filter "live-preset-*.json" -File |
        Sort-Object LastWriteTimeUtc -Descending |
        Select-Object -First 1
    )

    if ($candidate.Count -ne 1) {
        throw "Could not resolve exactly one most-recent live-preset staging file."
    }

    $StagingPath = $candidate[0].FullName
}

if (-not (Test-Path -LiteralPath $StagingPath)) {
    throw "Staging file does not exist: $StagingPath"
}

if (-not (Test-Path -LiteralPath $statusExe)) {
    throw "Runtime status client is missing: $statusExe"
}

$fnvType = "InlineEqApplyEvidenceV1.Fnv" -as [type]

if ($null -eq $fnvType) {
    Add-Type -TypeDefinition @'
using System;

namespace InlineEqApplyEvidenceV1
{
    public static class Fnv
    {
        public static ulong Fnv1a64(byte[] bytes)
        {
            unchecked
            {
                ulong value = 14695981039346656037UL;
                for (int i = 0; i < bytes.Length; ++i)
                {
                    value ^= bytes[i];
                    value *= 1099511628211UL;
                }
                return value;
            }
        }
    }
}
'@
}

$bytes = [System.IO.File]::ReadAllBytes($StagingPath)
$fnv = [InlineEqApplyEvidenceV1.Fnv]::Fnv1a64($bytes)
$fnvHex = $fnv.ToString("X16")
$text = [System.Text.Encoding]::UTF8.GetString($bytes)
$preset = $text | ConvertFrom-Json

$statusOut = Join-Path $env:TEMP ("InlineEQ_ApplyStatus_" + [Guid]::NewGuid().ToString("N") + ".txt")
$statusErr = Join-Path $env:TEMP ("InlineEQ_ApplyStatus_" + [Guid]::NewGuid().ToString("N") + ".err.txt")

$statusProcess = Start-Process `
    -FilePath $statusExe `
    -ArgumentList @("status") `
    -Wait `
    -PassThru `
    -NoNewWindow `
    -RedirectStandardOutput $statusOut `
    -RedirectStandardError $statusErr

$statusLines = @()
if (Test-Path -LiteralPath $statusOut) {
    $statusLines = @(Get-Content -LiteralPath $statusOut)
}

$statusErrorLines = @()
if (Test-Path -LiteralPath $statusErr) {
    $statusErrorLines = @(Get-Content -LiteralPath $statusErr)
}

$status = @{}
foreach ($line in $statusLines) {
    if ($line -match '^([^=]+)=(.*)$') {
        $status[$matches[1]] = $matches[2]
    }
}

"=== PHASE 3 APPLY PAYLOAD VALIDATION ==="
"STAGING_PATH=$StagingPath"
"STAGING_LAST_WRITE_UTC=$((Get-Item -LiteralPath $StagingPath).LastWriteTimeUtc.ToString('o'))"
"STAGING_BYTES=$($bytes.Length)"
"STAGING_FNV1A64=$fnvHex"

""
"=== EXACT STAGED PRESET VALUES ==="
"schema=$($preset.schema)"
"name=$($preset.name)"
"description=$($preset.description)"
"channels=$($preset.channels -join ',')"
"preampDb=$($preset.preampDb)"
"filterCount=$(@($preset.filters).Count)"

$filterIndex = 0
foreach ($filter in @($preset.filters)) {
    $filterIndex++
    "filter[$filterIndex].type=$($filter.type)"
    "filter[$filterIndex].frequencyHz=$($filter.frequencyHz)"
    "filter[$filterIndex].gainDb=$($filter.gainDb)"
    "filter[$filterIndex].q=$($filter.q)"
}

""
"=== RUNTIME STATUS ==="
"RUNTIME_STATUS_EXIT_CODE=$($statusProcess.ExitCode)"
$statusLines
$statusErrorLines

$streamPass = $false
if ($status.ContainsKey("streamActive")) {
    $streamPass = $status["streamActive"] -eq "1"
}

$fnvPass = $false
if ($status.ContainsKey("activeSourceFnv1a64")) {
    $runtimeFnv = $status["activeSourceFnv1a64"].Trim().ToUpperInvariant()
    $fnvPass = $runtimeFnv -eq $fnvHex
}

$preampPass = $false
if ($status.ContainsKey("activePreampDb")) {
    $runtimePreamp = [double]::Parse(
        $status["activePreampDb"],
        [Globalization.CultureInfo]::InvariantCulture)

    $stagedPreamp = [double]$preset.preampDb
    $preampPass = [Math]::Abs($runtimePreamp - $stagedPreamp) -le 0.0005
}

$generationPass = $false
if ($status.ContainsKey("activeGeneration")) {
    $generationPass = [UInt64]$status["activeGeneration"] -gt 1
}

""
"=== APPLY ACCEPTANCE ==="
"APPLY_STREAM_ACTIVE=$($streamPass.ToString().ToUpperInvariant())"
"APPLY_FNV_MATCH=$($fnvPass.ToString().ToUpperInvariant())"
"APPLY_PREAMP_MATCH=$($preampPass.ToString().ToUpperInvariant())"
"APPLY_GENERATION_ADVANCED=$($generationPass.ToString().ToUpperInvariant())"

$overall = $streamPass -and $fnvPass -and $preampPass -and $generationPass

if ($overall) {
    "APPLY_PAYLOAD_RUNTIME_MATCH=PASS"
}

if (-not $overall) {
    "APPLY_PAYLOAD_RUNTIME_MATCH=FAIL"
}

$proxyLog = Join-Path $env:TEMP "InlineEQ_ASIO_Phase3_v0_12.log"
if (Test-Path -LiteralPath $proxyLog) {
    ""
    "=== LATEST LIVE PUBLICATION LOG ==="

    $publishLines = @(
        Get-Content -LiteralPath $proxyLog |
        Select-String -SimpleMatch "live preset published" |
        Select-Object -Last 3
    )

    $publishLines |
        ForEach-Object {
            $_.Line
        }
}

Remove-Item -LiteralPath $statusOut -Force -ErrorAction SilentlyContinue
Remove-Item -LiteralPath $statusErr -Force -ErrorAction SilentlyContinue
