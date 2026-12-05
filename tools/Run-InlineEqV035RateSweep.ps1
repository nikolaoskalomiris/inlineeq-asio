[CmdletBinding()]
param(
    [string]$ValidatorPath =
        (Join-Path $PSScriptRoot 'Validate-InlineEqV035StreamConfig.ps1'),

    [string]$ProxyLogPath =
        (Join-Path $env:TEMP 'InlineEQ_ASIO_Phase5_v0_35.log'),

    [string]$EvidencePath =
        (Join-Path $env:TEMP 'InlineEQ_v0_35_rate-sweep.txt')
)

Set-StrictMode -Version 2.0
$ErrorActionPreference = 'Stop'

$rates = @(
    44100,
    48000,
    88200,
    96000,
    176400,
    192000
)

$bufferSize = $null

if (-not (Test-Path -LiteralPath $ValidatorPath -PathType Leaf)) {
    throw "Stream validator is missing: $ValidatorPath"
}

function Write-Evidence {
    param([Parameter(Mandatory=$true)][string]$Line)

    Write-Host $Line
    Add-Content -LiteralPath $EvidencePath -Value $Line -Encoding UTF8
}

function Get-ProxyLogLines {
    if (-not (Test-Path -LiteralPath $ProxyLogPath -PathType Leaf)) {
        return @()
    }

    return @(Get-Content -LiteralPath $ProxyLogPath)
}

if (Test-Path -LiteralPath $EvidencePath) {
    Remove-Item -LiteralPath $EvidencePath -Force
}

Write-Evidence 'V035_RATE_SWEEP_MODE=GUIDED_BACKEND_DRIVEN'
Write-Evidence 'V035_RATE_SWEEP_RATES=44100,48000,88200,96000,176400,192000'
Write-Evidence ('V035_RATE_SWEEP_STARTED_UTC=' + [DateTime]::UtcNow.ToString('o'))

$passed = @()

foreach ($rate in $rates) {
    Write-Host ''
    Write-Host ('=== V035 RATE SWEEP: {0} Hz ===' -f $rate) -ForegroundColor Cyan
    Write-Host ('Set the Yamaha/host stream to {0} Hz using any buffer size the backend exposes.' -f $rate)
    Write-Host 'Use the normal Yamaha/host reset-recreate path. Wait until audio is running steadily.'
    Write-Host 'Do not continue if the host is silent, hung, or has not recreated the InlineEQ stream.'

    [void](Read-Host 'Press Enter only after the requested rate is active and audio has resumed')

    $bufferSize = 0
    while ($bufferSize -le 0) {
        $bufferText = Read-Host 'Enter the active backend buffer size reported/selected for this stream'
        $parsedBuffer = 0
        if ([int]::TryParse($bufferText, [ref]$parsedBuffer) -and $parsedBuffer -gt 0) {
            $bufferSize = $parsedBuffer
        }
        else {
            Write-Host 'Enter a positive integer buffer size.' -ForegroundColor Yellow
        }
    }

    $beforeLines = @(Get-ProxyLogLines).Count
    Start-Sleep -Seconds 2

    $validationOutput = & $ValidatorPath -ExpectedSampleRate $rate -ExpectedBufferSize $bufferSize

    foreach ($line in @($validationOutput)) {
        Write-Evidence ([string]$line)
    }

    if (-not (@($validationOutput) -contains 'V035_STREAM_CONFIG=PASS')) {
        Write-Evidence ('V035_RATE_SWEEP_RATE_{0}=FAIL_VALIDATOR' -f $rate)
        throw "Stream validation did not return PASS at $rate Hz / $bufferSize samples"
    }

    $afterLines = @(Get-ProxyLogLines)
    $freshLines = @()

    if ($afterLines.Count -gt $beforeLines) {
        $freshLines = @($afterLines[$beforeLines..($afterLines.Count - 1)])
    }

    $freshPattern = ('sampleRate={0} bufferSize={1}' -f $rate,$bufferSize)

    $freshPrepare = @(
        $freshLines |
            Where-Object {
                $_ -like '*EQ prepared preset=*' -and
                $_ -like "*$freshPattern*"
            }
    )

    if ($freshPrepare.Count -eq 0) {
        Write-Evidence ('V035_RATE_SWEEP_RATE_{0}=FAIL_NO_FRESH_PREPARE' -f $rate)
        throw "No fresh EQ prepared log entry appeared after the $rate Hz transition"
    }

    Write-Evidence ('V035_RATE_SWEEP_RATE_{0}_FRESH_PREPARE=PASS' -f $rate)

    $audio = Read-Host ('Audio clean and continuous at {0} Hz / {1} samples? Type PASS' -f $rate,$bufferSize)

    if (-not [string]::Equals(
            $audio.Trim(),
            'PASS',
            [System.StringComparison]::OrdinalIgnoreCase)) {
        Write-Evidence ('V035_RATE_SWEEP_RATE_{0}=FAIL_AUDIO' -f $rate)
        throw "Owner audio confirmation failed at $rate Hz / $bufferSize samples"
    }

    $eq = Read-Host ('InlineEQ EQ OFF/ON or Listen change audible at {0} Hz / {1} samples? Type PASS' -f $rate,$bufferSize)

    if (-not [string]::Equals(
            $eq.Trim(),
            'PASS',
            [System.StringComparison]::OrdinalIgnoreCase)) {
        Write-Evidence ('V035_RATE_SWEEP_RATE_{0}=FAIL_EQ' -f $rate)
        throw "Owner EQ confirmation failed at $rate Hz / $bufferSize samples"
    }

    $passed += ('{0}/{1}' -f $rate,$bufferSize)
    Write-Evidence ('V035_RATE_SWEEP_POINT_{0}_{1}=PASS' -f $rate,$bufferSize)
}

Write-Evidence ('V035_RATE_SWEEP_PASSED_POINTS=' + (($passed | ForEach-Object { [string]$_ }) -join ','))
Write-Evidence 'V035_RATE_SWEEP=PASS'
Write-Evidence ('V035_RATE_SWEEP_FINISHED_UTC=' + [DateTime]::UtcNow.ToString('o'))

$hash = (Get-FileHash -LiteralPath $EvidencePath -Algorithm SHA256).Hash

Write-Host ''
Write-Host '=== V035 RATE SWEEP COMPLETE ===' -ForegroundColor Green
Write-Host "V035_RATE_SWEEP_EVIDENCE=$EvidencePath"
Write-Host "V035_RATE_SWEEP_EVIDENCE_SHA256=$hash"
Write-Host 'V035_RATE_SWEEP=PASS' -ForegroundColor Green
