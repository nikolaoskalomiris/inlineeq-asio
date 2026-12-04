param(
    [int]$LeadInSeconds = 3,
    [int]$DurationSeconds = 5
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
$release = Join-Path $repo 'production\phase3-listen-bypass-v0.33\build-x64\Release'
$previewStatus = Join-Path $release 'InlineEqPreviewStatus.exe'
$runtimeStatus = Join-Path $release 'InlineEqRuntimeStatus.exe'

foreach ($path in @($previewStatus,$runtimeStatus)) {
    if (-not (Test-Path -LiteralPath $path)) {
        throw "Required v0.33 artifact is missing: $path"
    }
}

function Invoke-KeyValueTool {
    param(
        [string]$Path,
        [string[]]$Arguments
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

$initial = Invoke-KeyValueTool -Path $previewStatus -Arguments @()

if ($initial['previewActive'] -ne '1') {
    throw 'Listen preview is not active. Turn Listen ON before running this measurement.'
}

$initialGeneration = [uint64]$initial['previewActiveGeneration']
$initialCommitted = [uint64]$initial['previewCommittedGeneration']

"LISTEN_RATE_INITIAL_GENERATION=$initialGeneration"
"LISTEN_RATE_INITIAL_COMMITTED_GENERATION=$initialCommitted"
"LEAD_IN_SECONDS=$LeadInSeconds"
"DRAG_WINDOW_SECONDS=$DurationSeconds"

for ($remaining = $LeadInSeconds; $remaining -gt 0; $remaining--) {
    "DRAG_STARTS_IN=$remaining"
    Start-Sleep -Seconds 1
}

'DRAG_WINDOW_BEGIN=TRUE'
Start-Sleep -Seconds $DurationSeconds
'DRAG_WINDOW_END=TRUE'

$final = Invoke-KeyValueTool -Path $previewStatus -Arguments @()

if ($final['previewActive'] -ne '1') {
    throw 'Listen preview stopped during the drag measurement.'
}

$finalGeneration = [uint64]$final['previewActiveGeneration']
$finalCommitted = [uint64]$final['previewCommittedGeneration']
$generationDelta = [uint64]($finalGeneration - $initialGeneration)
$rateHz = [double]$generationDelta / [double]$DurationSeconds
$maximumExpected = [int][Math]::Ceiling(([double]$DurationSeconds * 1000.0) / 34.0) + 2

"LISTEN_RATE_FINAL_GENERATION=$finalGeneration"
"LISTEN_RATE_FINAL_COMMITTED_GENERATION=$finalCommitted"
"LISTEN_RATE_GENERATION_DELTA=$generationDelta"
"LISTEN_RATE_GENERATIONS_PER_SECOND=$($rateHz.ToString('F3',[System.Globalization.CultureInfo]::InvariantCulture))"
"LISTEN_RATE_MAX_EXPECTED_DELTA=$maximumExpected"

$committedUnchanged = $finalCommitted -eq $initialCommitted
$withinBound = $generationDelta -le [uint64]$maximumExpected

"LISTEN_COMMITTED_UNCHANGED=$($committedUnchanged.ToString().ToUpperInvariant())"
"LISTEN_RATE_WITHIN_34MS_BOUND=$($withinBound.ToString().ToUpperInvariant())"

$runtime = Invoke-KeyValueTool -Path $runtimeStatus -Arguments @('status')

"RUNTIME_ACTIVE_GENERATION=$($runtime['activeGeneration'])"
"RUNTIME_CALLBACK_BANK_SWITCHES=$($runtime['callbackBankSwitches'])"
"RUNTIME_CALLBACK_STATE_RESETS=$($runtime['callbackStateResets'])"
"RUNTIME_CALLBACK_DEADLINE_MISSES=$($runtime['callbackDeadlineMisses'])"

if (-not $committedUnchanged) {
    throw 'Listen preview replaced the committed generation.'
}

if (-not $withinBound) {
    throw 'Listen preview exceeded the 34 ms publication-rate bound.'
}

'LISTEN_RATE_MEASUREMENT=PASS'
