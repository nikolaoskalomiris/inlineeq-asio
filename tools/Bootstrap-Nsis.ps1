[CmdletBinding()]
param(
    [string]$CacheRoot = '',
    [switch]$Force
)

Set-StrictMode -Version 2.0
$ErrorActionPreference = 'Stop'

if ($env:OS -ne 'Windows_NT')
{
    throw 'The pinned NSIS bootstrap is supported on Windows only.'
}

$repoRoot = Split-Path -Parent $PSScriptRoot
$nsisVersion = '3.13'
$archiveName = 'nsis-3.13.zip'
$archiveUrl = 'https://github.com/tauri-apps/binary-releases/releases/download/nsis-3.13/nsis-3.13.zip'
$archiveBytes = [Int64]2363925
$archiveSha256 = 'BA63DFFC4410EE89193E1CB5A41989991BD77C61068DA17E3156D136B7B0B3D8'

if ([string]::IsNullOrWhiteSpace($CacheRoot))
{
    $CacheRoot = Join-Path $repoRoot '.tools\nsis'
}

$cacheFull = [System.IO.Path]::GetFullPath($CacheRoot)
$toolRoot = Join-Path $cacheFull ('nsis-' + $nsisVersion)
$makeNsis = Join-Path $toolRoot 'makensis.exe'

function Test-ExactNsisVersion {
    param([Parameter(Mandatory=$true)][string]$Path)

    if (-not (Test-Path -LiteralPath $Path -PathType Leaf))
    {
        return $false
    }

    $versionText = (& $Path /VERSION 2>&1 | Out-String).Trim()
    if ($LASTEXITCODE -ne 0)
    {
        return $false
    }

    return ($versionText -match '^(?i:v?3\.13)$')
}

function Assert-ZipSignature {
    param([Parameter(Mandatory=$true)][string]$Path)

    $file = Get-Item -LiteralPath $Path
    if ($file.Length -lt 4)
    {
        throw "NSIS download is too small to be a ZIP archive: $($file.Length) bytes."
    }

    $signature = [byte[]](0, 0, 0, 0)
    $stream = [System.IO.File]::OpenRead($file.FullName)
    try
    {
        $read = $stream.Read($signature, 0, 4)
    }
    finally
    {
        $stream.Dispose()
    }

    if ($read -ne 4 -or
        $signature[0] -ne 0x50 -or
        $signature[1] -ne 0x4B -or
        $signature[2] -ne 0x03 -or
        $signature[3] -ne 0x04)
    {
        throw 'NSIS download is not a ZIP payload. Refusing SourceForge landing/redirect HTML or other unexpected content.'
    }
}

function Write-BootstrapResult {
    param(
        [Parameter(Mandatory=$true)][string]$CacheState
    )

    "NSIS_BOOTSTRAP_VERSION=$nsisVersion"
    "NSIS_BOOTSTRAP_SOURCE=TAURI_GITHUB_MIRROR_OF_OFFICIAL_SOURCEFORGE_ZIP"
    "NSIS_BOOTSTRAP_ARCHIVE_PIN_BYTES=$archiveBytes"
    "NSIS_BOOTSTRAP_ARCHIVE_PIN_SHA256=$archiveSha256"
    "NSIS_BOOTSTRAP_CACHE=$CacheState"
    "NSIS_BOOTSTRAP_MAKENSIS=$makeNsis"
    'NSIS_BOOTSTRAP=PASS'
}

if (Test-Path -LiteralPath $toolRoot)
{
    if ((Test-ExactNsisVersion -Path $makeNsis) -and -not $Force)
    {
        Write-BootstrapResult -CacheState 'HIT_VERIFIED'
        return
    }

    if (-not $Force)
    {
        throw "Repo-local NSIS cache is present but invalid. Re-run with -Force to replace it: $toolRoot"
    }

    Remove-Item -LiteralPath $toolRoot -Recurse -Force
}

New-Item -ItemType Directory -Path $cacheFull -Force | Out-Null

$processId = [System.Diagnostics.Process]::GetCurrentProcess().Id
$workRoot = Join-Path $cacheFull ('.bootstrap-' + $processId)
$archivePath = Join-Path $workRoot $archiveName
$extractRoot = Join-Path $workRoot 'extract'

try
{
    if (Test-Path -LiteralPath $workRoot)
    {
        Remove-Item -LiteralPath $workRoot -Recurse -Force
    }

    New-Item -ItemType Directory -Path $workRoot -Force | Out-Null

    $previousProtocol = [Net.ServicePointManager]::SecurityProtocol
    try
    {
        [Net.ServicePointManager]::SecurityProtocol = $previousProtocol -bor [Net.SecurityProtocolType]::Tls12
        Invoke-WebRequest -Uri $archiveUrl -OutFile $archivePath -UseBasicParsing
    }
    finally
    {
        [Net.ServicePointManager]::SecurityProtocol = $previousProtocol
    }

    if (-not (Test-Path -LiteralPath $archivePath -PathType Leaf))
    {
        throw 'NSIS download completed without producing the expected archive.'
    }

    $downloadFile = Get-Item -LiteralPath $archivePath
    "NSIS_BOOTSTRAP_DOWNLOAD_BYTES=$($downloadFile.Length)"
    if ($downloadFile.Length -ne $archiveBytes)
    {
        throw "NSIS archive byte count mismatch. Expected $archiveBytes, got $($downloadFile.Length)."
    }
    'NSIS_BOOTSTRAP_ARCHIVE_BYTES=PASS'
    Assert-ZipSignature -Path $archivePath
    'NSIS_BOOTSTRAP_ZIP_SIGNATURE=PASS'

    $downloadHash = (Get-FileHash -LiteralPath $archivePath -Algorithm SHA256).Hash
    "NSIS_BOOTSTRAP_ARCHIVE_SHA256=$downloadHash"
    if (-not [string]::Equals(
            $downloadHash,
            $archiveSha256,
            [System.StringComparison]::OrdinalIgnoreCase))
    {
        throw "NSIS archive SHA256 mismatch. Expected $archiveSha256, got $downloadHash."
    }

    New-Item -ItemType Directory -Path $extractRoot -Force | Out-Null
    Expand-Archive -LiteralPath $archivePath -DestinationPath $extractRoot -Force

    $makeNsisMatches = @(Get-ChildItem -LiteralPath $extractRoot -Filter 'makensis.exe' -File -Recurse)
    if ($makeNsisMatches.Count -ne 1)
    {
        throw "Pinned NSIS archive layout is unexpected. makensis.exe count=$($makeNsisMatches.Count)."
    }

    $candidateMakeNsis = $makeNsisMatches[0].FullName
    $candidateRoot = Split-Path -Parent $candidateMakeNsis
    if ((Split-Path -Leaf $candidateRoot) -ne ('nsis-' + $nsisVersion))
    {
        throw "Pinned NSIS archive root is unexpected: $candidateRoot"
    }

    if (-not (Test-ExactNsisVersion -Path $candidateMakeNsis))
    {
        throw 'Downloaded NSIS compiler does not report exactly version 3.13.'
    }

    Move-Item -LiteralPath $candidateRoot -Destination $toolRoot

    if (-not (Test-ExactNsisVersion -Path $makeNsis))
    {
        throw 'Repo-local NSIS compiler failed post-bootstrap version verification.'
    }

    Write-BootstrapResult -CacheState 'MISS_FETCHED_VERIFIED'
}
finally
{
    if (Test-Path -LiteralPath $workRoot)
    {
        Remove-Item -LiteralPath $workRoot -Recurse -Force -ErrorAction SilentlyContinue
    }
}
