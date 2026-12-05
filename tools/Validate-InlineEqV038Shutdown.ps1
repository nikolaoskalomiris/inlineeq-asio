[CmdletBinding()]
param(
    [string]$CandidateDll = (Join-Path (Split-Path -Parent $PSScriptRoot) 'production\phase5-headroom-claim-v0.38\build-headroom-claim-x64\Release\InlineEqAsioProxyV038.dll'),

    [string]$ExpectedSha256 = '89BBB5A7CDF5FADAA0B5C422EE8296AA3AA435FD72554D661EC66F71C238873D',

    [Int64]$ExpectedBytes = 261120,

    [string]$LogPath = (Join-Path $env:TEMP 'InlineEQ_ASIO_Phase5_v0_38.log')
)

Set-StrictMode -Version 2.0
$ErrorActionPreference = 'Stop'

$repoRoot = Split-Path -Parent $PSScriptRoot
$auditScript = Join-Path $repoRoot 'tools\Audit-InlineEqRegistration.ps1'

if (-not (Test-Path -LiteralPath $CandidateDll -PathType Leaf)) {
    throw "Pinned v0.38 candidate DLL is missing: $CandidateDll"
}

$file = Get-Item -LiteralPath $CandidateDll
$fullPath = [System.IO.Path]::GetFullPath($file.FullName)
$sha256 = (Get-FileHash -LiteralPath $fullPath -Algorithm SHA256).Hash

if ($file.Length -ne $ExpectedBytes) {
    throw "Pinned v0.38 candidate byte count mismatch. Expected $ExpectedBytes, got $($file.Length): $fullPath"
}

if (-not [string]::Equals(
        $sha256,
        $ExpectedSha256,
        [System.StringComparison]::OrdinalIgnoreCase)) {
    throw "Pinned v0.38 candidate SHA256 mismatch. Expected $ExpectedSha256, got $sha256"
}

if (-not (Test-Path -LiteralPath $auditScript -PathType Leaf)) {
    throw "Registration audit tool is missing: $auditScript"
}

& $auditScript -ExpectedDll $fullPath
if ($LASTEXITCODE -ne 0) {
    throw 'Canonical registration audit failed for pinned v0.38.'
}

if (-not (Test-Path -LiteralPath $LogPath -PathType Leaf)) {
    throw "v0.38 runtime log is missing: $LogPath"
}

$lines = @(Get-Content -LiteralPath $LogPath)
if ($lines.Count -eq 0) {
    throw "v0.38 runtime log is empty: $LogPath"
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
    throw 'No v0.38 disposeBuffers telemetry found. Close the active ASIO host/stream first, then rerun this validator.'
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
    throw 'No v0.38 stop telemetry found before the latest disposeBuffers record.'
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
    throw 'No v0.38 callback telemetry found before the latest stop record.'
}

if ($stopRc -ne 0) {
    throw "Latest v0.38 stop failed: rc=$stopRc"
}

if ($disposeRc -ne 0) {
    throw "Latest v0.38 disposeBuffers failed: rc=$disposeRc"
}

if ($stopFaultCode -ne 0 -or $stopFaultCount -ne 0) {
    throw "v0.38 callback bridge fault present at stop: code=$stopFaultCode count=$stopFaultCount"
}

if ($disposeFaultCode -ne 0 -or $disposeFaultCount -ne 0) {
    throw "v0.38 callback bridge fault present at disposeBuffers: code=$disposeFaultCode count=$disposeFaultCount"
}

if ($callbackCount -eq 0) {
    throw 'Latest stopped v0.38 stream did not process any callbacks.'
}

$deadlineMissClassification =
    if ($deadlineMisses -eq 0) {
        'ZERO'
    }
    else {
        'OBSERVED_NONBLOCKING'
    }

"V038_CANDIDATE_DLL=$fullPath"
"V038_CANDIDATE_BYTES=$($file.Length)"
"V038_CANDIDATE_SHA256=$sha256"
"V038_POST_STOP_CALLBACK_COUNT=$callbackCount"
"V038_POST_STOP_MAXIMUM_LOAD_PERCENT=$maximumLoadPercent"
"V038_POST_STOP_DEADLINE_MISSES=$deadlineMisses"
"V038_POST_STOP_DEADLINE_MISS_CLASSIFICATION=$deadlineMissClassification"
"V038_STOP_RC=$stopRc"
"V038_STOP_BRIDGE_FAULT_CODE=$stopFaultCode"
"V038_STOP_BRIDGE_FAULT_COUNT=$stopFaultCount"
"V038_DISPOSE_BUFFERS_RC=$disposeRc"
"V038_DISPOSE_BRIDGE_FAULT_CODE=$disposeFaultCode"
"V038_DISPOSE_BRIDGE_FAULT_COUNT=$disposeFaultCount"
'V038_CLEAN_STOP_DISPOSE=PASS'
'V038_LIVE_REGRESSION_SHUTDOWN=PASS'
