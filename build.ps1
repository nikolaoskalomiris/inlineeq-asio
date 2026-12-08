[CmdletBinding()]
param(
    [string]$AsioSdkDir = ''
)

Set-StrictMode -Version 2.0
$ErrorActionPreference = 'Stop'

$repoRoot = $PSScriptRoot
$version = '1.0.2'
$publisher = 'InlineEQ Audio'
$runtimeBuild = Join-Path $repoRoot 'production\phase5-release-universal-v0.39\build.ps1'
$stageTool = Join-Path $repoRoot 'tools\Stage-InlineEqRelease.ps1'
$installerBuild = Join-Path $repoRoot 'tools\Build-InlineEqInstaller.ps1'
$releaseRoot = Join-Path $repoRoot 'production\phase5-release-universal-v0.39\build-release-universal-x64\Release'
$stageRoot = Join-Path $repoRoot ('packaging\stage\' + $version)
$outputRoot = Join-Path $repoRoot ('packaging\out\' + $version)
$setupPath = Join-Path $outputRoot ('InlineEQ-ASIO-Setup-' + $version + '-x64.exe')

function Write-Step {
    param([Parameter(Mandatory=$true)][string]$Message)
    Write-Host ''
    Write-Host ('== ' + $Message + ' ==') -ForegroundColor Cyan
}

function Require-Command {
    param([Parameter(Mandatory=$true)][string]$Name)

    $command = Get-Command $Name -ErrorAction SilentlyContinue
    if ($null -eq $command) {
        throw "Required command was not found on PATH: $Name"
    }

    return $command
}

function Get-FileIdentity {
    param([Parameter(Mandatory=$true)][string]$Path)

    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) {
        throw "Expected build output is missing: $Path"
    }

    $file = Get-Item -LiteralPath $Path
    $sha256 = (Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash

    return [PSCustomObject]@{
        Path = $file.FullName
        Bytes = [Int64]$file.Length
        Sha256 = $sha256
    }
}

if ($env:OS -ne 'Windows_NT' -or -not [Environment]::Is64BitOperatingSystem) {
    throw 'InlineEQ ASIO builds require 64-bit Windows.'
}

if ($PSVersionTable.PSVersion.Major -lt 5 -or
    ($PSVersionTable.PSVersion.Major -eq 5 -and $PSVersionTable.PSVersion.Minor -lt 1)) {
    throw "Windows PowerShell 5.1 or later is required. Detected $($PSVersionTable.PSVersion)."
}

Write-Step 'Verifying build prerequisites'

$git = Require-Command -Name 'git.exe'
$cmake = Require-Command -Name 'cmake.exe'

$vswhere = Join-Path ([Environment]::GetFolderPath('ProgramFilesX86')) 'Microsoft Visual Studio\Installer\vswhere.exe'
if (-not (Test-Path -LiteralPath $vswhere -PathType Leaf)) {
    throw 'Visual Studio 2022 with the MSVC x64 C++ toolchain was not found (vswhere.exe is missing).'
}

$vsInstallPath = (& $vswhere -latest -products * -version '[17.0,18.0)' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath 2>&1 | Out-String).Trim()
if ($LASTEXITCODE -ne 0 -or [string]::IsNullOrWhiteSpace($vsInstallPath)) {
    throw 'Visual Studio 2022 / Build Tools with the MSVC x64 C++ workload was not found.'
}

$gitTop = (& $git.Source -C $repoRoot rev-parse --show-toplevel 2>&1 | Out-String).Trim()
if ($LASTEXITCODE -ne 0 -or [string]::IsNullOrWhiteSpace($gitTop)) {
    throw 'This verified release build requires a Git clone of the repository. GitHub source ZIPs do not contain the tracked Git identities used by the release gates.'
}

$gitTopFull = [System.IO.Path]::GetFullPath($gitTop).TrimEnd('\')
$repoRootFull = [System.IO.Path]::GetFullPath($repoRoot).TrimEnd('\')
if (-not [string]::Equals($gitTopFull, $repoRootFull, [System.StringComparison]::OrdinalIgnoreCase)) {
    throw "Run the root build from the InlineEQ repository root. Git root resolved to: $gitTopFull"
}

$gitStatus = @(& $git.Source -C $repoRoot status --porcelain --untracked-files=normal)
if ($LASTEXITCODE -ne 0) {
    throw 'Could not verify the Git working-tree state.'
}
if ($gitStatus.Count -ne 0) {
    throw ("The verified installer build requires a clean Git working tree. Commit/stash local changes first: " + (($gitStatus | ForEach-Object { [string]$_ }) -join '; '))
}

if ([string]::IsNullOrWhiteSpace($AsioSdkDir)) {
    $AsioSdkDir = [string]$env:ASIO_SDK_DIR
}

if ([string]::IsNullOrWhiteSpace($AsioSdkDir)) {
    Write-Host ''
    Write-Host 'InlineEQ requires a local Steinberg ASIO SDK checkout/source.' -ForegroundColor Yellow
    Write-Host 'Nothing will be downloaded automatically.' -ForegroundColor Yellow
    $AsioSdkDir = Read-Host 'Enter the ASIO SDK root containing common\asio.h'
}

if ([string]::IsNullOrWhiteSpace($AsioSdkDir)) {
    throw 'ASIO SDK path was not supplied. Set ASIO_SDK_DIR or pass -AsioSdkDir.'
}

$AsioSdkDir = $AsioSdkDir.Trim()
if ($AsioSdkDir.Length -ge 2 -and
    $AsioSdkDir[0] -eq [char]34 -and
    $AsioSdkDir[$AsioSdkDir.Length - 1] -eq [char]34) {
    $AsioSdkDir = $AsioSdkDir.Substring(1, $AsioSdkDir.Length - 2)
}
$AsioSdkDir = [System.IO.Path]::GetFullPath($AsioSdkDir)

foreach ($requiredHeader in @('common\asio.h', 'common\asiosys.h')) {
    $requiredPath = Join-Path $AsioSdkDir $requiredHeader
    if (-not (Test-Path -LiteralPath $requiredPath -PathType Leaf)) {
        throw "ASIO SDK is missing required file: $requiredPath"
    }
}

foreach ($requiredScript in @($runtimeBuild, $stageTool, $installerBuild)) {
    if (-not (Test-Path -LiteralPath $requiredScript -PathType Leaf)) {
        throw "Required InlineEQ build script is missing: $requiredScript"
    }
}

"INLINEEQ_BUILD_POWERSHELL=$($PSVersionTable.PSVersion)"
"INLINEEQ_BUILD_GIT=$($git.Source)"
"INLINEEQ_BUILD_CMAKE=$($cmake.Source)"
"INLINEEQ_BUILD_VS2022=$vsInstallPath"
"INLINEEQ_BUILD_ASIO_SDK=$AsioSdkDir"
'INLINEEQ_BUILD_PREREQUISITES=PASS'

Write-Step 'Building InlineEQ ASIO v1.0.2 release candidate and running deterministic gates'
& $runtimeBuild -AsioSdkDir $AsioSdkDir

$proxy = Get-FileIdentity -Path (Join-Path $releaseRoot 'InlineEqAsioProxyV102.dll')
$panel = Get-FileIdentity -Path (Join-Path $releaseRoot 'InlineEqControlPanel.exe')
$launcher = Get-FileIdentity -Path (Join-Path $releaseRoot 'InlineEqBackendPanelLauncher.exe')

"INLINEEQ_PUBLIC_PRODUCT_VERSION=$version"
'INLINEEQ_RUNTIME_VERSION=v1.0.2'
'INLINEEQ_BEHAVIOR_BASELINE=v1.0.1'
"INLINEEQ_CANDIDATE_PROXY_BYTES=$($proxy.Bytes)"
"INLINEEQ_CANDIDATE_PROXY_SHA256=$($proxy.Sha256)"
"INLINEEQ_CANDIDATE_CONTROL_PANEL_BYTES=$($panel.Bytes)"
"INLINEEQ_CANDIDATE_CONTROL_PANEL_SHA256=$($panel.Sha256)"
"INLINEEQ_CANDIDATE_BACKEND_LAUNCHER_BYTES=$($launcher.Bytes)"
"INLINEEQ_CANDIDATE_BACKEND_LAUNCHER_SHA256=$($launcher.Sha256)"
'INLINEEQ_V102_CANDIDATE_BUILD=PASS'

Write-Step 'Staging the verified InlineEQ ASIO v1.0.2 candidate payload'
& $stageTool -Version $version -StageDirectory $stageRoot -Force

Write-Step 'Bootstrapping pinned NSIS 3.13 and building the installer'
& $installerBuild -Version $version -Publisher $publisher -StageDirectory $stageRoot -OutputDirectory $outputRoot -Force

Write-Step 'Build summary'

$setup = Get-FileIdentity -Path $setupPath

"INLINEEQ_RUNTIME_PROXY_PATH=$($proxy.Path)"
"INLINEEQ_RUNTIME_PROXY_BYTES=$($proxy.Bytes)"
"INLINEEQ_RUNTIME_PROXY_SHA256=$($proxy.Sha256)"
"INLINEEQ_CONTROL_PANEL_PATH=$($panel.Path)"
"INLINEEQ_CONTROL_PANEL_BYTES=$($panel.Bytes)"
"INLINEEQ_CONTROL_PANEL_SHA256=$($panel.Sha256)"
"INLINEEQ_BACKEND_LAUNCHER_PATH=$($launcher.Path)"
"INLINEEQ_BACKEND_LAUNCHER_BYTES=$($launcher.Bytes)"
"INLINEEQ_BACKEND_LAUNCHER_SHA256=$($launcher.Sha256)"
"INLINEEQ_INSTALLER_PATH=$($setup.Path)"
"INLINEEQ_INSTALLER_BYTES=$($setup.Bytes)"
"INLINEEQ_INSTALLER_SHA256=$($setup.Sha256)"
'INLINEEQ_BUILD_REGISTRATION_CHANGED=NO'
'INLINEEQ_BUILD_INSTALLATION_CHANGED=NO'
'INLINEEQ_ROOT_BUILD=PASS'

Write-Host ''
Write-Host 'InlineEQ build completed successfully.' -ForegroundColor Green
Write-Host 'The build does not register or install the generated binaries.' -ForegroundColor Green
