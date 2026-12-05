[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)]
    [ValidateScript({
        -not [double]::IsNaN([double]$_) -and
        -not [double]::IsInfinity([double]$_) -and
        [double]$_ -gt 0.0
    })]
    [double]$ExpectedSampleRate,

    [Parameter(Mandatory=$true)]
    [ValidateRange(1,2147483647)]
    [int]$ExpectedBufferSize,

    [string]$ExpectedBackendName = 'Yamaha Steinberg USB ASIO',

    [long]$ExpectedSampleType = 18,

    [string]$ExpectedFilterMode = 'EQUALIZER_APO_RBJ_Q',

    [ValidateRange(-1,64)]
    [int]$ExpectedFilterCount = -1,

    [string]$RuntimeStatusExe = (Join-Path (Split-Path -Parent $PSScriptRoot) 'production\phase5-release-universal-v0.39\build-release-universal-x64\Release\InlineEqRuntimeStatus.exe'),

    [string]$LogPath = (Join-Path $env:TEMP 'InlineEQ_ASIO_Phase5_v0_39.log')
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
    'sampleType',
    'activeGeneration',
    'activeSourceFnv1a64',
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
$sampleType = [long]::Parse($status['sampleType'],$culture)
$activeGeneration = [UInt64]::Parse($status['activeGeneration'],$culture)

$activeSourceFnvText = $status['activeSourceFnv1a64'].Trim()
if ($activeSourceFnvText -notmatch '^[0-9A-Fa-f]{16}
$callbackMaximumUs = [double]::Parse($status['callbackMaximumUs'],$culture)
$deadlineUs = [double]::Parse($status['callbackDeadlineUs'],$culture)
$callbackMaximumLoadPercent =
    [double]::Parse($status['callbackMaximumLoadPercent'],$culture)
$deadlineMisses = [UInt64]::Parse($status['callbackDeadlineMisses'],$culture)

if ($streamActive -ne 1) {
    throw "Expected streamActive=1, got $streamActive"
}

if ($ExpectedBackendName -and
    $status['backendConfiguredName'] -ne $ExpectedBackendName) {
    throw "Expected backend '$ExpectedBackendName', got '$($status['backendConfiguredName'])'"
}

if ([Math]::Abs($sampleRate - $ExpectedSampleRate) -gt 0.01) {
    throw "Expected sampleRate=$ExpectedSampleRate, got $sampleRate"
}

if ($bufferSize -ne $ExpectedBufferSize) {
    throw "Expected bufferSize=$ExpectedBufferSize, got $bufferSize"
}

if ($sampleType -ne $ExpectedSampleType) {
    throw "Expected sampleType=$ExpectedSampleType, got $sampleType"
}

if ($callbackCount -eq 0) {
    throw 'Expected callbackCount > 0 for an active steady-state stream'
}

$qualificationSampleRates = @(
    44100,48000,88200,96000,176400,192000
)
$sampleRateClassification = 'BACKEND_SUPPORTED_EXTENSION'
foreach ($referenceRate in $qualificationSampleRates) {
    if ([Math]::Abs($ExpectedSampleRate - [double]$referenceRate) -le 0.01) {
        $sampleRateClassification = 'QUALIFICATION_REFERENCE'
        break
    }
}

$qualificationBufferSizes = @(
    4096,3072,2048,1536,1024,768,512,384,256,192,128,96,64
)
$bufferSizeClassification =
    if ($qualificationBufferSizes -contains $ExpectedBufferSize) {
        'QUALIFICATION_REFERENCE'
    }
    else {
        'BACKEND_SUPPORTED_EXTENSION'
    }

$expectedDeadlineUs =
    ([double]$ExpectedBufferSize / $ExpectedSampleRate) *
    1000000.0

if ([Math]::Abs($deadlineUs - $expectedDeadlineUs) -gt 0.01) {
    throw ("Callback deadline mismatch. Expected {0:F6} us, got {1:F6} us" -f
        $expectedDeadlineUs,$deadlineUs)
}

if ($deadlineMisses -ne 0) {
    throw "Expected callbackDeadlineMisses=0, got $deadlineMisses"
}

if (-not (Test-Path -LiteralPath $LogPath -PathType Leaf)) {
    throw "v0.39 log is missing: $LogPath"
}

$preparedLine = $null
$preparedMatches =
    Get-Content -LiteralPath $LogPath |
    Select-String -SimpleMatch 'EQ prepared preset='

foreach ($match in $preparedMatches) {
    $line = $match.Line

    if ($line -notmatch 'sampleRate=([0-9eE+.-]+)\s+bufferSize=([0-9]+)') {
        continue
    }

    $loggedRate = 0.0
    $loggedBuffer = 0

    if (-not [double]::TryParse(
            $matches[1],
            [System.Globalization.NumberStyles]::Float,
            $culture,
            [ref]$loggedRate) -or
        -not [int]::TryParse(
            $matches[2],
            [System.Globalization.NumberStyles]::Integer,
            $culture,
            [ref]$loggedBuffer)) {
        continue
    }

    if ([Math]::Abs($loggedRate - $ExpectedSampleRate) -gt 0.01 -or
        $loggedBuffer -ne $ExpectedBufferSize) {
        continue
    }

    $loggedSampleType = $null
    if ($line -match '\bsampleType=(-?[0-9]+)\b') {
        $parsedSampleType = 0L
        if ([long]::TryParse(
                $matches[1],
                [System.Globalization.NumberStyles]::Integer,
                $culture,
                [ref]$parsedSampleType)) {
            $loggedSampleType = $parsedSampleType
        }
    }

    if ($null -eq $loggedSampleType -or
        $loggedSampleType -ne $ExpectedSampleType) {
        continue
    }

    if ($ExpectedFilterMode -and
        $line -notmatch ('\bfilterMode=' + [regex]::Escape($ExpectedFilterMode) + '\b')) {
        continue
    }

    $preparedLine = $line
}

if ($null -eq $preparedLine) {
    throw "No matching v0.39 EQ prepared log entry found for $ExpectedSampleRate Hz / $ExpectedBufferSize samples / sampleType $ExpectedSampleType"
}

$startupFilterCount = $null
$startupSourceFnv = $null

if ($preparedLine -match '\bfilters=([0-9]+)\b') {
    $startupFilterCount = [int]$matches[1]
}

if ($preparedLine -match '\bsourceFnv1a64=([0-9A-Fa-f]{16})\b') {
    $startupSourceFnv = [Convert]::ToUInt64($matches[1],16)
}

$currentFilterCount = $null
$filterCountEvidence = $null
$filterCountEvidenceLine = $null

$livePublishMatches =
    Get-Content -LiteralPath $LogPath |
    Select-String -SimpleMatch 'live preset published path='

foreach ($match in $livePublishMatches) {
    $line = $match.Line

    if ($line -notmatch '\bfilters=([0-9]+)\b') {
        continue
    }
    $candidateFilterCount = [int]$matches[1]

    if ($line -notmatch '\bsourceFnv1a64=([0-9A-Fa-f]{16})\b') {
        continue
    }
    $candidateSourceFnv = [Convert]::ToUInt64($matches[1],16)

    if ($candidateSourceFnv -ne $activeSourceFnv) {
        continue
    }

    $candidateGeneration = $null
    if ($line -match '\bgeneration=([0-9]+)\b') {
        $candidateGeneration = [UInt64]::Parse($matches[1],$culture)
    }

    # Prefer a publication that exactly matches the current active generation.
    # If a later restore republished the same committed source at a new generation,
    # the source identity still proves which committed preset is active.
    $currentFilterCount = $candidateFilterCount
    $filterCountEvidence = 'LIVE_APPLY_SOURCE_IDENTITY'
    $filterCountEvidenceLine = $line

    if ($null -ne $candidateGeneration -and
        $candidateGeneration -eq $activeGeneration) {
        $filterCountEvidence = 'LIVE_APPLY_GENERATION_AND_SOURCE_IDENTITY'
    }
}

if ($null -eq $currentFilterCount -and
    $null -ne $startupFilterCount -and
    $null -ne $startupSourceFnv -and
    $startupSourceFnv -eq $activeSourceFnv) {
    $currentFilterCount = $startupFilterCount
    $filterCountEvidence = 'STARTUP_SOURCE_IDENTITY'
    $filterCountEvidenceLine = $preparedLine
}

if ($ExpectedFilterCount -ge 0) {
    if ($null -eq $currentFilterCount) {
        throw ("Could not correlate the active runtime source identity {0:X16} " +
            "with startup or live-Apply filter-count evidence." -f
            $activeSourceFnv)
    }

    if ($currentFilterCount -ne $ExpectedFilterCount) {
        throw "Expected filters=$ExpectedFilterCount, got $currentFilterCount"
    }
}

"V039_EXPECTED_SAMPLE_RATE=$ExpectedSampleRate"
"V039_EXPECTED_BUFFER_SIZE=$ExpectedBufferSize"
"V039_EXPECTED_SAMPLE_TYPE=$ExpectedSampleType"
"V039_EXPECTED_FILTER_MODE=$ExpectedFilterMode"
"V039_SAMPLE_RATE_CLASSIFICATION=$sampleRateClassification"
"V039_BUFFER_SIZE_CLASSIFICATION=$bufferSizeClassification"
("V039_EXPECTED_DEADLINE_US={0:F6}" -f $expectedDeadlineUs)
"V039_RUNTIME_SAMPLE_RATE=$sampleRate"
"V039_RUNTIME_BUFFER_SIZE=$bufferSize"
"V039_RUNTIME_SAMPLE_TYPE=$sampleType"
"V039_RUNTIME_FILTER_MODE=$ExpectedFilterMode"
"V039_RUNTIME_ACTIVE_GENERATION=$activeGeneration"
("V039_RUNTIME_ACTIVE_SOURCE_FNV1A64={0:X16}" -f $activeSourceFnv)
if ($null -ne $currentFilterCount) {
    "V039_RUNTIME_FILTER_COUNT=$currentFilterCount"
    "V039_FILTER_COUNT_EVIDENCE=$filterCountEvidence"
}
"V039_RUNTIME_CALLBACK_COUNT=$callbackCount"
"V039_RUNTIME_CALLBACK_MAXIMUM_US=$callbackMaximumUs"
"V039_RUNTIME_CALLBACK_MAXIMUM_LOAD_PERCENT=$callbackMaximumLoadPercent"
"V039_RUNTIME_DEADLINE_US=$deadlineUs"
"V039_RUNTIME_DEADLINE_MISSES=$deadlineMisses"
"V039_PREPARED_LOG_MATCH=PASS"
"V039_STREAM_CONFIG=PASS"
) {
    throw "RuntimeStatus activeSourceFnv1a64 is malformed: $activeSourceFnvText"
}
$activeSourceFnv = [Convert]::ToUInt64($activeSourceFnvText,16)

$callbackCount = [UInt64]::Parse($status['callbackCount'],$culture)
$callbackMaximumUs = [double]::Parse($status['callbackMaximumUs'],$culture)
$deadlineUs = [double]::Parse($status['callbackDeadlineUs'],$culture)
$callbackMaximumLoadPercent =
    [double]::Parse($status['callbackMaximumLoadPercent'],$culture)
$deadlineMisses = [UInt64]::Parse($status['callbackDeadlineMisses'],$culture)

if ($streamActive -ne 1) {
    throw "Expected streamActive=1, got $streamActive"
}

if ($ExpectedBackendName -and
    $status['backendConfiguredName'] -ne $ExpectedBackendName) {
    throw "Expected backend '$ExpectedBackendName', got '$($status['backendConfiguredName'])'"
}

if ([Math]::Abs($sampleRate - $ExpectedSampleRate) -gt 0.01) {
    throw "Expected sampleRate=$ExpectedSampleRate, got $sampleRate"
}

if ($bufferSize -ne $ExpectedBufferSize) {
    throw "Expected bufferSize=$ExpectedBufferSize, got $bufferSize"
}

if ($sampleType -ne $ExpectedSampleType) {
    throw "Expected sampleType=$ExpectedSampleType, got $sampleType"
}

if ($callbackCount -eq 0) {
    throw 'Expected callbackCount > 0 for an active steady-state stream'
}

$qualificationSampleRates = @(
    44100,48000,88200,96000,176400,192000
)
$sampleRateClassification = 'BACKEND_SUPPORTED_EXTENSION'
foreach ($referenceRate in $qualificationSampleRates) {
    if ([Math]::Abs($ExpectedSampleRate - [double]$referenceRate) -le 0.01) {
        $sampleRateClassification = 'QUALIFICATION_REFERENCE'
        break
    }
}

$qualificationBufferSizes = @(
    4096,3072,2048,1536,1024,768,512,384,256,192,128,96,64
)
$bufferSizeClassification =
    if ($qualificationBufferSizes -contains $ExpectedBufferSize) {
        'QUALIFICATION_REFERENCE'
    }
    else {
        'BACKEND_SUPPORTED_EXTENSION'
    }

$expectedDeadlineUs =
    ([double]$ExpectedBufferSize / $ExpectedSampleRate) *
    1000000.0

if ([Math]::Abs($deadlineUs - $expectedDeadlineUs) -gt 0.01) {
    throw ("Callback deadline mismatch. Expected {0:F6} us, got {1:F6} us" -f
        $expectedDeadlineUs,$deadlineUs)
}

if ($deadlineMisses -ne 0) {
    throw "Expected callbackDeadlineMisses=0, got $deadlineMisses"
}

if (-not (Test-Path -LiteralPath $LogPath -PathType Leaf)) {
    throw "v0.39 log is missing: $LogPath"
}

$preparedLine = $null
$preparedMatches =
    Get-Content -LiteralPath $LogPath |
    Select-String -SimpleMatch 'EQ prepared preset='

foreach ($match in $preparedMatches) {
    $line = $match.Line

    if ($line -notmatch 'sampleRate=([0-9eE+.-]+)\s+bufferSize=([0-9]+)') {
        continue
    }

    $loggedRate = 0.0
    $loggedBuffer = 0

    if (-not [double]::TryParse(
            $matches[1],
            [System.Globalization.NumberStyles]::Float,
            $culture,
            [ref]$loggedRate) -or
        -not [int]::TryParse(
            $matches[2],
            [System.Globalization.NumberStyles]::Integer,
            $culture,
            [ref]$loggedBuffer)) {
        continue
    }

    if ([Math]::Abs($loggedRate - $ExpectedSampleRate) -gt 0.01 -or
        $loggedBuffer -ne $ExpectedBufferSize) {
        continue
    }

    $loggedSampleType = $null
    if ($line -match '\bsampleType=(-?[0-9]+)\b') {
        $parsedSampleType = 0L
        if ([long]::TryParse(
                $matches[1],
                [System.Globalization.NumberStyles]::Integer,
                $culture,
                [ref]$parsedSampleType)) {
            $loggedSampleType = $parsedSampleType
        }
    }

    if ($null -eq $loggedSampleType -or
        $loggedSampleType -ne $ExpectedSampleType) {
        continue
    }

    if ($ExpectedFilterMode -and
        $line -notmatch ('\bfilterMode=' + [regex]::Escape($ExpectedFilterMode) + '\b')) {
        continue
    }

    $preparedLine = $line
}

if ($null -eq $preparedLine) {
    throw "No matching v0.39 EQ prepared log entry found for $ExpectedSampleRate Hz / $ExpectedBufferSize samples / sampleType $ExpectedSampleType"
}

$preparedFilterCount = $null
if ($preparedLine -match '\bfilters=([0-9]+)\b') {
    $preparedFilterCount = [int]$matches[1]
}

if ($ExpectedFilterCount -ge 0) {
    if ($null -eq $preparedFilterCount) {
        throw 'Matching v0.39 EQ prepared log entry does not contain filters=<count>'
    }

    if ($preparedFilterCount -ne $ExpectedFilterCount) {
        throw "Expected filters=$ExpectedFilterCount, got $preparedFilterCount"
    }
}

"V039_EXPECTED_SAMPLE_RATE=$ExpectedSampleRate"
"V039_EXPECTED_BUFFER_SIZE=$ExpectedBufferSize"
"V039_EXPECTED_SAMPLE_TYPE=$ExpectedSampleType"
"V039_EXPECTED_FILTER_MODE=$ExpectedFilterMode"
"V039_SAMPLE_RATE_CLASSIFICATION=$sampleRateClassification"
"V039_BUFFER_SIZE_CLASSIFICATION=$bufferSizeClassification"
("V039_EXPECTED_DEADLINE_US={0:F6}" -f $expectedDeadlineUs)
"V039_RUNTIME_SAMPLE_RATE=$sampleRate"
"V039_RUNTIME_BUFFER_SIZE=$bufferSize"
"V039_RUNTIME_SAMPLE_TYPE=$sampleType"
"V039_RUNTIME_FILTER_MODE=$ExpectedFilterMode"
if ($null -ne $preparedFilterCount) {
    "V039_RUNTIME_FILTER_COUNT=$preparedFilterCount"
}
"V039_RUNTIME_CALLBACK_COUNT=$callbackCount"
"V039_RUNTIME_CALLBACK_MAXIMUM_US=$callbackMaximumUs"
"V039_RUNTIME_CALLBACK_MAXIMUM_LOAD_PERCENT=$callbackMaximumLoadPercent"
"V039_RUNTIME_DEADLINE_US=$deadlineUs"
"V039_RUNTIME_DEADLINE_MISSES=$deadlineMisses"
"V039_PREPARED_LOG_MATCH=PASS"
"V039_STREAM_CONFIG=PASS"
