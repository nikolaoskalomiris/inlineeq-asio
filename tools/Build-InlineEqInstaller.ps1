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

if ($Version -ne '1.0.2')
{
    throw 'This reviewed installer source candidate is pinned to public product version 1.0.2.'
}
$nsisScript = Join-Path $repoRoot 'packaging\nsis\InlineEQ-ASIO.nsi'
$transactionHelper = Join-Path $repoRoot 'packaging\nsis\InlineEqInstallerTransaction.ps1'
$transactionSupportDir = Join-Path $repoRoot 'packaging\nsis'
$sourceGate = Join-Path $repoRoot 'tools\Test-InlineEqInstallerSource.ps1'
$nsisBootstrap = Join-Path $repoRoot 'tools\Bootstrap-Nsis.ps1'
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

foreach ($path in @($nsisScript, $transactionHelper, $sourceGate, $nsisBootstrap, $registrationAudit, $releaseStageTool, $iconPath))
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

$releaseStageToolBlob = (& git -C $repoRoot rev-parse 'HEAD:tools/Stage-InlineEqRelease.ps1' 2>&1 | Out-String).Trim()
if ($LASTEXITCODE -ne 0 -or -not ($releaseStageToolBlob -match '^[0-9a-fA-F]{40}$'))
{
    throw 'Could not resolve the tracked Git blob identity for Stage-InlineEqRelease.ps1.'
}

if (-not [string]::Equals(
        $releaseStageToolBlob,
        'b994774b2f72d778d43246ece2f6cd9ef43fd125',
        [System.StringComparison]::OrdinalIgnoreCase))
{
    throw 'Release staging tool tracked source no longer matches the reviewed v1.0.2 staging implementation.'
}

"PHASE4_RELEASE_STAGE_TOOL_GIT_BLOB=$releaseStageToolBlob"
'PHASE4_RELEASE_STAGE_TOOL_IDENTITY_MODE=TRACKED_GIT_BLOB_PLUS_CLEAN_TREE'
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

if ([string]$manifest.releaseRuntime.version -ne 'v1.0.2' -or
    [string]$manifest.releaseRuntime.behaviorBaseline -ne 'v1.0.1' -or
    [string]$manifest.releaseRuntime.behaviorBaselineCommit -ne '1e021a0156e01577597e0b3196288339161b9e8e' -or
    [string]$manifest.releaseRuntime.sourceBuildCommit -notmatch '^[0-9a-fA-F]{40}\z' -or
    [string]$manifest.releaseRuntime.buildArtifact -ne 'InlineEqAsioProxyV102.dll' -or
    [string]$manifest.installer.technology -ne 'NSIS' -or
    [string]$manifest.installer.requiredVersion -ne '3.13' -or
    [bool]$manifest.installer.signed -ne $false -or
    [string]$manifest.packagingRepositoryHead -notmatch '^[0-9a-fA-F]{40}\z')
{
    throw 'Release manifest does not identify the reviewed public v1.0.2 candidate / v1.0.1 behavior baseline / unsigned NSIS 3.13 packaging contract.'
}

if ([string]$manifest.presetSemantics.defaultFactoryPreset -ne 'presets/InlineEQ-Neutral.json' -or
    [string]$manifest.presetSemantics.sourceFaithfulExamplePreset -ne 'presets/DT770-Oratory1990.json' -or
    [string]$manifest.presetSemantics.source -ne 'oratory1990 Calculator App v2.12 PDF dated 2025-07-30' -or
    [double]$manifest.presetSemantics.sourcePreampDb -ne -3.3 -or
    [string]$manifest.presetSemantics.filterMode -ne 'EQUALIZER_APO_RBJ_Q' -or
    [bool]$manifest.presetSemantics.recommendationIsSeparateFromSourcePreamp -ne $true -or
    [string]$manifest.presetSemantics.durableCurrentPreset -ne '%LOCALAPPDATA%/InlineEQ/CurrentPreset.json')
{
    throw 'Release manifest preset semantics do not match the v1.0.2 release contract.'
}
"PHASE4_STAGE_MANIFEST_SHA256=$manifestSha256"
'PHASE4_PAYLOAD_MANIFEST=PASS'

$expectedPaths = @(
    'InlineEqAsioProxy.dll',
    'InlineEqControlPanel.exe',
    'InlineEqBackendPanelLauncher.exe',
    'presets\InlineEQ-Neutral.json',
    'presets\DT770-Oratory1990.json',
    'LICENSE.txt',
    'THIRD_PARTY_NOTICES.txt'
)

$expectedStatic = @{
    'presets\InlineEQ-Neutral.json' = @([Int64]197, '779DACFC53957501F6F8345E432C9792729909B81B59836AC1C5AC3A8BAB7653')
    'presets\DT770-Oratory1990.json' = @([Int64]1131, '614EC32FC7FB79C555C38D8459E0A8F389AF8C407B09356D0B8DE782DA4021CA')
    'LICENSE.txt' = @([Int64]35150, 'E57F1C320B8CF8798A7D2FF83A6F9E06A33A03585F6E065FEA97F1D86DB84052')
    'THIRD_PARTY_NOTICES.txt' = @([Int64]2196, '51133C3413A9D1CD65E54728695789ADD0BD2542971BA0D051AF09649119A09A')
}

# Repo-authored release text is content-pinned to the exact tracked source while
# permitting the only two checkout representations we accept: LF and CRLF.
# The stage manifest still pins the exact bytes/hash actually embedded.
$acceptedTextLineEndingAlternates = @{
    'LICENSE.txt' = @([Int64]35825, 'BFDE1FD94C3B17B89FBBFA6321660C8284F631BF126DB1E0A32C897944A842DB')
    'THIRD_PARTY_NOTICES.txt' = @([Int64]2258, '140546CB3F046B7817E9D1279103B4D693A657FB904E207480A47CB77BC3DC11')
}

$textSourceGitBlobs = @{
    'LICENSE.txt' = @('LICENSE', '53d1f3d01864c35841739c55aeba9700657627b7')
    'THIRD_PARTY_NOTICES.txt' = @('THIRD_PARTY_NOTICES.txt', '95b2db32f970902ffc90d744989c1c6af9268c2a')
}

foreach ($relative in $textSourceGitBlobs.Keys)
{
    $sourceIdentity = $textSourceGitBlobs[$relative]
    $trackedBlob = (& git -C $repoRoot rev-parse ('HEAD:' + [string]$sourceIdentity[0]) 2>&1 | Out-String).Trim()
    if ($LASTEXITCODE -ne 0 -or
        -not [string]::Equals(
            $trackedBlob,
            [string]$sourceIdentity[1],
            [System.StringComparison]::OrdinalIgnoreCase))
    {
        throw "Tracked release text source identity changed: $relative"
    }
}

'PHASE4_RELEASE_TEXT_GIT_BLOBS=PASS'

$manifestFiles = @($manifest.files)
if ($manifestFiles.Count -ne $expectedPaths.Count)
{
    throw "Release manifest file count mismatch. Expected $($expectedPaths.Count), got $($manifestFiles.Count)."
}

$expectedPathSet = New-Object 'System.Collections.Generic.HashSet[string]' -ArgumentList ([System.StringComparer]::OrdinalIgnoreCase)
foreach ($relative in $expectedPaths)
{
    [void]$expectedPathSet.Add($relative)
}

$releaseBinaryPaths = New-Object 'System.Collections.Generic.HashSet[string]' -ArgumentList ([System.StringComparer]::OrdinalIgnoreCase)
foreach ($relative in @('InlineEqAsioProxy.dll', 'InlineEqControlPanel.exe', 'InlineEqBackendPanelLauncher.exe'))
{
    [void]$releaseBinaryPaths.Add($relative)
}

function Assert-StagedBinaryVersion {
    param(
        [Parameter(Mandatory=$true)][string]$Path,
        [Parameter(Mandatory=$true)][string]$RelativePath
    )

    $info = [System.Diagnostics.FileVersionInfo]::GetVersionInfo($Path)
    if ($info.FileMajorPart -ne 1 -or
        $info.FileMinorPart -ne 0 -or
        $info.FileBuildPart -ne 2 -or
        $info.FilePrivatePart -ne 0 -or
        $info.ProductMajorPart -ne 1 -or
        $info.ProductMinorPart -ne 0 -or
        $info.ProductBuildPart -ne 2 -or
        $info.ProductPrivatePart -ne 0)
    {
        throw "Staged v1.0.2 binary has inconsistent Windows version metadata: $RelativePath"
    }

    ("PHASE4_V102_BINARY_VERSION={0}:file={1}:product={2}" -f $RelativePath, $info.FileVersion, $info.ProductVersion)
}

$manifestPaths = New-Object 'System.Collections.Generic.HashSet[string]' -ArgumentList ([System.StringComparer]::OrdinalIgnoreCase)
foreach ($entry in $manifestFiles)
{
    $relative = ([string]$entry.path).Replace('/', '\')
    if (-not $expectedPathSet.Contains($relative))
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

    if ($expectedStatic.ContainsKey($relative))
    {
        $expected = $expectedStatic[$relative]
        $matchesAcceptedIdentity = (
            $file.Length -eq [Int64]$expected[0] -and
            [string]::Equals($hash, [string]$expected[1], [System.StringComparison]::OrdinalIgnoreCase))

        if (-not $matchesAcceptedIdentity -and $acceptedTextLineEndingAlternates.ContainsKey($relative))
        {
            $alternate = $acceptedTextLineEndingAlternates[$relative]
            $matchesAcceptedIdentity = (
                $file.Length -eq [Int64]$alternate[0] -and
                [string]::Equals($hash, [string]$alternate[1], [System.StringComparison]::OrdinalIgnoreCase))

            if ($matchesAcceptedIdentity)
            {
                "PHASE4_TEXT_LINE_ENDING_VARIANT=${relative}:CRLF"
            }
        }

        if (-not $matchesAcceptedIdentity)
        {
            throw "Staged static release file does not match the reviewed v1.0.2 source identity: $relative"
        }
    }

    if ($releaseBinaryPaths.Contains($relative))
    {
        Assert-StagedBinaryVersion -Path $path -RelativePath $relative
    }
}

foreach ($relative in $expectedPaths)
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

& $sourceGate -NsisScript $nsisScript -TransactionHelper $transactionHelper -TransactionSupportDirectory $transactionSupportDir -RegistrationAudit $registrationAudit -NsisBootstrap $nsisBootstrap

$nsisToolSource = 'EXPLICIT_OVERRIDE'
if ([string]::IsNullOrWhiteSpace($MakeNsisPath))
{
    & $nsisBootstrap
    $MakeNsisPath = Join-Path $repoRoot '.tools\nsis\nsis-3.13\makensis.exe'
    $nsisToolSource = 'PINNED_BOOTSTRAP'
}

if (-not (Test-Path -LiteralPath $MakeNsisPath -PathType Leaf))
{
    throw "NSIS makensis.exe was not found after toolchain resolution: $MakeNsisPath"
}

$nsisVersionText = (& $MakeNsisPath /VERSION 2>&1 | Out-String).Trim()
if ($LASTEXITCODE -ne 0 -or $nsisVersionText -notmatch '^(?i:v?3\.13)$')
{
    throw "Exactly NSIS 3.13 is required. Detected: $nsisVersionText"
}

'PHASE4_INSTALLER_TOOL=NSIS_3_13'
"PHASE4_INSTALLER_TOOL_SOURCE=$nsisToolSource"
"PHASE4_INSTALLER_TOOL_PATH=$([System.IO.Path]::GetFullPath($MakeNsisPath))"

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

if (-not [string]::Equals(
        [string]$manifest.packagingRepositoryHead,
        $sourceHead,
        [System.StringComparison]::OrdinalIgnoreCase) -or
    -not [string]::Equals(
        [string]$manifest.releaseRuntime.sourceBuildCommit,
        $sourceHead,
        [System.StringComparison]::OrdinalIgnoreCase))
{
    throw 'Release stage was not produced from the same clean Git commit as the installer build.'
}

"PHASE4_INSTALLER_SOURCE_TREE=CLEAN"
"PHASE4_INSTALLER_SOURCE_HEAD=$sourceHead"
"PHASE4_STAGE_PACKAGING_HEAD=$([string]$manifest.packagingRepositoryHead)"
'PHASE4_V102_SOURCE_COMMIT_MATCH=PASS'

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
