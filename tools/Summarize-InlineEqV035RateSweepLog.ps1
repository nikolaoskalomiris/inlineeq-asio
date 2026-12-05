[CmdletBinding()]
param(
    [string]$LogPath =
        (Join-Path $env:TEMP 'InlineEQ_ASIO_Phase5_v0_35.log')
)

Set-StrictMode -Version 2.0
$ErrorActionPreference = 'Stop'

if (-not (Test-Path -LiteralPath $LogPath -PathType Leaf)) {
    throw "v0.35 log is missing: $LogPath"
}

$streams = @()
$current = $null
$streamIndex = 0

foreach ($line in Get-Content -LiteralPath $LogPath) {
    if ($line -match 'EQ prepared preset=.* sampleRate=(\d+) bufferSize=(\d+) .*generation=(\d+)') {
        $streamIndex++
        $current = [pscustomobject][ordered]@{
            Index = $streamIndex
            SampleRate = [int]$matches[1]
            BufferSize = [int]$matches[2]
            Generation = [UInt64]$matches[3]
            StartRc = $null
            CallbackCount = $null
            CallbackAverageUs = $null
            CallbackMaximumUs = $null
            DeadlineUs = $null
            DeadlineMisses = $null
            MaxLoadPct = $null
            BankSwitches = $null
            BypassTransitions = $null
            BypassedBlocks = $null
            StateResets = $null
            StaleRateBypassedBlocks = $null
            RateInvalidations = $null
            StopRc = $null
            DisposeRc = $null
        }
        $streams += $current
        continue
    }

    if ($null -eq $current) {
        continue
    }

    if ($line -match 'start rc=(-?\d+) bridgeFaultCode=(\d+) bridgeFaultCount=(\d+)') {
        $current.StartRc = [int]$matches[1]
        continue
    }

    if ($line -match 'callback telemetry count=(\d+) avgUs=([0-9.]+) maxUs=([0-9.]+) deadlineUs=([0-9.]+) misses=(\d+) maxLoadPct=([0-9.]+) bankSwitches=(\d+) bypassTransitions=(\d+) bypassedBlocks=(\d+) stateResets=(\d+) staleRateBypassedBlocks=(\d+) rateInvalidations=(\d+)') {
        $current.CallbackCount = [UInt64]$matches[1]
        $current.CallbackAverageUs = [double]::Parse($matches[2],[Globalization.CultureInfo]::InvariantCulture)
        $current.CallbackMaximumUs = [double]::Parse($matches[3],[Globalization.CultureInfo]::InvariantCulture)
        $current.DeadlineUs = [double]::Parse($matches[4],[Globalization.CultureInfo]::InvariantCulture)
        $current.DeadlineMisses = [UInt64]$matches[5]
        $current.MaxLoadPct = [double]::Parse($matches[6],[Globalization.CultureInfo]::InvariantCulture)
        $current.BankSwitches = [UInt64]$matches[7]
        $current.BypassTransitions = [UInt64]$matches[8]
        $current.BypassedBlocks = [UInt64]$matches[9]
        $current.StateResets = [UInt64]$matches[10]
        $current.StaleRateBypassedBlocks = [UInt64]$matches[11]
        $current.RateInvalidations = [UInt64]$matches[12]
        continue
    }

    if ($line -match 'stop rc=(-?\d+) bridgeFaultCode=(\d+) bridgeFaultCount=(\d+)') {
        $current.StopRc = [int]$matches[1]
        continue
    }

    if ($line -match 'disposeBuffers rc=(-?\d+) bridgeFaultCode=(\d+) bridgeFaultCount=(\d+)') {
        $current.DisposeRc = [int]$matches[1]
        continue
    }
}

if ($streams.Count -eq 0) {
    throw 'No v0.35 EQ-prepared streams were found in the log.'
}

foreach ($stream in $streams) {
    "V035_STREAM_INDEX=$($stream.Index)"
    "V035_STREAM_SAMPLE_RATE=$($stream.SampleRate)"
    "V035_STREAM_BUFFER_SIZE=$($stream.BufferSize)"
    "V035_STREAM_GENERATION=$($stream.Generation)"
    "V035_STREAM_START_RC=$($stream.StartRc)"
    "V035_STREAM_CALLBACK_COUNT=$($stream.CallbackCount)"
    "V035_STREAM_CALLBACK_AVERAGE_US=$($stream.CallbackAverageUs)"
    "V035_STREAM_CALLBACK_MAXIMUM_US=$($stream.CallbackMaximumUs)"
    "V035_STREAM_DEADLINE_US=$($stream.DeadlineUs)"
    "V035_STREAM_DEADLINE_MISSES=$($stream.DeadlineMisses)"
    "V035_STREAM_MAX_LOAD_PCT=$($stream.MaxLoadPct)"
    "V035_STREAM_BANK_SWITCHES=$($stream.BankSwitches)"
    "V035_STREAM_BYPASS_TRANSITIONS=$($stream.BypassTransitions)"
    "V035_STREAM_BYPASSED_BLOCKS=$($stream.BypassedBlocks)"
    "V035_STREAM_STATE_RESETS=$($stream.StateResets)"
    "V035_STREAM_STALE_RATE_BYPASSED_BLOCKS=$($stream.StaleRateBypassedBlocks)"
    "V035_STREAM_RATE_INVALIDATIONS=$($stream.RateInvalidations)"
    "V035_STREAM_STOP_RC=$($stream.StopRc)"
    "V035_STREAM_DISPOSE_RC=$($stream.DisposeRc)"

    if ($null -eq $stream.StaleRateBypassedBlocks) {
        "V035_STREAM_TELEMETRY=CURRENT_OR_INCOMPLETE"
    }
    elseif ($stream.DeadlineMisses -eq 0) {
        "V035_STREAM_TELEMETRY=PASS_NO_DEADLINE_MISSES"
    }
    else {
        "V035_STREAM_TELEMETRY=FAIL_DEADLINE_MISSES"
    }

    ""
}

"V035_STREAM_SUMMARY_COUNT=$($streams.Count)"
"V035_RATE_SWEEP_LOG_SUMMARY=PASS"
