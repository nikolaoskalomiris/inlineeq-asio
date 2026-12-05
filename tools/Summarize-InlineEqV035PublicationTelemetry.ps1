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
            EqProcessedBlocks = $null
            EqChangedBlocks = $null
            SourceNonzeroBlocks = $null
            BufferSwitchCalls = $null
            TimeInfoCalls = $null
            DirectProcessTrue = $null
            DirectProcessFalse = $null
            ReturnCommitNow = $null
            ReturnDeferred = $null
            ReturnAlreadyCommitted = $null
            OutputReadyActiveCommit = $null
            OutputReadyDeferredCommit = $null
            OutputReadyForwardDirect = $null
            BackendPreCommitNonzeroBlocks = $null
            ShadowPostCallbackNonzeroBlocks = $null
            ShadowPostActiveCommitNonzeroBlocks = $null
        }
        $streams += $current
        continue
    }

    if ($null -eq $current) {
        continue
    }

    if ($line -match 'callback publication telemetry eqProcessedBlocks=(\d+) eqChangedBlocks=(\d+) sourceNonzeroBlocks=(\d+) bufferSwitchCalls=(\d+) timeInfoCalls=(\d+) directProcessTrue=(\d+) directProcessFalse=(\d+) returnCommitNow=(\d+) returnDeferred=(\d+) returnAlreadyCommitted=(\d+) outputReadyActiveCommit=(\d+) outputReadyDeferredCommit=(\d+) outputReadyForwardDirect=(\d+)(?: backendPreCommitNonzeroBlocks=(\d+) shadowPostCallbackNonzeroBlocks=(\d+) shadowPostActiveCommitNonzeroBlocks=(\d+))?') {
        $current.EqProcessedBlocks = [UInt64]$matches[1]
        $current.EqChangedBlocks = [UInt64]$matches[2]
        $current.SourceNonzeroBlocks = [UInt64]$matches[3]
        $current.BufferSwitchCalls = [UInt64]$matches[4]
        $current.TimeInfoCalls = [UInt64]$matches[5]
        $current.DirectProcessTrue = [UInt64]$matches[6]
        $current.DirectProcessFalse = [UInt64]$matches[7]
        $current.ReturnCommitNow = [UInt64]$matches[8]
        $current.ReturnDeferred = [UInt64]$matches[9]
        $current.ReturnAlreadyCommitted = [UInt64]$matches[10]
        $current.OutputReadyActiveCommit = [UInt64]$matches[11]
        $current.OutputReadyDeferredCommit = [UInt64]$matches[12]
        $current.OutputReadyForwardDirect = [UInt64]$matches[13]

        if ($matches.Count -ge 17 -and $matches[14] -ne '') {
            $current.BackendPreCommitNonzeroBlocks = [UInt64]$matches[14]
            $current.ShadowPostCallbackNonzeroBlocks = [UInt64]$matches[15]
            $current.ShadowPostActiveCommitNonzeroBlocks = [UInt64]$matches[16]
        }
    }
}

$diagnosticStreams =
    @($streams | Where-Object { $null -ne $_.EqProcessedBlocks })

if ($diagnosticStreams.Count -eq 0) {
    throw 'No callback publication telemetry found. Rebuild and run the instrumented v0.35 candidate first.'
}

foreach ($stream in $diagnosticStreams) {
    "V035_PUBLICATION_STREAM_INDEX=$($stream.Index)"
    "V035_PUBLICATION_SAMPLE_RATE=$($stream.SampleRate)"
    "V035_PUBLICATION_BUFFER_SIZE=$($stream.BufferSize)"
    "V035_PUBLICATION_GENERATION=$($stream.Generation)"
    "V035_PUBLICATION_EQ_PROCESSED_BLOCKS=$($stream.EqProcessedBlocks)"
    "V035_PUBLICATION_EQ_CHANGED_BLOCKS=$($stream.EqChangedBlocks)"
    "V035_PUBLICATION_SOURCE_NONZERO_BLOCKS=$($stream.SourceNonzeroBlocks)"
    "V035_PUBLICATION_BUFFER_SWITCH_CALLS=$($stream.BufferSwitchCalls)"
    "V035_PUBLICATION_TIMEINFO_CALLS=$($stream.TimeInfoCalls)"
    "V035_PUBLICATION_DIRECT_PROCESS_TRUE=$($stream.DirectProcessTrue)"
    "V035_PUBLICATION_DIRECT_PROCESS_FALSE=$($stream.DirectProcessFalse)"
    "V035_PUBLICATION_RETURN_COMMIT_NOW=$($stream.ReturnCommitNow)"
    "V035_PUBLICATION_RETURN_DEFERRED=$($stream.ReturnDeferred)"
    "V035_PUBLICATION_RETURN_ALREADY_COMMITTED=$($stream.ReturnAlreadyCommitted)"
    "V035_PUBLICATION_OUTPUT_READY_ACTIVE_COMMIT=$($stream.OutputReadyActiveCommit)"
    "V035_PUBLICATION_OUTPUT_READY_DEFERRED_COMMIT=$($stream.OutputReadyDeferredCommit)"
    "V035_PUBLICATION_OUTPUT_READY_FORWARD_DIRECT=$($stream.OutputReadyForwardDirect)"
    "V035_PUBLICATION_BACKEND_PRECOMMIT_NONZERO_BLOCKS=$($stream.BackendPreCommitNonzeroBlocks)"
    "V035_PUBLICATION_SHADOW_POST_CALLBACK_NONZERO_BLOCKS=$($stream.ShadowPostCallbackNonzeroBlocks)"
    "V035_PUBLICATION_SHADOW_POST_ACTIVE_COMMIT_NONZERO_BLOCKS=$($stream.ShadowPostActiveCommitNonzeroBlocks)"

    if ($stream.SourceNonzeroBlocks -gt 0 -and
        $stream.EqChangedBlocks -gt 0) {
        "V035_PUBLICATION_DSP_CHANGED_AUDIO=YES"
    }
    else {
        "V035_PUBLICATION_DSP_CHANGED_AUDIO=NO"
    }

    ""
}

"V035_PUBLICATION_STREAM_COUNT=$($diagnosticStreams.Count)"
"V035_PUBLICATION_TELEMETRY_SUMMARY=PASS"
