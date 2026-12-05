[CmdletBinding()]
param(
    [string]$AsioSdkDir = ''
)

Set-StrictMode -Version 2.0
$ErrorActionPreference = 'Stop'

$repoRoot = $PSScriptRoot
$version = '1.0.0'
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

Write-Step 'Building accepted v0.39 runtime source for public v1.0.0 and running deterministic gates'
& $runtimeBuild -AsioSdkDir $AsioSdkDir

$proxy = Get-FileIdentity -Path (Join-Path $releaseRoot 'InlineEqAsioProxyV039.dll')
$panel = Get-FileIdentity -Path (Join-Path $releaseRoot 'InlineEqControlPanel.exe')
$launcher = Get-FileIdentity -Path (Join-Path $releaseRoot 'InlineEqBackendPanelLauncher.exe')

"INLINEEQ_PUBLIC_PRODUCT_VERSION=$version"
'INLINEEQ_RUNTIME_REVISION=v0.39'
"INLINEEQ_FRESH_PROXY_BYTES=$($proxy.Bytes)"
"INLINEEQ_FRESH_PROXY_SHA256=$($proxy.Sha256)"
"INLINEEQ_FRESH_CONTROL_PANEL_BYTES=$($panel.Bytes)"
"INLINEEQ_FRESH_CONTROL_PANEL_SHA256=$($panel.Sha256)"
"INLINEEQ_FRESH_BACKEND_LAUNCHER_BYTES=$($launcher.Bytes)"
"INLINEEQ_FRESH_BACKEND_LAUNCHER_SHA256=$($launcher.Sha256)"

$acceptedRuntimeIdentities = @(
    @('proxy', $proxy, [Int64]273920, '123C7D5AED33BC51C5A497AD3A108D28E0FF5D6FF236AD56947696E6AF0362F0'),
    @('control panel', $panel, [Int64]475136, '24FE23AA96115A08A548946B467C93F6DDFDE7AE2B3E55845CF6BC6751EBFD41'),
    @('backend panel launcher', $launcher, [Int64]28672, 'E390A10A23A0D479C6A70BFE035650B0770BAC8B737FDEF0F950FE625F927EB6')
)

foreach ($identity in $acceptedRuntimeIdentities) {
    $label = [string]$identity[0]
    $actual = $identity[1]
    $expectedBytes = [Int64]$identity[2]
    $expectedSha256 = [string]$identity[3]

    if ($actual.Bytes -ne $expectedBytes -or
        -not [string]::Equals(
            $actual.Sha256,
            $expectedSha256,
            [System.StringComparison]::OrdinalIgnoreCase)) {
        throw ("Fresh v0.39 runtime rebuild did not reproduce the accepted {0} identity. " +
            "Packaging is stopped before staging. Review the printed fresh bytes/SHA256 " +
            "before authorizing a new public release binary." -f $label)
    }
}

'INLINEEQ_ACCEPTED_RUNTIME_REPRODUCED=PASS'

Write-Step 'Staging accepted runtime payload as public InlineEQ ASIO v1.0.0'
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
