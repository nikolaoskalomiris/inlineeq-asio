[CmdletBinding()]
param()

Set-StrictMode -Version 2.0
$ErrorActionPreference = 'Stop'

$toolsDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$repoRoot = Split-Path -Parent $toolsDir
$phase3 = Join-Path $repoRoot 'production\phase3-listen-bypass-v0.33'

$items = @(
    [pscustomobject]@{
        Name = 'Proxy'
        Path = Join-Path $phase3 'build-x64\Release\InlineEqAsioProxy.dll'
        ExpectedHash = '83EC24F5F305C797D78D7DC9144E7E1DC26E734AFE6348259E833B1F90FF7E59'
        ExpectedBytes = 252928
        Required = $true
    },
    [pscustomobject]@{
        Name = 'ControlPanel'
        Path = Join-Path $phase3 'build-ui-x64\Release\InlineEqControlPanel.exe'
        ExpectedHash = '32FCDEE4666A63B9BBC1B61DEF1EDFBDAA1B83A4046290C2C56A2803FCFF2325'
        ExpectedBytes = 349184
        Required = $true
    },
    [pscustomobject]@{
        Name = 'BackendPanelLauncher'
        Path = Join-Path $phase3 'build-x64\Release\InlineEqBackendPanelLauncher.exe'
        ExpectedHash = $null
        ExpectedBytes = $null
        Required = $true
    },
    [pscustomobject]@{
        Name = 'FactoryPreset'
        Path = Join-Path $repoRoot 'presets\DT770-Oratory1990.json'
        ExpectedHash = '437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0'
        ExpectedBytes = 991
        Required = $true
    },
    [pscustomobject]@{
        Name = 'License'
        Path = Join-Path $repoRoot 'LICENSE'
        ExpectedHash = $null
        ExpectedBytes = $null
        Required = $true
    }
)

'=== PHASE 4 PAYLOAD AUDIT ==='
"TIMESTAMP_LOCAL=$([DateTimeOffset]::Now.ToString('o'))"
"REPO_ROOT=$repoRoot"

$allPinnedMatch = $true
$allRequiredPresent = $true

foreach ($item in $items) {
    $present = Test-Path -LiteralPath $item.Path -PathType Leaf
    "$($item.Name.ToUpperInvariant())_PRESENT=$present"

    if (-not $present) {
        if ($item.Required) {
            $allRequiredPresent = $false
        }
        continue
    }

    $file = Get-Item -LiteralPath $item.Path
    $hash = (Get-FileHash -LiteralPath $item.Path -Algorithm SHA256).Hash

    "$($item.Name.ToUpperInvariant())_PATH=$($file.FullName)"
    "$($item.Name.ToUpperInvariant())_BYTES=$($file.Length)"
    "$($item.Name.ToUpperInvariant())_SHA256=$hash"

    if ($item.ExpectedHash) {
        $hashMatch = $hash -eq $item.ExpectedHash
        "$($item.Name.ToUpperInvariant())_HASH_MATCH=$hashMatch"
        if (-not $hashMatch) {
            $allPinnedMatch = $false
        }
    }

    if ($null -ne $item.ExpectedBytes) {
        $bytesMatch = [int64]$file.Length -eq [int64]$item.ExpectedBytes
        "$($item.Name.ToUpperInvariant())_BYTES_MATCH=$bytesMatch"
        if (-not $bytesMatch) {
            $allPinnedMatch = $false
        }
    }
}

"PHASE4_REQUIRED_PAYLOAD_PRESENT=$allRequiredPresent"
"PHASE4_PINNED_PAYLOAD_MATCH=$allPinnedMatch"

if (-not $allRequiredPresent) {
    throw 'One or more required Phase 4 payload files are missing.'
}

if (-not $allPinnedMatch) {
    throw 'One or more already-pinned Phase 4 payload files do not match accepted identity.'
}

'PHASE4_PAYLOAD_AUDIT=PASS'
