[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)]
    [ValidateSet(44100,48000,88200,96000,176400,192000)]
    [int]$ExpectedSampleRate,

    [Parameter(Mandatory=$true)]
    [ValidateSet(8192,4096,3072,2048,1536,1024,768,512,384,256,192,128,96,64,32)]
    [int]$ExpectedBufferSize,

    [string]$ExpectedBackendName = 'Yamaha Steinberg USB ASIO',

    [string]$RuntimeStatusExe = (Join-Path (Split-Path -Parent $PSScriptRoot) 'production\phase5-sample-rate-v0.35\build-sample-rate-x64\Release\InlineEqRuntimeStatus.exe'),

    [string]$LogPath = (Join-Path $env:TEMP 'InlineEQ_ASIO_Phase5_v0_35.log')
)

Set-StrictMode -Version 2.0
$ErrorActionPreference = 'Stop'

if (-not (Test-Path -LiteralPath $RuntimeStatusExe -PathType Leaf)) {
    throw "RuntimeStatus executable is missing: $RuntimeStatusExe"
}

$raw = & $RuntimeStatusExe status
if ($LASTEXITCODE -ne 0) {
    throw "InlineEqRuntimeStatus failed with exit code $LASTEXITCODE"
}

$status = @{}
foreach ($line in $raw) {
    if ($line -match '^([^=]+)=(.*)$') {
        $status[$matches[1]] = $matches[2]
    }
}

function Require-Key {
    param([Parameter(Mandatory=$true)][string]$Name)
    if (-not $status.ContainsKey($Name)) {
        throw "RuntimeStatus field is missing: $Name"
    }
}

foreach ($name in @(
    'streamActive',
    'backendConfiguredName',
    'sampleRate',
    'bufferSize',
    'callbackCount',
    'callbackMaximumUs',
    'callbackDeadlineUs',
    'callbackMaximumLoadPercent',
    'callbackDeadlineMisses'
)) {
    Require-Key -Name $name
}

$culture = [System.Globalization.CultureInfo]::InvariantCulture

$streamActive = [int]::Parse($status['streamActive'],$culture)
$sampleRate = [double]::Parse($status['sampleRate'],$culture)
$bufferSize = [int]::Parse($status['bufferSize'],$culture)
$callbackCount = [UInt64]::Parse($status['callbackCount'],$culture)
$callbackMaximumUs = [double]::Parse($status['callbackMaximumUs'],$culture)
$deadlineUs = [double]::Parse($status['callbackDeadlineUs'],$culture)
$callbackMaximumLoadPercent =
    [double]::Parse($status['callbackMaximumLoadPercent'],$culture)
$deadlineMisses = [UInt64]::Parse($status['callbackDeadlineMisses'],$culture)

if ($streamActive -ne 1) {
    throw "Expected streamActive=1, got $streamActive"
}

if ($status['backendConfiguredName'] -ne $ExpectedBackendName) {
    throw "Expected backend '$ExpectedBackendName', got '$($status['backendConfiguredName'])'"
}

if ([Math]::Abs($sampleRate - [double]$ExpectedSampleRate) -gt 0.01) {
    throw "Expected sampleRate=$ExpectedSampleRate, got $sampleRate"
}

if ($bufferSize -ne $ExpectedBufferSize) {
    throw "Expected bufferSize=$ExpectedBufferSize, got $bufferSize"
}

if ($callbackCount -eq 0) {
    throw 'Expected callbackCount > 0 for an active steady-state stream'
}

$requiredProductBufferSizes = @(
    4096,3072,2048,1536,1024,768,512,384,256,192,128,96,64
)
$bufferSizeClassification =
    if ($requiredProductBufferSizes -contains $ExpectedBufferSize) {
        'REQUIRED_PRODUCT_TARGET'
    }
    else {
        'BACKEND_OBSERVED_EXTENSION'
    }

$expectedDeadlineUs =
    ([double]$ExpectedBufferSize / [double]$ExpectedSampleRate) *
    1000000.0

if ([Math]::Abs($deadlineUs - $expectedDeadlineUs) -gt 0.01) {
    throw ("Callback deadline mismatch. Expected {0:F6} us, got {1:F6} us" -f
        $expectedDeadlineUs,$deadlineUs)
}

if ($deadlineMisses -ne 0) {
    throw "Expected callbackDeadlineMisses=0, got $deadlineMisses"
}

if (-not (Test-Path -LiteralPath $LogPath -PathType Leaf)) {
    throw "v0.35 log is missing: $LogPath"
}

$samplePattern =
    ('sampleRate={0} bufferSize={1}' -f
        $ExpectedSampleRate,
        $ExpectedBufferSize)

$preparedLine =
    Get-Content -LiteralPath $LogPath |
    Select-String -SimpleMatch 'EQ prepared preset=' |
    Where-Object { $_.Line -like "*$samplePattern*" } |
    Select-Object -Last 1

if ($null -eq $preparedLine) {
    throw "No matching EQ prepared log entry found for $ExpectedSampleRate Hz / $ExpectedBufferSize samples"
}

"V035_EXPECTED_SAMPLE_RATE=$ExpectedSampleRate"
"V035_EXPECTED_BUFFER_SIZE=$ExpectedBufferSize"
"V035_BUFFER_SIZE_CLASSIFICATION=$bufferSizeClassification"
("V035_EXPECTED_DEADLINE_US={0:F6}" -f $expectedDeadlineUs)
"V035_RUNTIME_SAMPLE_RATE=$sampleRate"
"V035_RUNTIME_BUFFER_SIZE=$bufferSize"
"V035_RUNTIME_CALLBACK_COUNT=$callbackCount"
"V035_RUNTIME_CALLBACK_MAXIMUM_US=$callbackMaximumUs"
"V035_RUNTIME_CALLBACK_MAXIMUM_LOAD_PERCENT=$callbackMaximumLoadPercent"
"V035_RUNTIME_DEADLINE_US=$deadlineUs"
"V035_RUNTIME_DEADLINE_MISSES=$deadlineMisses"
"V035_PREPARED_LOG_MATCH=PASS"
"V035_STREAM_CONFIG=PASS"
