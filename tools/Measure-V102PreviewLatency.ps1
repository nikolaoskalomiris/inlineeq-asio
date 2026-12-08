param(
    [ValidateSet(10,16,34)]
    [int]$ExpectedIntervalMs,

    [int]$LeadInSeconds = 3,
    [int]$DurationSeconds = 6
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
$previewStatus = Join-Path $release 'InlineEqPreviewStatus.exe'
$runtimeStatus = Join-Path $release 'InlineEqRuntimeStatus.exe'

foreach ($path in @($previewStatus,$runtimeStatus)) {
    if (-not (Test-Path -LiteralPath $path -PathType Leaf)) {
        throw "Required v1.0.2 candidate artifact is missing: $path"
    }
}

function Invoke-KeyValueTool {
    param(
        [Parameter(Mandatory=$true)][string]$Path,
        [string[]]$Arguments = @()
    )

    $lines = @(& $Path @Arguments)
    $exitCode = $LASTEXITCODE

    if ($exitCode -ne 0) {
        throw ("Tool failed with exit code {0}: {1}" -f $exitCode,$Path)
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
        throw "Required status field is missing: $Key"
    }

    return [string]$Values[$Key]
}

$initialPreview = Invoke-KeyValueTool -Path $previewStatus
$initialRuntime = Invoke-KeyValueTool -Path $runtimeStatus -Arguments @('status')

if ((Require-Key -Values $initialPreview -Key 'previewActive') -ne '1') {
    throw 'Listen preview is not active. Turn Listen ON before running this measurement.'
}

$initialGeneration = [uint64](Require-Key -Values $initialPreview -Key 'previewActiveGeneration')
$initialCommitted = [uint64](Require-Key -Values $initialPreview -Key 'previewCommittedGeneration')
$initialBankSwitches = [uint64](Require-Key -Values $initialRuntime -Key 'callbackBankSwitches')
$initialStateResets = [uint64](Require-Key -Values $initialRuntime -Key 'callbackStateResets')
$initialDeadlineMisses = [uint64](Require-Key -Values $initialRuntime -Key 'callbackDeadlineMisses')

"V102_PREVIEW_EXPECTED_INTERVAL_MS=$ExpectedIntervalMs"
"V102_PREVIEW_THEORETICAL_MAX_HZ=$(([double]1000.0 / [double]$ExpectedIntervalMs).ToString('F3',[System.Globalization.CultureInfo]::InvariantCulture))"
"V102_PREVIEW_INITIAL_GENERATION=$initialGeneration"
"V102_PREVIEW_INITIAL_COMMITTED_GENERATION=$initialCommitted"
"V102_PREVIEW_INITIAL_BANK_SWITCHES=$initialBankSwitches"
"V102_PREVIEW_INITIAL_STATE_RESETS=$initialStateResets"
"V102_PREVIEW_INITIAL_DEADLINE_MISSES=$initialDeadlineMisses"
"V102_PREVIEW_LEAD_IN_SECONDS=$LeadInSeconds"
"V102_PREVIEW_DRAG_WINDOW_SECONDS=$DurationSeconds"

for ($remaining = $LeadInSeconds; $remaining -gt 0; $remaining--) {
    "V102_PREVIEW_DRAG_STARTS_IN=$remaining"
    Start-Sleep -Seconds 1
}

'V102_PREVIEW_DRAG_WINDOW_BEGIN=TRUE'
Start-Sleep -Seconds $DurationSeconds
'V102_PREVIEW_DRAG_WINDOW_END=TRUE'

$finalPreview = Invoke-KeyValueTool -Path $previewStatus
$finalRuntime = Invoke-KeyValueTool -Path $runtimeStatus -Arguments @('status')

if ((Require-Key -Values $finalPreview -Key 'previewActive') -ne '1') {
    throw 'Listen preview stopped during the measurement.'
}

$finalGeneration = [uint64](Require-Key -Values $finalPreview -Key 'previewActiveGeneration')
$finalCommitted = [uint64](Require-Key -Values $finalPreview -Key 'previewCommittedGeneration')
$finalBankSwitches = [uint64](Require-Key -Values $finalRuntime -Key 'callbackBankSwitches')
$finalStateResets = [uint64](Require-Key -Values $finalRuntime -Key 'callbackStateResets')
$finalDeadlineMisses = [uint64](Require-Key -Values $finalRuntime -Key 'callbackDeadlineMisses')

$generationDelta = [uint64]($finalGeneration - $initialGeneration)
$bankSwitchDelta = [uint64]($finalBankSwitches - $initialBankSwitches)
$stateResetDelta = [uint64]($finalStateResets - $initialStateResets)
$deadlineMissDelta = [uint64]($finalDeadlineMisses - $initialDeadlineMisses)

$generationRateHz = [double]$generationDelta / [double]$DurationSeconds
$bankSwitchRateHz = [double]$bankSwitchDelta / [double]$DurationSeconds
$theoreticalMaximum = [double]1000.0 / [double]$ExpectedIntervalMs
$generationUtilizationPct =
    if ($theoreticalMaximum -gt 0.0) {
        ($generationRateHz * 100.0) / $theoreticalMaximum
    }
    else {
        0.0
    }

$maximumExpectedDelta =
    [int][Math]::Ceiling(
        ([double]$DurationSeconds * 1000.0) /
        [double]$ExpectedIntervalMs) + 3

"V102_PREVIEW_FINAL_GENERATION=$finalGeneration"
"V102_PREVIEW_FINAL_COMMITTED_GENERATION=$finalCommitted"
"V102_PREVIEW_GENERATION_DELTA=$generationDelta"
"V102_PREVIEW_GENERATIONS_PER_SECOND=$($generationRateHz.ToString('F3',[System.Globalization.CultureInfo]::InvariantCulture))"
"V102_PREVIEW_GENERATION_RATE_PERCENT_OF_THEORETICAL_MAX=$($generationUtilizationPct.ToString('F1',[System.Globalization.CultureInfo]::InvariantCulture))"
"V102_PREVIEW_MAX_EXPECTED_DELTA=$maximumExpectedDelta"
"V102_PREVIEW_FINAL_BANK_SWITCHES=$finalBankSwitches"
"V102_PREVIEW_BANK_SWITCH_DELTA=$bankSwitchDelta"
"V102_PREVIEW_BANK_SWITCHES_PER_SECOND=$($bankSwitchRateHz.ToString('F3',[System.Globalization.CultureInfo]::InvariantCulture))"
"V102_PREVIEW_STATE_RESET_DELTA=$stateResetDelta"
"V102_PREVIEW_DEADLINE_MISS_DELTA=$deadlineMissDelta"

$committedUnchanged =
    $finalCommitted -eq $initialCommitted

$withinTimerBound =
    $generationDelta -le [uint64]$maximumExpectedDelta

$bankSwitchesNotGreaterThanGenerations =
    $bankSwitchDelta -le $generationDelta

$noStateResets =
    $stateResetDelta -eq 0

$noNewDeadlineMisses =
    $deadlineMissDelta -eq 0

"V102_PREVIEW_COMMITTED_UNCHANGED=$($committedUnchanged.ToString().ToUpperInvariant())"
"V102_PREVIEW_WITHIN_SELECTED_TIMER_BOUND=$($withinTimerBound.ToString().ToUpperInvariant())"
"V102_PREVIEW_BANK_SWITCHES_NOT_GREATER_THAN_GENERATIONS=$($bankSwitchesNotGreaterThanGenerations.ToString().ToUpperInvariant())"
"V102_PREVIEW_NO_STATE_RESETS=$($noStateResets.ToString().ToUpperInvariant())"
"V102_PREVIEW_NO_NEW_DEADLINE_MISSES=$($noNewDeadlineMisses.ToString().ToUpperInvariant())"

if (-not $committedUnchanged) {
    throw 'Listen preview replaced the committed generation.'
}

if (-not $withinTimerBound) {
    throw 'Preview generation rate exceeded the selected timer interval bound.'
}

if (-not $bankSwitchesNotGreaterThanGenerations) {
    throw 'Callback bank switches exceeded published preview generations.'
}

if (-not $noStateResets) {
    throw 'Filter state reset occurred during continuous Listen preview.'
}

if (-not $noNewDeadlineMisses) {
    throw 'New callback deadline misses occurred during the preview measurement.'
}

'V102_PREVIEW_LATENCY_MEASUREMENT=PASS'
