[CmdletBinding()]
param(
    [int]$LeadInSeconds = 3,
    [int]$DurationSeconds = 10,
    [double]$ExpectedSampleRate = 96000.0,
    [int]$ExpectedBufferSize = 64
)

Set-StrictMode -Version 2.0
$ErrorActionPreference = 'Stop'

if ($LeadInSeconds -lt 0) {
    throw 'LeadInSeconds must be zero or greater.'
}

if ($DurationSeconds -lt 1) {
    throw 'DurationSeconds must be at least 1.'
}

$repo = Split-Path -Parent $PSScriptRoot
$release = Join-Path $repo 'production\phase5-release-universal-v0.39\build-release-universal-x64\Release'
$runtimeStatus = Join-Path $release 'InlineEqRuntimeStatus.exe'

if (-not (Test-Path -LiteralPath $runtimeStatus -PathType Leaf)) {
    throw "Required phase-2 runtime status tool is missing: $runtimeStatus"
}

function Invoke-Status {
    $lines = @(& $runtimeStatus status)
    if ($LASTEXITCODE -ne 0) {
        throw "InlineEqRuntimeStatus failed with exit code $LASTEXITCODE"
    }

    $values = @{}
    foreach ($line in $lines) {
        $text = [string]$line
        if ($text -match '^([^=]+)=(.*)$') {
            $values[$matches[1]] = $matches[2]
        }
    }

    return $values
}

function Require-Key {
    param(
        [Parameter(Mandatory=$true)][hashtable]$Values,
        [Parameter(Mandatory=$true)][string]$Key
    )

    if (-not $Values.ContainsKey($Key)) {
        throw "Required runtime status field is missing: $Key"
    }

    return [string]$Values[$Key]
}

function U64 {
    param([hashtable]$Values,[string]$Key)
    return [uint64](Require-Key -Values $Values -Key $Key)
}

function I64Delta {
    param([uint64]$End,[uint64]$Start,[string]$Label)

    if ($End -lt $Start) {
        throw "$Label counter moved backwards."
    }

    return [uint64]($End - $Start)
}

function Average-Us {
    param(
        [uint64]$Count,
        [uint64]$Ticks,
        [uint64]$Frequency
    )

    if ($Count -eq 0 -or $Frequency -eq 0) {
        return 0.0
    }

    return (
        ([double]$Ticks * 1000000.0) /
        ([double]$Frequency * [double]$Count)
    )
}

$preflight = Invoke-Status

if ((Require-Key -Values $preflight -Key 'streamActive') -ne '1') {
    throw 'InlineEQ stream is not active. Start the ASIO host before measuring.'
}

$sampleRate = [double](Require-Key -Values $preflight -Key 'sampleRate')
$bufferSize = [int](Require-Key -Values $preflight -Key 'bufferSize')
$preflightFrequency = U64 $preflight 'timingQpcFrequency'

if ([Math]::Abs($sampleRate - $ExpectedSampleRate) -gt 0.5) {
    throw "Expected sample rate $ExpectedSampleRate Hz but runtime reports $sampleRate Hz."
}

if ($bufferSize -ne $ExpectedBufferSize) {
    throw "Expected buffer size $ExpectedBufferSize but runtime reports $bufferSize."
}

if ($preflightFrequency -eq 0) {
    throw 'Runtime timing QPC frequency is zero.'
}

"V102_ATTR_SAMPLE_RATE=$sampleRate"
"V102_ATTR_BUFFER_SIZE=$bufferSize"
"V102_ATTR_QPC_FREQUENCY=$preflightFrequency"
"V102_ATTR_LEAD_IN_SECONDS=$LeadInSeconds"
"V102_ATTR_WINDOW_SECONDS=$DurationSeconds"

for ($remaining = $LeadInSeconds; $remaining -gt 0; $remaining--) {
    "V102_ATTR_MEASUREMENT_STARTS_IN=$remaining"
    Start-Sleep -Seconds 1
}

$initial = Invoke-Status

if ((Require-Key -Values $initial -Key 'streamActive') -ne '1') {
    throw 'InlineEQ stream stopped during the lead-in.'
}

$qpcFrequency = U64 $initial 'timingQpcFrequency'
if ($qpcFrequency -ne $preflightFrequency) {
    throw 'Timing QPC frequency changed during the lead-in.'
}

'V102_ATTR_WINDOW_BEGIN=TRUE'
Start-Sleep -Seconds $DurationSeconds
'V102_ATTR_WINDOW_END=TRUE'

$final = Invoke-Status

if ((Require-Key -Values $final -Key 'streamActive') -ne '1') {
    throw 'InlineEQ stream stopped during the attribution window.'
}

$finalFrequency = U64 $final 'timingQpcFrequency'
if ($finalFrequency -ne $qpcFrequency) {
    throw 'Timing QPC frequency changed during the attribution window.'
}

$wholeCount = I64Delta (U64 $final 'callbackCount') (U64 $initial 'callbackCount') 'callbackCount'
$wholeTicks = I64Delta (U64 $final 'callbackTotalTicks') (U64 $initial 'callbackTotalTicks') 'callbackTotalTicks'
$preCount = I64Delta (U64 $final 'callbackPreHostCount') (U64 $initial 'callbackPreHostCount') 'callbackPreHostCount'
$preTicks = I64Delta (U64 $final 'callbackPreHostTotalTicks') (U64 $initial 'callbackPreHostTotalTicks') 'callbackPreHostTotalTicks'
$hostCount = I64Delta (U64 $final 'callbackHostCount') (U64 $initial 'callbackHostCount') 'callbackHostCount'
$hostTicks = I64Delta (U64 $final 'callbackHostTotalTicks') (U64 $initial 'callbackHostTotalTicks') 'callbackHostTotalTicks'
$postCount = I64Delta (U64 $final 'callbackPostHostCount') (U64 $initial 'callbackPostHostCount') 'callbackPostHostCount'
$postTicks = I64Delta (U64 $final 'callbackPostHostTotalTicks') (U64 $initial 'callbackPostHostTotalTicks') 'callbackPostHostTotalTicks'
$commitCount = I64Delta (U64 $final 'callbackCommitCount') (U64 $initial 'callbackCommitCount') 'callbackCommitCount'
$commitTicks = I64Delta (U64 $final 'callbackCommitTotalTicks') (U64 $initial 'callbackCommitTotalTicks') 'callbackCommitTotalTicks'

$deadlineMisses = I64Delta (U64 $final 'callbackDeadlineMisses') (U64 $initial 'callbackDeadlineMisses') 'callbackDeadlineMisses'
$stateResets = I64Delta (U64 $final 'callbackStateResets') (U64 $initial 'callbackStateResets') 'callbackStateResets'

$returnCommitNow = I64Delta (U64 $final 'callbackReturnCommitNow') (U64 $initial 'callbackReturnCommitNow') 'callbackReturnCommitNow'
$returnDeferred = I64Delta (U64 $final 'callbackReturnDeferred') (U64 $initial 'callbackReturnDeferred') 'callbackReturnDeferred'
$returnAlreadyCommitted = I64Delta (U64 $final 'callbackReturnAlreadyCommitted') (U64 $initial 'callbackReturnAlreadyCommitted') 'callbackReturnAlreadyCommitted'
$outputReadyActive = I64Delta (U64 $final 'callbackOutputReadyActiveCommit') (U64 $initial 'callbackOutputReadyActiveCommit') 'callbackOutputReadyActiveCommit'
$outputReadyDeferred = I64Delta (U64 $final 'callbackOutputReadyDeferredCommit') (U64 $initial 'callbackOutputReadyDeferredCommit') 'callbackOutputReadyDeferredCommit'

$wholeAvg = Average-Us $wholeCount $wholeTicks $qpcFrequency
$preAvg = Average-Us $preCount $preTicks $qpcFrequency
$hostAvg = Average-Us $hostCount $hostTicks $qpcFrequency
$postAvg = Average-Us $postCount $postTicks $qpcFrequency
$commitAvg = Average-Us $commitCount $commitTicks $qpcFrequency

$phaseCountMatch =
    $wholeCount -eq $preCount -and
    $wholeCount -eq $hostCount -and
    $wholeCount -eq $postCount

$decompositionTicks =
    [uint64]($preTicks + $hostTicks + $postTicks)

$decompositionResidualTicks =
    if ($phaseCountMatch) {
        [int64]$wholeTicks - [int64]$decompositionTicks
    }
    else {
        0
    }

$decompositionResidualUs =
    ([double]$decompositionResidualTicks * 1000000.0) /
    [double]$qpcFrequency

$callbackRate =
    [double]$wholeCount /
    [double]$DurationSeconds

$deadlineUs =
    [double](Require-Key -Values $final -Key 'callbackDeadlineUs')

"V102_ATTR_CALLBACK_COUNT_DELTA=$wholeCount"
"V102_ATTR_CALLBACK_RATE_HZ=$($callbackRate.ToString('F3',[System.Globalization.CultureInfo]::InvariantCulture))"
"V102_ATTR_WHOLE_AVG_US=$($wholeAvg.ToString('F3',[System.Globalization.CultureInfo]::InvariantCulture))"
"V102_ATTR_PRE_HOST_COUNT_DELTA=$preCount"
"V102_ATTR_PRE_HOST_AVG_US=$($preAvg.ToString('F3',[System.Globalization.CultureInfo]::InvariantCulture))"
"V102_ATTR_HOST_COUNT_DELTA=$hostCount"
"V102_ATTR_HOST_INCLUSIVE_AVG_US=$($hostAvg.ToString('F3',[System.Globalization.CultureInfo]::InvariantCulture))"
"V102_ATTR_POST_HOST_COUNT_DELTA=$postCount"
"V102_ATTR_POST_HOST_AVG_US=$($postAvg.ToString('F3',[System.Globalization.CultureInfo]::InvariantCulture))"
"V102_ATTR_COMMIT_COUNT_DELTA=$commitCount"
"V102_ATTR_COMMIT_AVG_US=$($commitAvg.ToString('F3',[System.Globalization.CultureInfo]::InvariantCulture))"
"V102_ATTR_PHASE_COUNT_MATCH=$($phaseCountMatch.ToString().ToUpperInvariant())"
"V102_ATTR_DECOMPOSITION_RESIDUAL_TICKS=$decompositionResidualTicks"
"V102_ATTR_DECOMPOSITION_RESIDUAL_US=$($decompositionResidualUs.ToString('F3',[System.Globalization.CultureInfo]::InvariantCulture))"

"V102_ATTR_RETURN_COMMIT_NOW_DELTA=$returnCommitNow"
"V102_ATTR_RETURN_DEFERRED_DELTA=$returnDeferred"
"V102_ATTR_RETURN_ALREADY_COMMITTED_DELTA=$returnAlreadyCommitted"
"V102_ATTR_OUTPUTREADY_ACTIVE_COMMIT_DELTA=$outputReadyActive"
"V102_ATTR_OUTPUTREADY_DEFERRED_COMMIT_DELTA=$outputReadyDeferred"

"V102_ATTR_CALLBACK_DEADLINE_US=$($deadlineUs.ToString('F3',[System.Globalization.CultureInfo]::InvariantCulture))"
"V102_ATTR_DEADLINE_MISS_DELTA=$deadlineMisses"
"V102_ATTR_STATE_RESET_DELTA=$stateResets"

"V102_ATTR_CUMULATIVE_WHOLE_MAX_US=$(Require-Key -Values $final -Key 'callbackMaximumUs')"
"V102_ATTR_CUMULATIVE_PRE_HOST_MAX_US=$(Require-Key -Values $final -Key 'callbackPreHostMaximumUs')"
"V102_ATTR_CUMULATIVE_HOST_MAX_US=$(Require-Key -Values $final -Key 'callbackHostMaximumUs')"
"V102_ATTR_CUMULATIVE_POST_HOST_MAX_US=$(Require-Key -Values $final -Key 'callbackPostHostMaximumUs')"
"V102_ATTR_CUMULATIVE_COMMIT_MAX_US=$(Require-Key -Values $final -Key 'callbackCommitMaximumUs')"

$noDeadlineMisses = $deadlineMisses -eq 0
$noStateResets = $stateResets -eq 0
$hasCallbacks = $wholeCount -gt 0
$hasCommitSamples = $commitCount -gt 0

"V102_ATTR_NO_NEW_DEADLINE_MISSES=$($noDeadlineMisses.ToString().ToUpperInvariant())"
"V102_ATTR_NO_NEW_STATE_RESETS=$($noStateResets.ToString().ToUpperInvariant())"
"V102_ATTR_HAS_CALLBACK_SAMPLES=$($hasCallbacks.ToString().ToUpperInvariant())"
"V102_ATTR_HAS_COMMIT_SAMPLES=$($hasCommitSamples.ToString().ToUpperInvariant())"

if (-not $hasCallbacks) {
    throw 'No callback samples were observed during the attribution window.'
}

if (-not $hasCommitSamples) {
    throw 'No commit samples were observed during the attribution window.'
}

if (-not $noDeadlineMisses) {
    throw 'New callback deadline misses occurred during attribution.'
}

if (-not $noStateResets) {
    throw 'Filter state reset occurred during the steady-state attribution window.'
}

'V102_CALLBACK_ATTRIBUTION=PASS'
