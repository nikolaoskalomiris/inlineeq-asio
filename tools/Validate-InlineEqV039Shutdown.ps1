[CmdletBinding()]
param(
    [string]$CandidateDll = (Join-Path (Split-Path -Parent $PSScriptRoot) 'production\phase5-release-universal-v0.39\build-release-universal-x64\Release\InlineEqAsioProxyV039.dll'),

    [string]$ExpectedSha256 = '123C7D5AED33BC51C5A497AD3A108D28E0FF5D6FF236AD56947696E6AF0362F0',

    [Int64]$ExpectedBytes = 273920,

    [string]$LogPath = (Join-Path $env:TEMP 'InlineEQ_ASIO_Phase5_v0_39.log')
)

Set-StrictMode -Version 2.0
$ErrorActionPreference = 'Stop'

$repoRoot = Split-Path -Parent $PSScriptRoot
$auditScript = Join-Path $repoRoot 'tools\Audit-InlineEqRegistration.ps1'

if (-not (Test-Path -LiteralPath $CandidateDll -PathType Leaf)) {
    throw "Candidate v0.39 DLL is missing: $CandidateDll"
}

$file = Get-Item -LiteralPath $CandidateDll
$fullPath = [System.IO.Path]::GetFullPath($file.FullName)
$sha256 = (Get-FileHash -LiteralPath $fullPath -Algorithm SHA256).Hash

if ($file.Length -ne $ExpectedBytes) {
    throw "Candidate v0.39 byte count mismatch. Expected $ExpectedBytes, got $($file.Length): $fullPath"
}

if (-not [string]::Equals(
        $sha256,
        $ExpectedSha256,
        [System.StringComparison]::OrdinalIgnoreCase)) {
    throw "Candidate v0.39 SHA256 mismatch. Expected $ExpectedSha256, got $sha256"
}

if (-not (Test-Path -LiteralPath $auditScript -PathType Leaf)) {
    throw "Registration audit tool is missing: $auditScript"
}

& $auditScript -ExpectedDll $fullPath
if ($LASTEXITCODE -ne 0) {
    throw 'Canonical registration audit failed for pinned v0.39.'
}

if (-not (Test-Path -LiteralPath $LogPath -PathType Leaf)) {
    throw "v0.39 runtime log is missing: $LogPath"
}

$lines = @(Get-Content -LiteralPath $LogPath)
if ($lines.Count -eq 0) {
    throw "v0.39 runtime log is empty: $LogPath"
}

$disposeIndex = -1
$disposeRc = $null
$disposeFaultCode = $null
$disposeFaultCount = $null

for ($i = $lines.Count - 1; $i -ge 0; --$i) {
    if ($lines[$i] -match 'disposeBuffers rc=(-?\d+) bridgeFaultCode=(\d+) bridgeFaultCount=(\d+)') {
        $disposeIndex = $i
        $disposeRc = [Int64]$matches[1]
        $disposeFaultCode = [UInt64]$matches[2]
        $disposeFaultCount = [UInt64]$matches[3]
        break
    }
}

if ($disposeIndex -lt 0) {
    throw 'No v0.39 disposeBuffers telemetry found. Close the active ASIO host/stream first, then rerun this validator.'
}

$stopIndex = -1
$stopRc = $null
$stopFaultCode = $null
$stopFaultCount = $null

for ($i = $disposeIndex - 1; $i -ge 0; --$i) {
    if ($lines[$i] -match 'stop rc=(-?\d+) bridgeFaultCode=(\d+) bridgeFaultCount=(\d+)') {
        $stopIndex = $i
        $stopRc = [Int64]$matches[1]
        $stopFaultCode = [UInt64]$matches[2]
        $stopFaultCount = [UInt64]$matches[3]
        break
    }
}

if ($stopIndex -lt 0) {
    throw 'No v0.39 stop telemetry found before the latest disposeBuffers record.'
}

$telemetryIndex = -1
$callbackCount = $null
$deadlineMisses = $null
$maximumLoadPercent = $null

for ($i = $stopIndex - 1; $i -ge 0; --$i) {
    if ($lines[$i] -match 'callback telemetry count=(\d+).*misses=(\d+).*maxLoadPct=([0-9eE+.-]+)') {
        $telemetryIndex = $i
        $callbackCount = [UInt64]$matches[1]
        $deadlineMisses = [UInt64]$matches[2]
        $maximumLoadPercent = [double]::Parse(
            $matches[3],
            [System.Globalization.CultureInfo]::InvariantCulture)
        break
    }
}

if ($telemetryIndex -lt 0) {
    throw 'No v0.39 callback telemetry found before the latest stop record.'
}

if ($stopRc -ne 0) {
    throw "Latest v0.39 stop failed: rc=$stopRc"
}

if ($disposeRc -ne 0) {
    throw "Latest v0.39 disposeBuffers failed: rc=$disposeRc"
}

if ($stopFaultCode -ne 0 -or $stopFaultCount -ne 0) {
    throw "v0.39 callback bridge fault present at stop: code=$stopFaultCode count=$stopFaultCount"
}

if ($disposeFaultCode -ne 0 -or $disposeFaultCount -ne 0) {
    throw "v0.39 callback bridge fault present at disposeBuffers: code=$disposeFaultCode count=$disposeFaultCount"
}

if ($callbackCount -eq 0) {
    throw 'Latest stopped v0.39 stream did not process any callbacks.'
}

$deadlineMissClassification =
    if ($deadlineMisses -eq 0) {
        'ZERO'
    }
    else {
        'OBSERVED_NONBLOCKING'
    }

"V039_CANDIDATE_DLL=$fullPath"
"V039_CANDIDATE_BYTES=$($file.Length)"
"V039_CANDIDATE_SHA256=$sha256"
"V039_POST_STOP_CALLBACK_COUNT=$callbackCount"
"V039_POST_STOP_MAXIMUM_LOAD_PERCENT=$maximumLoadPercent"
"V039_POST_STOP_DEADLINE_MISSES=$deadlineMisses"
"V039_POST_STOP_DEADLINE_MISS_CLASSIFICATION=$deadlineMissClassification"
"V039_STOP_RC=$stopRc"
"V039_STOP_BRIDGE_FAULT_CODE=$stopFaultCode"
"V039_STOP_BRIDGE_FAULT_COUNT=$stopFaultCount"
"V039_DISPOSE_BUFFERS_RC=$disposeRc"
"V039_DISPOSE_BRIDGE_FAULT_CODE=$disposeFaultCode"
"V039_DISPOSE_BRIDGE_FAULT_COUNT=$disposeFaultCount"
'V039_CLEAN_STOP_DISPOSE=PASS'
'V039_LIVE_REGRESSION_SHUTDOWN=PASS'
