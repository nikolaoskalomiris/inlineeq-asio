[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)]
    [ValidatePattern('^\d+\.\d+\.\d+(?:[-+][0-9A-Za-z.-]+)?$')]
    [string]$Version,
    [string]$StageDirectory = '',
    [switch]$Force
)

Set-StrictMode -Version 2.0
$ErrorActionPreference = 'Stop'

$repoRoot = Split-Path -Parent $PSScriptRoot

if ([string]::IsNullOrWhiteSpace($StageDirectory))
{
    $StageDirectory = Join-Path $repoRoot ("packaging\stage\" + $Version)
}

$stageFull = [System.IO.Path]::GetFullPath($StageDirectory)
$repoFull = [System.IO.Path]::GetFullPath($repoRoot)

if (-not $stageFull.StartsWith(
        $repoFull + [System.IO.Path]::DirectorySeparatorChar,
        [System.StringComparison]::OrdinalIgnoreCase))
{
    throw 'Release staging directory must be inside the repository working tree.'
}

if (Test-Path -LiteralPath $stageFull)
{
    if (-not $Force)
    {
        throw "Release staging directory already exists. Use -Force to replace it: $stageFull"
    }

    Remove-Item -LiteralPath $stageFull -Recurse -Force
}

New-Item -ItemType Directory -Path $stageFull -Force | Out-Null
$stagePresets = Join-Path $stageFull 'presets'
New-Item -ItemType Directory -Path $stagePresets -Force | Out-Null

$releaseRoot = Join-Path $repoRoot 'production\phase5-headroom-claim-v0.38\build-headroom-claim-x64\Release'
$sourceProxy = Join-Path $releaseRoot 'InlineEqAsioProxyV038.dll'
$sourcePanel = Join-Path $releaseRoot 'InlineEqControlPanel.exe'
$sourceLauncher = Join-Path $releaseRoot 'InlineEqBackendPanelLauncher.exe'
$sourcePreset = Join-Path $repoRoot 'presets\DT770-Oratory1990-Source-2025-07-30.json'
$sourceLicense = Join-Path $repoRoot 'LICENSE'
$sourceNotices = Join-Path $repoRoot 'THIRD_PARTY_NOTICES.txt'

function Assert-FileIdentity {
    param(
        [Parameter(Mandatory=$true)]
        [string]$Path,
        [Parameter(Mandatory=$true)]
        [Int64]$ExpectedBytes,
        [Parameter(Mandatory=$true)]
        [string]$ExpectedSha256,
        [Parameter(Mandatory=$true)]
        [string]$Label
    )

    if (-not (Test-Path -LiteralPath $Path -PathType Leaf))
    {
        throw "$Label is missing: $Path"
    }

    $file = Get-Item -LiteralPath $Path
    $sha256 = (Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash

    if ($file.Length -ne $ExpectedBytes)
    {
        throw "$Label byte count mismatch. Expected $ExpectedBytes, got $($file.Length)."
    }

    if (-not [string]::Equals(
            $sha256,
            $ExpectedSha256,
            [System.StringComparison]::OrdinalIgnoreCase))
    {
        throw "$Label SHA256 mismatch. Expected $ExpectedSha256, got $sha256."
    }

    return $file
}

function Assert-SourcePreset {
    param(
        [Parameter(Mandatory=$true)]
        [string]$Path
    )

    if (-not (Test-Path -LiteralPath $Path -PathType Leaf))
    {
        throw "Source-faithful DT770 preset is missing: $Path"
    }

    $preset = Get-Content -LiteralPath $Path -Raw | ConvertFrom-Json

    if ([int]$preset.schema -ne 1)
    {
        throw 'Source-faithful DT770 preset schema must be 1.'
    }

    if ([double]$preset.preampDb -ne -3.3)
    {
        throw 'Source-faithful DT770 preset must preserve the Oratory PDF preamp of -3.3 dB.'
    }

    if (@($preset.channels).Count -ne 2 -or
        [int]$preset.channels[0] -ne 0 -or
        [int]$preset.channels[1] -ne 1)
    {
        throw 'Source-faithful DT770 preset must target output channels 0/1 by default.'
    }

    $expected = @(
        @('PK',  47.0,    -9.9, 0.29),
        @('LSC', 105.0,    5.5, 0.71),
        @('PK',  207.0,    7.0, 1.50),
        @('PK',  970.0,   -0.7, 2.00),
        @('PK',  2600.0,  -2.6, 1.70),
        @('HSC', 3000.0,   1.0, 0.35),
        @('PK',  3650.0,   5.0, 1.50),
        @('PK',  6000.0,  -4.5, 1.40),
        @('PK',  10000.0, -6.0, 1.70),
        @('HSC', 10000.0, -4.0, 0.71)
    )

    $actual = @($preset.filters)

    if ($actual.Count -ne $expected.Count)
    {
        throw "Source-faithful DT770 preset filter count mismatch. Expected $($expected.Count), got $($actual.Count)."
    }

    for ($i = 0; $i -lt $expected.Count; ++$i)
    {
        $filter = $actual[$i]
        $row = $expected[$i]

        if ([string]$filter.type -ne [string]$row[0] -or
            [double]$filter.frequencyHz -ne [double]$row[1] -or
            [double]$filter.gainDb -ne [double]$row[2] -or
            [double]$filter.q -ne [double]$row[3])
        {
            throw "Source-faithful DT770 preset mismatch at filter index $i."
        }
    }

    'PHASE4_SOURCE_PRESET_SEMANTICS=PASS'
}

$proxy = Assert-FileIdentity -Path $sourceProxy -ExpectedBytes 261120 -ExpectedSha256 '89BBB5A7CDF5FADAA0B5C422EE8296AA3AA435FD72554D661EC66F71C238873D' -Label 'accepted v0.38 proxy'
$panel = Assert-FileIdentity -Path $sourcePanel -ExpectedBytes 349184 -ExpectedSha256 'EEC3DC7142EA3731BAD3C7B72BE0B4D5C2F231E50DB1CC065C178B52CCD01E5D' -Label 'accepted v0.38 control panel'
$launcher = Assert-FileIdentity -Path $sourceLauncher -ExpectedBytes 28672 -ExpectedSha256 '1DEE09B04D513329830A5B58600C0709AB3C9FE17ECE9EFF4C1D8942772EE22E' -Label 'accepted v0.38 backend panel launcher'

Assert-SourcePreset -Path $sourcePreset

foreach ($required in @($sourceLicense, $sourceNotices))
{
    if (-not (Test-Path -LiteralPath $required -PathType Leaf))
    {
        throw "Required release text file is missing: $required"
    }
}

$destinationProxy = Join-Path $stageFull 'InlineEqAsioProxy.dll'
$destinationPanel = Join-Path $stageFull 'InlineEqControlPanel.exe'
$destinationLauncher = Join-Path $stageFull 'InlineEqBackendPanelLauncher.exe'
$destinationPreset = Join-Path $stagePresets 'DT770-Oratory1990.json'
$destinationLicense = Join-Path $stageFull 'LICENSE.txt'
$destinationNotices = Join-Path $stageFull 'THIRD_PARTY_NOTICES.txt'

Copy-Item -LiteralPath $proxy.FullName -Destination $destinationProxy
Copy-Item -LiteralPath $panel.FullName -Destination $destinationPanel
Copy-Item -LiteralPath $launcher.FullName -Destination $destinationLauncher
Copy-Item -LiteralPath $sourcePreset -Destination $destinationPreset
Copy-Item -LiteralPath $sourceLicense -Destination $destinationLicense
Copy-Item -LiteralPath $sourceNotices -Destination $destinationNotices

function Get-ManifestFile {
    param(
        [Parameter(Mandatory=$true)]
        [string]$Path,
        [Parameter(Mandatory=$true)]
        [string]$RelativePath
    )

    $file = Get-Item -LiteralPath $Path

    return [ordered]@{
        path = $RelativePath
        bytes = [Int64]$file.Length
        sha256 = (Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash
    }
}

$repositoryHead = (& git -C $repoRoot rev-parse HEAD).Trim()
if ($LASTEXITCODE -ne 0 -or
    -not ($repositoryHead -match '^[0-9a-fA-F]{40}$'))
{
    throw 'Could not resolve repository HEAD for release manifest.'
}

$manifest = [ordered]@{
    schema = 1
    productName = 'InlineEQ ASIO'
    productVersion = $Version
    architecture = 'x64'
    canonicalAsioName = 'InlineEQ ASIO'
    proxyClsid = '{2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}'
    releaseRuntime = [ordered]@{
        version = 'v0.38'
        sourceBuildCommit = 'a7dd14da8d53c428f0ed7011bafd83da5c59f4d5'
        acceptedSourceSha256 = '89BBB5A7CDF5FADAA0B5C422EE8296AA3AA435FD72554D661EC66F71C238873D'
    }
    packagingRepositoryHead = $repositoryHead
    installer = [ordered]@{
        technology = 'NSIS'
        requiredVersion = '3.13'
        signed = $false
    }
    presetSemantics = [ordered]@{
        defaultFactoryPreset = 'presets/DT770-Oratory1990.json'
        source = 'oratory1990 Calculator App v2.12 PDF dated 2025-07-30'
        sourcePreampDb = -3.3
        filterMode = 'EQUALIZER_APO_RBJ_Q'
        recommendationIsSeparateFromSourcePreamp = $true
    }
    files = @(
        (Get-ManifestFile -Path $destinationProxy -RelativePath 'InlineEqAsioProxy.dll'),
        (Get-ManifestFile -Path $destinationPanel -RelativePath 'InlineEqControlPanel.exe'),
        (Get-ManifestFile -Path $destinationLauncher -RelativePath 'InlineEqBackendPanelLauncher.exe'),
        (Get-ManifestFile -Path $destinationPreset -RelativePath 'presets/DT770-Oratory1990.json'),
        (Get-ManifestFile -Path $destinationLicense -RelativePath 'LICENSE.txt'),
        (Get-ManifestFile -Path $destinationNotices -RelativePath 'THIRD_PARTY_NOTICES.txt')
    )
    generatedUtc = [DateTime]::UtcNow.ToString(
        'yyyy-MM-ddTHH:mm:ss.fffZ',
        [System.Globalization.CultureInfo]::InvariantCulture)
}

$manifestPath = Join-Path $stageFull 'InlineEqReleaseManifest.json'
$manifest | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $manifestPath -Encoding UTF8

$manifestFile = Get-Item -LiteralPath $manifestPath
$manifestSha256 = (Get-FileHash -LiteralPath $manifestFile.FullName -Algorithm SHA256).Hash

"PHASE4_STAGE_DIRECTORY=$stageFull"
"PHASE4_PRODUCT_VERSION=$Version"
"PHASE4_ACCEPTED_PROXY_SHA256=$((Get-FileHash -LiteralPath $sourceProxy -Algorithm SHA256).Hash)"
"PHASE4_ACCEPTED_CONTROL_PANEL_SHA256=$((Get-FileHash -LiteralPath $sourcePanel -Algorithm SHA256).Hash)"
"PHASE4_ACCEPTED_BACKEND_LAUNCHER_SHA256=$((Get-FileHash -LiteralPath $sourceLauncher -Algorithm SHA256).Hash)"
"PHASE4_RELEASE_MANIFEST=$manifestPath"
"PHASE4_RELEASE_MANIFEST_SHA256=$manifestSha256"
'PHASE4_PAYLOAD_HASHES=PASS'
'PHASE4_SOURCE_PRESET=PASS'
'PHASE4_RELEASE_STAGE=PASS'
