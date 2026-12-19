<#
.SYNOPSIS
    Builds the InlineEQ Windows Audio APO research phase and runs its
    deterministic offline contract probe.

.DESCRIPTION
    This is the phase-local build. It does NOT register the APO, does NOT
    touch endpoint FX state and does NOT restart the audio service.

    Root release-build integration is deliberately deferred. The root
    build.ps1 still produces the v1.0.3 ASIO payload unchanged; the APO is
    added to the shipping installer in a later step, once Step B has
    proven that the Windows audio engine loads it at all.

    Requires:
      - Windows x64
      - Windows PowerShell 5.1 or later
      - CMake and the Visual Studio 2022 MSVC x64 toolchain
      - a Windows SDK um directory containing audioenginebaseapo.h,
        baseaudioprocessingobject.h and audiomediatype.h

    The Windows SDK includes audiobaseprocessingobject.lib. No WDK is required.
    Use -Isolated for the C0 build separate from the Step B helper's source DLL.

.EXAMPLE
    .\build.ps1
#>

[CmdletBinding()]
param(
    [string]$WindowsSdkUmDir = '',
    [switch]$Isolated
)

Set-StrictMode -Version 2.0
$ErrorActionPreference = 'Stop'

$phaseRoot = $PSScriptRoot
$repoRoot = Split-Path -Parent (Split-Path -Parent $phaseRoot)
$buildDir = Join-Path $phaseRoot 'build-windows-apo-x64'
if ($Isolated) { $buildDir = Join-Path $phaseRoot 'build-c0-offline-x64' }

if ($env:OS -ne 'Windows_NT' -or -not [Environment]::Is64BitOperatingSystem) {
    throw 'The InlineEQ Windows APO phase requires 64-bit Windows.'
}

Write-Host ''
Write-Host '== InlineEQ Windows Audio APO phase build ==' -ForegroundColor Cyan

$cmake = Get-Command cmake.exe -ErrorAction SilentlyContinue
if (-not $cmake) { throw 'cmake.exe was not found on PATH.' }

# Resolve the Windows SDK um include directory when not supplied explicitly.
if ([string]::IsNullOrWhiteSpace($WindowsSdkUmDir)) {
    $kitsRoot = 'C:\Program Files (x86)\Windows Kits\10\Include'
    if (-not (Test-Path -LiteralPath $kitsRoot)) {
        throw "Windows SDK include directory not found: $kitsRoot"
    }

    $latest = @(Get-ChildItem -LiteralPath $kitsRoot -Directory |
        Sort-Object Name -Descending |
        Select-Object -First 1)

    if ($latest.Count -eq 0) { throw "No SDK version directories under $kitsRoot" }

    $WindowsSdkUmDir = Join-Path $latest[0].FullName 'um'
}

foreach ($required in @('audioenginebaseapo.h',
                        'baseaudioprocessingobject.h',
                        'audiomediatype.h')) {
    $p = Join-Path $WindowsSdkUmDir $required
    if (-not (Test-Path -LiteralPath $p)) {
        throw "Windows SDK um directory is missing $required : $WindowsSdkUmDir"
    }
}

Write-Host ('WINDOWS_SDK_UM=' + $WindowsSdkUmDir)
'WINDOWS_SDK_UM_GATE=PASS'

# Every PowerShell script in the phase must parse before anything is built.
$scriptGate = @(
    (Join-Path $phaseRoot 'build.ps1')
)

Write-Host ''
Write-Host 'Running the PowerShell parser gate...' -ForegroundColor Cyan
foreach ($script in $scriptGate) {
    if (-not (Test-Path -LiteralPath $script)) {
        throw "PowerShell parser gate is missing script: $script"
    }

    $tokens = $null
    $parseErrors = $null
    [void][System.Management.Automation.Language.Parser]::ParseFile(
        $script, [ref]$tokens, [ref]$parseErrors)

    foreach ($e in $parseErrors) {
        Write-Host ("POWERSHELL_PARSE_ERROR={0}:{1}:{2}" -f `
            $e.Extent.StartLineNumber, $e.Extent.StartColumnNumber, $e.Message) -ForegroundColor Red
    }

    if ($parseErrors.Count -ne 0) {
        throw "PowerShell parser gate failed: $script"
    }

    Write-Host ('POWERSHELL_PARSE_PASS=' + $script)
}
'POWERSHELL_SCRIPT_PARSER_GATE=PASS'

Write-Host ''
Write-Host 'Configuring...' -ForegroundColor Cyan
cmake -S $phaseRoot -B $buildDir -G 'Visual Studio 17 2022' -A x64 '-DINLINEEQ_APO_REGISTER=OFF' `
    ("-DWINSDK_UM=" + ($WindowsSdkUmDir -replace '\\', '/'))
if ($LASTEXITCODE -ne 0) { throw 'CMake configure failed.' }

Write-Host ''
Write-Host 'Building...' -ForegroundColor Cyan
cmake --build $buildDir --config Release
if ($LASTEXITCODE -ne 0) { throw 'CMake build failed.' }

$release = Join-Path $buildDir 'Release'

$dll = Join-Path $release 'InlineEqApoV040.dll'
$probe = Join-Path $release 'InlineEqNeutralApoProbe.exe'
$wasapi = Join-Path $release 'InlineEqWasapiProbe.exe'

foreach ($artifact in @($dll, $probe, $wasapi)) {
    if (-not (Test-Path -LiteralPath $artifact)) {
        throw "Expected build output is missing: $artifact"
    }
}

Write-Host ''
Write-Host 'Artifact identities...' -ForegroundColor Cyan
foreach ($artifact in @($dll, $probe, $wasapi)) {
    $item = Get-Item -LiteralPath $artifact
    $hash = (Get-FileHash -LiteralPath $artifact -Algorithm SHA256).Hash
    Write-Host ('  ' + $item.Name)
    Write-Host ('    bytes  ' + $item.Length)
    Write-Host ('    sha256 ' + $hash)
}

Write-Host ''
Write-Host 'Running the deterministic offline contract probe...' -ForegroundColor Cyan
$probeOutput = & $probe 2>&1
$probeExit = $LASTEXITCODE
$probeOutput | ForEach-Object { Write-Host ('  ' + $_) }

if ($probeExit -ne 0) {
    throw "Neutral APO contract probe failed with exit code $probeExit"
}

Write-Host ''
& $wasapi --self-test
if ($LASTEXITCODE -ne 0) { throw 'WASAPI offline contract probe failed.' }
Write-Host 'InlineEQ Windows APO phase build completed.' -ForegroundColor Green
Write-Host 'The APO was NOT registered and no endpoint state was changed.' -ForegroundColor Green
Write-Host 'ROOT_BUILD_INTEGRATION=DEFERRED' -ForegroundColor Yellow