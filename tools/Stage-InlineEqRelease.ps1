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

$releaseRoot = Join-Path $repoRoot 'production\phase5-release-universal-v0.39\build-release-universal-x64\Release'
$sourceProxy = Join-Path $releaseRoot 'InlineEqAsioProxyV039.dll'
$sourcePanel = Join-Path $releaseRoot 'InlineEqControlPanel.exe'
$sourceLauncher = Join-Path $releaseRoot 'InlineEqBackendPanelLauncher.exe'
$sourceNeutralPreset = Join-Path $releaseRoot 'presets\InlineEQ-Neutral.json'
$sourcePreset = Join-Path $releaseRoot 'presets\DT770-Oratory1990-Source-2025-07-30.json'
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

function Assert-NeutralPreset {
    param(
        [Parameter(Mandatory=$true)]
        [string]$Path
    )

    if (-not (Test-Path -LiteralPath $Path -PathType Leaf))
    {
        throw "Neutral startup preset is missing: $Path"
    }

    $preset = Get-Content -LiteralPath $Path -Raw | ConvertFrom-Json

    if ([int]$preset.schema -ne 1 -or
        [double]$preset.preampDb -ne 0.0 -or
        @($preset.channels).Count -ne 2 -or
        [int]$preset.channels[0] -ne 0 -or
        [int]$preset.channels[1] -ne 1 -or
        @($preset.filters).Count -ne 0)
    {
        throw 'Neutral startup preset semantics do not match the accepted v0.39 fallback contract.'
    }

    'RELEASE_NEUTRAL_PRESET_SEMANTICS=PASS'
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

    'RELEASE_STAGE_SOURCE_PRESET_SEMANTICS=PASS'
}

$proxy = Assert-FileIdentity -Path $sourceProxy -ExpectedBytes 273920 -ExpectedSha256 '123C7D5AED33BC51C5A497AD3A108D28E0FF5D6FF236AD56947696E6AF0362F0' -Label 'accepted v0.39 proxy'
$panel = Assert-FileIdentity -Path $sourcePanel -ExpectedBytes 475136 -ExpectedSha256 '24FE23AA96115A08A548946B467C93F6DDFDE7AE2B3E55845CF6BC6751EBFD41' -Label 'accepted v0.39 control panel'
$launcher = Assert-FileIdentity -Path $sourceLauncher -ExpectedBytes 28672 -ExpectedSha256 'E390A10A23A0D479C6A70BFE035650B0770BAC8B737FDEF0F950FE625F927EB6' -Label 'accepted v0.39 backend panel launcher'
$neutralPreset = Assert-FileIdentity -Path $sourceNeutralPreset -ExpectedBytes 197 -ExpectedSha256 '779DACFC53957501F6F8345E432C9792729909B81B59836AC1C5AC3A8BAB7653' -Label 'accepted v0.39 neutral preset'
$sourcePresetFile = Assert-FileIdentity -Path $sourcePreset -ExpectedBytes 1131 -ExpectedSha256 '614EC32FC7FB79C555C38D8459E0A8F389AF8C407B09356D0B8DE782DA4021CA' -Label 'accepted v0.39 source-faithful DT770 preset'

Assert-NeutralPreset -Path $neutralPreset.FullName
Assert-SourcePreset -Path $sourcePresetFile.FullName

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
$destinationNeutralPreset = Join-Path $stagePresets 'InlineEQ-Neutral.json'
$destinationPreset = Join-Path $stagePresets 'DT770-Oratory1990.json'
$destinationLicense = Join-Path $stageFull 'LICENSE.txt'
$destinationNotices = Join-Path $stageFull 'THIRD_PARTY_NOTICES.txt'

Copy-Item -LiteralPath $proxy.FullName -Destination $destinationProxy
Copy-Item -LiteralPath $panel.FullName -Destination $destinationPanel
Copy-Item -LiteralPath $launcher.FullName -Destination $destinationLauncher
Copy-Item -LiteralPath $neutralPreset.FullName -Destination $destinationNeutralPreset
Copy-Item -LiteralPath $sourcePresetFile.FullName -Destination $destinationPreset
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
        version = 'v0.39'
        sourceBuildCommit = '87973f4b975cc03bb9bda67118e4128e04d6c94e'
        acceptedSourceSha256 = '123C7D5AED33BC51C5A497AD3A108D28E0FF5D6FF236AD56947696E6AF0362F0'
    }
    packagingRepositoryHead = $repositoryHead
    installer = [ordered]@{
        technology = 'NSIS'
        requiredVersion = '3.13'
        signed = $false
    }
    presetSemantics = [ordered]@{
        defaultFactoryPreset = 'presets/InlineEQ-Neutral.json'
        sourceFaithfulExamplePreset = 'presets/DT770-Oratory1990.json'
        source = 'oratory1990 Calculator App v2.12 PDF dated 2025-07-30'
        sourcePreampDb = -3.3
        filterMode = 'EQUALIZER_APO_RBJ_Q'
        recommendationIsSeparateFromSourcePreamp = $true
        durableCurrentPreset = '%LOCALAPPDATA%/InlineEQ/CurrentPreset.json'
    }
    files = @(
        (Get-ManifestFile -Path $destinationProxy -RelativePath 'InlineEqAsioProxy.dll'),
        (Get-ManifestFile -Path $destinationPanel -RelativePath 'InlineEqControlPanel.exe'),
        (Get-ManifestFile -Path $destinationLauncher -RelativePath 'InlineEqBackendPanelLauncher.exe'),
        (Get-ManifestFile -Path $destinationNeutralPreset -RelativePath 'presets/InlineEQ-Neutral.json'),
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

"RELEASE_STAGE_STAGE_DIRECTORY=$stageFull"
"RELEASE_STAGE_PRODUCT_VERSION=$Version"
"RELEASE_STAGE_ACCEPTED_PROXY_SHA256=$((Get-FileHash -LiteralPath $sourceProxy -Algorithm SHA256).Hash)"
"RELEASE_STAGE_ACCEPTED_CONTROL_PANEL_SHA256=$((Get-FileHash -LiteralPath $sourcePanel -Algorithm SHA256).Hash)"
"RELEASE_STAGE_ACCEPTED_BACKEND_LAUNCHER_SHA256=$((Get-FileHash -LiteralPath $sourceLauncher -Algorithm SHA256).Hash)"
"RELEASE_STAGE_RELEASE_MANIFEST=$manifestPath"
"RELEASE_STAGE_RELEASE_MANIFEST_SHA256=$manifestSha256"
'RELEASE_STAGE_PAYLOAD_HASHES=PASS'
'RELEASE_STAGE_SOURCE_PRESET=PASS'
'RELEASE_STAGE_RELEASE_STAGE=PASS'
