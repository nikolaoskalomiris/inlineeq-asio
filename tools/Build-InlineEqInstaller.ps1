[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)]
    [ValidatePattern('^\d+\.\d+\.\d+(?:[-+][0-9A-Za-z.-]+)?$')]
    [string]$Version,

    [Parameter(Mandatory=$true)]
    [ValidateNotNullOrEmpty()]
    [string]$Publisher,

    [string]$StageDirectory = '',
    [string]$OutputDirectory = '',
    [string]$MakeNsisPath = '',
    [switch]$Force
)

Set-StrictMode -Version 2.0
$ErrorActionPreference = 'Stop'

if ($env:OS -ne 'Windows_NT' -or -not [Environment]::Is64BitOperatingSystem)
{
    throw 'InlineEQ installer builds require 64-bit Windows.'
}

$repoRoot = Split-Path -Parent $PSScriptRoot

if ($Version -ne '0.39.0')
{
    throw 'This reviewed installer source candidate is pinned to public product version 0.39.0.'
}
$nsisScript = Join-Path $repoRoot 'packaging\nsis\InlineEQ-ASIO.nsi'
$transactionHelper = Join-Path $repoRoot 'packaging\nsis\InlineEqInstallerTransaction.ps1'
$transactionSupportDir = Join-Path $repoRoot 'packaging\nsis'
$sourceGate = Join-Path $repoRoot 'tools\Test-InlineEqInstallerSource.ps1'
$registrationAudit = Join-Path $repoRoot 'tools\Audit-InlineEqRegistration.ps1'
$releaseStageTool = Join-Path $repoRoot 'tools\Stage-InlineEqRelease.ps1'
$iconPath = Join-Path $repoRoot 'resources\InlineEQ.ico'

if ($Publisher -match '["`$\r\n]' -or [string]::IsNullOrWhiteSpace($Publisher))
{
    throw 'Publisher contains characters that are unsafe for the NSIS preprocessor/version-resource define.'
}

if ([string]::IsNullOrWhiteSpace($StageDirectory))
{
    $StageDirectory = Join-Path $repoRoot ('packaging\stage\' + $Version)
}

if ([string]::IsNullOrWhiteSpace($OutputDirectory))
{
    $OutputDirectory = Join-Path $repoRoot ('packaging\out\' + $Version)
}

$stageFull = [System.IO.Path]::GetFullPath($StageDirectory)
$outputFull = [System.IO.Path]::GetFullPath($OutputDirectory)

foreach ($path in @($nsisScript, $transactionHelper, $sourceGate, $registrationAudit, $releaseStageTool, $iconPath))
{
    if (-not (Test-Path -LiteralPath $path -PathType Leaf))
    {
        throw "Required installer source/resource is missing: $path"
    }
}

$transactionModules = @(
    'InlineEqInstallerCommon.ps1',
    'InlineEqInstallerRegistry.ps1',
    'InlineEqInstallerClassification.ps1',
    'InlineEqInstallerPayload.ps1',
    'InlineEqInstallerMachineState.ps1',
    'InlineEqInstallerInstall.ps1',
    'InlineEqInstallerUninstall.ps1'
)
foreach ($moduleName in $transactionModules)
{
    $modulePath = Join-Path $transactionSupportDir $moduleName
    if (-not (Test-Path -LiteralPath $modulePath -PathType Leaf))
    {
        throw "Required installer transaction module is missing: $modulePath"
    }
}

$icon = Get-Item -LiteralPath $iconPath
$iconHash = (Get-FileHash -LiteralPath $icon.FullName -Algorithm SHA256).Hash
if ($icon.Length -ne 113737 -or
    -not [string]::Equals(
        $iconHash,
        '5F0BE466D25ABB56656CCC2277271FFF28D311B4C96F9966965A08D332A5B5CD',
        [System.StringComparison]::OrdinalIgnoreCase))
{
    throw 'Installer icon does not match the accepted InlineEQ.ico identity.'
}

'PHASE4_INSTALLER_ICON=PASS'

$releaseStageToolFile = Get-Item -LiteralPath $releaseStageTool
$releaseStageToolHash = (Get-FileHash -LiteralPath $releaseStageToolFile.FullName -Algorithm SHA256).Hash
if ($releaseStageToolFile.Length -ne 11139 -or
    -not [string]::Equals(
        $releaseStageToolHash,
        '977B4268BFE8446405C96238EC3C12ECC80F3BD6B091D7556C41EA7D81B268D6',
        [System.StringComparison]::OrdinalIgnoreCase))
{
    throw 'Release staging tool no longer matches the owner-validated v0.39 staging implementation.'
}

"PHASE4_RELEASE_STAGE_TOOL_SHA256=$releaseStageToolHash"
'PHASE4_RELEASE_STAGE_TOOL_IDENTITY=PASS'

if (-not (Test-Path -LiteralPath $stageFull -PathType Container))
{
    throw "Release stage is missing. Run Stage-InlineEqRelease.ps1 first: $stageFull"
}

$manifestPath = Join-Path $stageFull 'InlineEqReleaseManifest.json'
if (-not (Test-Path -LiteralPath $manifestPath -PathType Leaf))
{
    throw "Release manifest is missing: $manifestPath"
}

$manifest = Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json
$manifestSha256 = (Get-FileHash -LiteralPath $manifestPath -Algorithm SHA256).Hash
if ([int]$manifest.schema -ne 1 -or
    [string]$manifest.productName -ne 'InlineEQ ASIO' -or
    [string]$manifest.productVersion -ne $Version -or
    [string]$manifest.architecture -ne 'x64' -or
    [string]$manifest.canonicalAsioName -ne 'InlineEQ ASIO' -or
    -not [string]::Equals(
        [string]$manifest.proxyClsid,
        '{2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}',
        [System.StringComparison]::OrdinalIgnoreCase))
{
    throw 'Release manifest identity does not match the requested installer build.'
}

if ([string]$manifest.releaseRuntime.version -ne 'v0.39' -or
    [string]$manifest.releaseRuntime.sourceBuildCommit -ne '87973f4b975cc03bb9bda67118e4128e04d6c94e' -or
    -not [string]::Equals(
        [string]$manifest.releaseRuntime.acceptedSourceSha256,
        '123C7D5AED33BC51C5A497AD3A108D28E0FF5D6FF236AD56947696E6AF0362F0',
        [System.StringComparison]::OrdinalIgnoreCase) -or
    [string]$manifest.installer.technology -ne 'NSIS' -or
    [string]$manifest.installer.requiredVersion -ne '3.13' -or
    [bool]$manifest.installer.signed -ne $false -or
    [string]$manifest.packagingRepositoryHead -notmatch '^[0-9a-fA-F]{40}\z')
{
    throw 'Release manifest does not identify the reviewed v0.39/unsigned NSIS 3.13 packaging contract.'
}

if ([string]$manifest.presetSemantics.defaultFactoryPreset -ne 'presets/InlineEQ-Neutral.json' -or
    [string]$manifest.presetSemantics.sourceFaithfulExamplePreset -ne 'presets/DT770-Oratory1990.json' -or
    [string]$manifest.presetSemantics.source -ne 'oratory1990 Calculator App v2.12 PDF dated 2025-07-30' -or
    [double]$manifest.presetSemantics.sourcePreampDb -ne -3.3 -or
    [string]$manifest.presetSemantics.filterMode -ne 'EQUALIZER_APO_RBJ_Q' -or
    [bool]$manifest.presetSemantics.recommendationIsSeparateFromSourcePreamp -ne $true -or
    [string]$manifest.presetSemantics.durableCurrentPreset -ne '%LOCALAPPDATA%/InlineEQ/CurrentPreset.json')
{
    throw 'Release manifest preset semantics do not match the accepted v0.39 release contract.'
}
"PHASE4_STAGE_MANIFEST_SHA256=$manifestSha256"
'PHASE4_PAYLOAD_MANIFEST=PASS'

$expectedPinned = @{
    'InlineEqAsioProxy.dll' = @([Int64]273920, '123C7D5AED33BC51C5A497AD3A108D28E0FF5D6FF236AD56947696E6AF0362F0')
    'InlineEqControlPanel.exe' = @([Int64]475136, '24FE23AA96115A08A548946B467C93F6DDFDE7AE2B3E55845CF6BC6751EBFD41')
    'InlineEqBackendPanelLauncher.exe' = @([Int64]28672, 'E390A10A23A0D479C6A70BFE035650B0770BAC8B737FDEF0F950FE625F927EB6')
    'presets\InlineEQ-Neutral.json' = @([Int64]197, '779DACFC53957501F6F8345E432C9792729909B81B59836AC1C5AC3A8BAB7653')
    'presets\DT770-Oratory1990.json' = @([Int64]1131, '614EC32FC7FB79C555C38D8459E0A8F389AF8C407B09356D0B8DE782DA4021CA')
    'LICENSE.txt' = @([Int64]35150, 'E57F1C320B8CF8798A7D2FF83A6F9E06A33A03585F6E065FEA97F1D86DB84052')
    'THIRD_PARTY_NOTICES.txt' = @([Int64]2196, '51133C3413A9D1CD65E54728695789ADD0BD2542971BA0D051AF09649119A09A')
}

$manifestFiles = @($manifest.files)
if ($manifestFiles.Count -ne $expectedPinned.Count)
{
    throw "Release manifest file count mismatch. Expected $($expectedPinned.Count), got $($manifestFiles.Count)."
}

$manifestPaths = New-Object 'System.Collections.Generic.HashSet[string]' -ArgumentList ([System.StringComparer]::OrdinalIgnoreCase)
foreach ($entry in $manifestFiles)
{
    $relative = ([string]$entry.path).Replace('/', '\')
    if (-not $expectedPinned.ContainsKey($relative))
    {
        throw "Release manifest contains an unreviewed payload path: $relative"
    }
    if (-not $manifestPaths.Add($relative))
    {
        throw "Release manifest contains a duplicate path: $relative"
    }
    $path = [System.IO.Path]::GetFullPath((Join-Path $stageFull $relative))
    $prefix = $stageFull.TrimEnd('\') + '\'
    if (-not $path.StartsWith($prefix, [System.StringComparison]::OrdinalIgnoreCase))
    {
        throw "Manifest path escapes stage directory: $relative"
    }
    if (-not (Test-Path -LiteralPath $path -PathType Leaf))
    {
        throw "Manifest-owned staged file is missing: $relative"
    }

    $file = Get-Item -LiteralPath $path
    $hash = (Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash
    if ($file.Length -ne [Int64]$entry.bytes -or
        -not [string]::Equals($hash, [string]$entry.sha256, [System.StringComparison]::OrdinalIgnoreCase))
    {
        throw "Staged file does not match release manifest: $relative"
    }

    $expected = $expectedPinned[$relative]
    if ($file.Length -ne [Int64]$expected[0] -or
        -not [string]::Equals($hash, [string]$expected[1], [System.StringComparison]::OrdinalIgnoreCase))
    {
        throw "Staged file does not match accepted v0.39 identity: $relative"
    }
}

foreach ($relative in $expectedPinned.Keys)
{
    if (-not $manifestPaths.Contains($relative))
    {
        throw "Release manifest omits required pinned payload: $relative"
    }
}

$allowedStage = New-Object 'System.Collections.Generic.HashSet[string]' -ArgumentList ([System.StringComparer]::OrdinalIgnoreCase)
[void]$allowedStage.Add('InlineEqReleaseManifest.json')
foreach ($relative in $manifestPaths)
{
    [void]$allowedStage.Add($relative)
}

foreach ($file in @(Get-ChildItem -LiteralPath $stageFull -Recurse -File -Force))
{
    $relative = $file.FullName.Substring($stageFull.TrimEnd('\').Length).TrimStart('\')
    if (-not $allowedStage.Contains($relative))
    {
        throw "Unexpected file exists in release stage: $relative"
    }
}

'PHASE4_PAYLOAD_HASHES=PASS'

& $sourceGate -NsisScript $nsisScript -TransactionHelper $transactionHelper -TransactionSupportDirectory $transactionSupportDir -RegistrationAudit $registrationAudit

if ([string]::IsNullOrWhiteSpace($MakeNsisPath))
{
    $command = Get-Command makensis.exe -ErrorAction SilentlyContinue
    if ($null -ne $command)
    {
        $MakeNsisPath = $command.Source
    }
    else
    {
        $candidates = @()
        if (-not [string]::IsNullOrWhiteSpace(${env:ProgramFiles(x86)}))
        {
            $candidates += Join-Path ${env:ProgramFiles(x86)} 'NSIS\makensis.exe'
        }
        if (-not [string]::IsNullOrWhiteSpace($env:ProgramFiles))
        {
            $candidates += Join-Path $env:ProgramFiles 'NSIS\makensis.exe'
        }

        foreach ($candidate in $candidates)
        {
            if (-not [string]::IsNullOrWhiteSpace($candidate) -and
                (Test-Path -LiteralPath $candidate -PathType Leaf))
            {
                $MakeNsisPath = $candidate
                break
            }
        }
    }
}

if ([string]::IsNullOrWhiteSpace($MakeNsisPath) -or
    -not (Test-Path -LiteralPath $MakeNsisPath -PathType Leaf))
{
    throw 'NSIS makensis.exe was not found. Install NSIS 3.13 or pass -MakeNsisPath explicitly.'
}

$nsisVersionText = (& $MakeNsisPath /VERSION 2>&1 | Out-String).Trim()
if ($LASTEXITCODE -ne 0 -or $nsisVersionText -notmatch '^(?i:v?3\.13)$')
{
    throw "Exactly NSIS 3.13 is required. Detected: $nsisVersionText"
}

'PHASE4_INSTALLER_TOOL=NSIS_3_13'

$sourceHead = (& git -C $repoRoot rev-parse HEAD).Trim()
if ($LASTEXITCODE -ne 0 -or -not ($sourceHead -match '^[0-9a-fA-F]{40}$'))
{
    throw 'Could not resolve installer source repository HEAD.'
}

$gitStatus = @(& git -C $repoRoot status --porcelain --untracked-files=normal)
if ($LASTEXITCODE -ne 0)
{
    throw 'Could not verify installer source working-tree cleanliness.'
}

if (@($gitStatus).Count -ne 0)
{
    throw ("Installer build requires a clean Git working tree. Dirty entries: " + (($gitStatus | ForEach-Object { [string]$_ }) -join '; '))
}

"PHASE4_INSTALLER_SOURCE_TREE=CLEAN"
"PHASE4_INSTALLER_SOURCE_HEAD=$sourceHead"
"PHASE4_STAGE_PACKAGING_HEAD=$([string]$manifest.packagingRepositoryHead)"

$versionMatch = [regex]::Match($Version, '^(\d+)\.(\d+)\.(\d+)')
if (-not $versionMatch.Success)
{
    throw "Could not derive Windows VERSION_QUAD from product version: $Version"
}
$versionQuad = '{0}.{1}.{2}.0' -f $versionMatch.Groups[1].Value, $versionMatch.Groups[2].Value, $versionMatch.Groups[3].Value

if (Test-Path -LiteralPath $outputFull)
{
    if (-not $Force)
    {
        throw "Installer output directory already exists. Use -Force to replace it: $outputFull"
    }
    Remove-Item -LiteralPath $outputFull -Recurse -Force
}
New-Item -ItemType Directory -Path $outputFull -Force | Out-Null

$arguments = @(
    '/V4',
    '/NOCD',
    ('/DPRODUCT_VERSION=' + $Version),
    ('/DVERSION_QUAD=' + $versionQuad),
    ('/DPUBLISHER=' + $Publisher),
    ('/DSTAGE_DIR=' + $stageFull),
    ('/DOUTPUT_DIR=' + $outputFull),
    ('/DICON_FILE=' + ([System.IO.Path]::GetFullPath($iconPath))),
    ('/DTRANSACTION_HELPER=' + ([System.IO.Path]::GetFullPath($transactionHelper))),
    ('/DTRANSACTION_SUPPORT_DIR=' + ([System.IO.Path]::GetFullPath($transactionSupportDir))),
    ('/DREGISTRATION_AUDIT=' + ([System.IO.Path]::GetFullPath($registrationAudit))),
    ([System.IO.Path]::GetFullPath($nsisScript))
)

& $MakeNsisPath @arguments
if ($LASTEXITCODE -ne 0)
{
    throw "makensis failed with exit code $LASTEXITCODE."
}

$setupPath = Join-Path $outputFull ('InlineEQ-ASIO-Setup-' + $Version + '-x64.exe')
if (-not (Test-Path -LiteralPath $setupPath -PathType Leaf))
{
    throw "Expected setup executable was not produced: $setupPath"
}

$setup = Get-Item -LiteralPath $setupPath
$setupHash = (Get-FileHash -LiteralPath $setup.FullName -Algorithm SHA256).Hash

"PHASE4_INSTALLER_PATH=$($setup.FullName)"
"PHASE4_INSTALLER_BYTES=$($setup.Length)"
"PHASE4_INSTALLER_SHA256=$setupHash"
'PHASE4_INSTALLER_BUILD=PASS'
'PHASE4_INSTALLER_ARCH=x64'
'PHASE4_INSTALLER_SCOPE=perMachine'
'PHASE4_INSTALLER_SIGNED=NO'
'PHASE4_SELFREG_ABSENT=PASS'
'PHASE4_REGISTRY_AUTHORING=SOURCE_READY'
'PHASE4_REGISTRY64_ONLY=SOURCE_READY'
'PHASE4_ACTIVE_RUNTIME_GUARD=SOURCE_READY'
'PHASE4_UPGRADE_ROLLBACK=SOURCE_READY'
)
{
    throw 'Release manifest does not identify the reviewed v0.39/unsigned NSIS 3.13 packaging contract.'
}

if ([string]$manifest.presetSemantics.defaultFactoryPreset -ne 'presets/InlineEQ-Neutral.json' -or
    [string]$manifest.presetSemantics.sourceFaithfulExamplePreset -ne 'presets/DT770-Oratory1990.json' -or
    [string]$manifest.presetSemantics.source -ne 'oratory1990 Calculator App v2.12 PDF dated 2025-07-30' -or
    [double]$manifest.presetSemantics.sourcePreampDb -ne -3.3 -or
    [string]$manifest.presetSemantics.filterMode -ne 'EQUALIZER_APO_RBJ_Q' -or
    [bool]$manifest.presetSemantics.recommendationIsSeparateFromSourcePreamp -ne $true -or
    [string]$manifest.presetSemantics.durableCurrentPreset -ne '%LOCALAPPDATA%/InlineEQ/CurrentPreset.json')
{
    throw 'Release manifest preset semantics do not match the accepted v0.39 release contract.'
}

"PHASE4_STAGE_MANIFEST_SHA256=$manifestSha256"
'PHASE4_PAYLOAD_MANIFEST=PASS'

$expectedPinned = @{
    'InlineEqAsioProxy.dll' = @([Int64]273920, '123C7D5AED33BC51C5A497AD3A108D28E0FF5D6FF236AD56947696E6AF0362F0')
    'InlineEqControlPanel.exe' = @([Int64]475136, '24FE23AA96115A08A548946B467C93F6DDFDE7AE2B3E55845CF6BC6751EBFD41')
    'InlineEqBackendPanelLauncher.exe' = @([Int64]28672, 'E390A10A23A0D479C6A70BFE035650B0770BAC8B737FDEF0F950FE625F927EB6')
    'presets\InlineEQ-Neutral.json' = @([Int64]197, '779DACFC53957501F6F8345E432C9792729909B81B59836AC1C5AC3A8BAB7653')
    'presets\DT770-Oratory1990.json' = @([Int64]1131, '614EC32FC7FB79C555C38D8459E0A8F389AF8C407B09356D0B8DE782DA4021CA')
}

$manifestPaths = New-Object 'System.Collections.Generic.HashSet[string]' -ArgumentList ([System.StringComparer]::OrdinalIgnoreCase)
foreach ($entry in @($manifest.files))
{
    $relative = ([string]$entry.path).Replace('/', '\')
    if (-not $manifestPaths.Add($relative))
    {
        throw "Release manifest contains a duplicate path: $relative"
    }
    $path = [System.IO.Path]::GetFullPath((Join-Path $stageFull $relative))
    $prefix = $stageFull.TrimEnd('\') + '\'
    if (-not $path.StartsWith($prefix, [System.StringComparison]::OrdinalIgnoreCase))
    {
        throw "Manifest path escapes stage directory: $relative"
    }
    if (-not (Test-Path -LiteralPath $path -PathType Leaf))
    {
        throw "Manifest-owned staged file is missing: $relative"
    }

    $file = Get-Item -LiteralPath $path
    $hash = (Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash
    if ($file.Length -ne [Int64]$entry.bytes -or
        -not [string]::Equals($hash, [string]$entry.sha256, [System.StringComparison]::OrdinalIgnoreCase))
    {
        throw "Staged file does not match release manifest: $relative"
    }

    if ($expectedPinned.ContainsKey($relative))
    {
        $expected = $expectedPinned[$relative]
        if ($file.Length -ne [Int64]$expected[0] -or
            -not [string]::Equals($hash, [string]$expected[1], [System.StringComparison]::OrdinalIgnoreCase))
        {
            throw "Staged file does not match accepted v0.39 identity: $relative"
        }
    }
}

foreach ($relative in $expectedPinned.Keys)
{
    if (-not $manifestPaths.Contains($relative))
    {
        throw "Release manifest omits required pinned payload: $relative"
    }
}

$allowedStage = New-Object 'System.Collections.Generic.HashSet[string]' -ArgumentList ([System.StringComparer]::OrdinalIgnoreCase)
[void]$allowedStage.Add('InlineEqReleaseManifest.json')
foreach ($relative in $manifestPaths)
{
    [void]$allowedStage.Add($relative)
}

foreach ($file in @(Get-ChildItem -LiteralPath $stageFull -Recurse -File -Force))
{
    $relative = $file.FullName.Substring($stageFull.TrimEnd('\').Length).TrimStart('\')
    if (-not $allowedStage.Contains($relative))
    {
        throw "Unexpected file exists in release stage: $relative"
    }
}

'PHASE4_PAYLOAD_HASHES=PASS'

& $sourceGate -NsisScript $nsisScript -TransactionHelper $transactionHelper -TransactionSupportDirectory $transactionSupportDir -RegistrationAudit $registrationAudit

if ([string]::IsNullOrWhiteSpace($MakeNsisPath))
{
    $command = Get-Command makensis.exe -ErrorAction SilentlyContinue
    if ($null -ne $command)
    {
        $MakeNsisPath = $command.Source
    }
    else
    {
        $candidates = @()
        if (-not [string]::IsNullOrWhiteSpace(${env:ProgramFiles(x86)}))
        {
            $candidates += Join-Path ${env:ProgramFiles(x86)} 'NSIS\makensis.exe'
        }
        if (-not [string]::IsNullOrWhiteSpace($env:ProgramFiles))
        {
            $candidates += Join-Path $env:ProgramFiles 'NSIS\makensis.exe'
        }

        foreach ($candidate in $candidates)
        {
            if (-not [string]::IsNullOrWhiteSpace($candidate) -and
                (Test-Path -LiteralPath $candidate -PathType Leaf))
            {
                $MakeNsisPath = $candidate
                break
            }
        }
    }
}

if ([string]::IsNullOrWhiteSpace($MakeNsisPath) -or
    -not (Test-Path -LiteralPath $MakeNsisPath -PathType Leaf))
{
    throw 'NSIS makensis.exe was not found. Install NSIS 3.13 or pass -MakeNsisPath explicitly.'
}

$nsisVersionText = (& $MakeNsisPath /VERSION 2>&1 | Out-String).Trim()
if ($LASTEXITCODE -ne 0 -or $nsisVersionText -notmatch '^(?i:v?3\.13)$')
{
    throw "Exactly NSIS 3.13 is required. Detected: $nsisVersionText"
}

'PHASE4_INSTALLER_TOOL=NSIS_3_13'

$sourceHead = (& git -C $repoRoot rev-parse HEAD).Trim()
if ($LASTEXITCODE -ne 0 -or -not ($sourceHead -match '^[0-9a-fA-F]{40}$'))
{
    throw 'Could not resolve installer source repository HEAD.'
}

$gitStatus = @(& git -C $repoRoot status --porcelain --untracked-files=normal)
if ($LASTEXITCODE -ne 0)
{
    throw 'Could not verify installer source working-tree cleanliness.'
}

if (@($gitStatus).Count -ne 0)
{
    throw ("Installer build requires a clean Git working tree. Dirty entries: " + (($gitStatus | ForEach-Object { [string]$_ }) -join '; '))
}

"PHASE4_INSTALLER_SOURCE_TREE=CLEAN"
"PHASE4_INSTALLER_SOURCE_HEAD=$sourceHead"
"PHASE4_STAGE_PACKAGING_HEAD=$([string]$manifest.packagingRepositoryHead)"

$versionMatch = [regex]::Match($Version, '^(\d+)\.(\d+)\.(\d+)')
if (-not $versionMatch.Success)
{
    throw "Could not derive Windows VERSION_QUAD from product version: $Version"
}
$versionQuad = '{0}.{1}.{2}.0' -f $versionMatch.Groups[1].Value, $versionMatch.Groups[2].Value, $versionMatch.Groups[3].Value

if (Test-Path -LiteralPath $outputFull)
{
    if (-not $Force)
    {
        throw "Installer output directory already exists. Use -Force to replace it: $outputFull"
    }
    Remove-Item -LiteralPath $outputFull -Recurse -Force
}
New-Item -ItemType Directory -Path $outputFull -Force | Out-Null

$arguments = @(
    '/V4',
    '/NOCD',
    ('/DPRODUCT_VERSION=' + $Version),
    ('/DVERSION_QUAD=' + $versionQuad),
    ('/DPUBLISHER=' + $Publisher),
    ('/DSTAGE_DIR=' + $stageFull),
    ('/DOUTPUT_DIR=' + $outputFull),
    ('/DICON_FILE=' + ([System.IO.Path]::GetFullPath($iconPath))),
    ('/DTRANSACTION_HELPER=' + ([System.IO.Path]::GetFullPath($transactionHelper))),
    ('/DTRANSACTION_SUPPORT_DIR=' + ([System.IO.Path]::GetFullPath($transactionSupportDir))),
    ('/DREGISTRATION_AUDIT=' + ([System.IO.Path]::GetFullPath($registrationAudit))),
    ([System.IO.Path]::GetFullPath($nsisScript))
)

& $MakeNsisPath @arguments
if ($LASTEXITCODE -ne 0)
{
    throw "makensis failed with exit code $LASTEXITCODE."
}

$setupPath = Join-Path $outputFull ('InlineEQ-ASIO-Setup-' + $Version + '-x64.exe')
if (-not (Test-Path -LiteralPath $setupPath -PathType Leaf))
{
    throw "Expected setup executable was not produced: $setupPath"
}

$setup = Get-Item -LiteralPath $setupPath
$setupHash = (Get-FileHash -LiteralPath $setup.FullName -Algorithm SHA256).Hash

"PHASE4_INSTALLER_PATH=$($setup.FullName)"
"PHASE4_INSTALLER_BYTES=$($setup.Length)"
"PHASE4_INSTALLER_SHA256=$setupHash"
'PHASE4_INSTALLER_BUILD=PASS'
'PHASE4_INSTALLER_ARCH=x64'
'PHASE4_INSTALLER_SCOPE=perMachine'
'PHASE4_INSTALLER_SIGNED=NO'
'PHASE4_SELFREG_ABSENT=PASS'
'PHASE4_REGISTRY_AUTHORING=SOURCE_READY'
'PHASE4_REGISTRY64_ONLY=SOURCE_READY'
'PHASE4_ACTIVE_RUNTIME_GUARD=SOURCE_READY'
'PHASE4_UPGRADE_ROLLBACK=SOURCE_READY'
