param(
    [Parameter(Mandatory=$true)]
    [string]$AsioSdkDir,

    [switch]$DeepCallbackDiagnostics
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
$repoRoot = Split-Path -Parent (Split-Path -Parent $root)
$build = Join-Path $root 'build-release-universal-x64'

$scriptGate = @(
    (Join-Path $root 'register-proxy.ps1'),
    (Join-Path $root 'unregister-proxy.ps1'),
    (Join-Path $root 'rollback-to-v0.12.ps1'),
    (Join-Path $root 'preflight.ps1'),
    (Join-Path $root 'configure-backend.ps1'),
    (Join-Path (Split-Path -Parent (Split-Path -Parent $root)) 'tools\Capture-Phase3ListenState.ps1'),
    (Join-Path (Split-Path -Parent (Split-Path -Parent $root)) 'tools\Measure-Phase3ListenRate.ps1'),
    (Join-Path (Split-Path -Parent (Split-Path -Parent $root)) 'tools\Measure-V102PreviewLatency.ps1'),
    (Join-Path (Split-Path -Parent (Split-Path -Parent $root)) 'tools\Measure-V102CallbackAttribution.ps1'),
    (Join-Path (Split-Path -Parent (Split-Path -Parent $root)) 'tools\Switch-InlineEqV102AttributionCandidate.ps1'),
    (Join-Path (Split-Path -Parent (Split-Path -Parent $root)) 'tools\Audit-InlineEqRegistration.ps1'),
    (Join-Path (Split-Path -Parent (Split-Path -Parent $root)) 'tools\Validate-InlineEqV035StreamConfig.ps1'),
    (Join-Path (Split-Path -Parent (Split-Path -Parent $root)) 'tools\Run-InlineEqV035RateSweep.ps1'),
    (Join-Path (Split-Path -Parent (Split-Path -Parent $root)) 'tools\Validate-InlineEqV035PromotionReady.ps1'),
    (Join-Path (Split-Path -Parent (Split-Path -Parent $root)) 'tools\Switch-InlineEqV036Candidate.ps1'),
    (Join-Path (Split-Path -Parent (Split-Path -Parent $root)) 'tools\Validate-InlineEqV036StreamConfig.ps1'),
    (Join-Path (Split-Path -Parent (Split-Path -Parent $root)) 'tools\Validate-InlineEqV036Shutdown.ps1'),
    (Join-Path (Split-Path -Parent (Split-Path -Parent $root)) 'tools\Switch-InlineEqV037Candidate.ps1'),
    (Join-Path (Split-Path -Parent (Split-Path -Parent $root)) 'tools\Validate-InlineEqV037StreamConfig.ps1'),
    (Join-Path (Split-Path -Parent (Split-Path -Parent $root)) 'tools\Validate-InlineEqV037Shutdown.ps1')
)

Write-Host ''
Write-Host 'Running PowerShell 5.1 parser gate...' -ForegroundColor Cyan

foreach ($scriptPath in $scriptGate) {
    if (-not (Test-Path -LiteralPath $scriptPath)) {
        throw "PowerShell parser gate is missing script: $scriptPath"
    }

    $tokens = $null
    $parseErrors = $null

    [void][System.Management.Automation.Language.Parser]::ParseFile(
        $scriptPath,
        [ref]$tokens,
        [ref]$parseErrors)

    if ($parseErrors.Count -ne 0) {
        $parseErrors | ForEach-Object {
            Write-Host (
                "POWERSHELL_PARSE_ERROR={0}:{1}:{2}" -f
                    $_.Extent.StartLineNumber,
                    $_.Extent.StartColumnNumber,
                    $_.Message
            ) -ForegroundColor Red
        }

        throw "PowerShell parser gate failed: $scriptPath"
    }

    Write-Host ("POWERSHELL_PARSE_PASS=" + $scriptPath)
}

Write-Host 'POWERSHELL_SCRIPT_PARSER_GATE=PASS' -ForegroundColor Green

foreach ($name in @('asio.h','asiosys.h')) {
    $p = Join-Path $AsioSdkDir ("common\" + $name)
    if (-not (Test-Path -LiteralPath $p)) {
        throw "ASIO SDK subset is missing: $p"
    }
}

$brandingIcon =
    Join-Path $repoRoot 'resources\InlineEQ.ico'

if (-not (Test-Path -LiteralPath $brandingIcon -PathType Leaf)) {
    throw "Release branding icon is missing: $brandingIcon"
}

$brandingIconFile =
    Get-Item -LiteralPath $brandingIcon

$expectedBrandingIconBytes = 113737
$expectedBrandingIconSha256 =
    '5F0BE466D25ABB56656CCC2277271FFF28D311B4C96F9966965A08D332A5B5CD'

$brandingIconSha256 =
    (Get-FileHash -LiteralPath $brandingIconFile.FullName -Algorithm SHA256).Hash

if ($brandingIconFile.Length -ne $expectedBrandingIconBytes) {
    throw "Release branding icon byte count mismatch. Expected $expectedBrandingIconBytes, got $($brandingIconFile.Length)."
}

if (-not [string]::Equals(
        $brandingIconSha256,
        $expectedBrandingIconSha256,
        [System.StringComparison]::OrdinalIgnoreCase)) {
    throw "Release branding icon SHA256 mismatch. Expected $expectedBrandingIconSha256, got $brandingIconSha256."
}

Write-Host ("BRANDING_ICON_PATH=" + $brandingIconFile.FullName)
Write-Host ("BRANDING_ICON_BYTES=" + $brandingIconFile.Length)
Write-Host ("BRANDING_ICON_SHA256=" + $brandingIconSha256)
Write-Host 'BRANDING_ICON_IDENTITY=PASS' -ForegroundColor Green
Write-Host 'BRANDING_ICON_SOURCE=PASS' -ForegroundColor Green

$backendMutexName = 'Local\InlineEQBackendInstanceOwner_v1'
$backendMutex = $null
$backendMutexAcquired = $false

try {
    try {
        $backendMutex = [System.Threading.Mutex]::OpenExisting($backendMutexName)
    }
    catch [System.Threading.WaitHandleCannotBeOpenedException] {
        $backendMutex = $null
    }

    if ($null -ne $backendMutex) {
        try {
            $backendMutexAcquired = $backendMutex.WaitOne(0, $false)
        }
        catch [System.Threading.AbandonedMutexException] {
            $backendMutexAcquired = $true
        }

        if (-not $backendMutexAcquired) {
            throw 'InlineEQ backend ownership is active. Close Potato/DAW/ASIO hosts before the v1.0.3 build. Close every ASIO host before building.'
        }
    }
}
finally {
    if ($null -ne $backendMutex) {
        if ($backendMutexAcquired) {
            try { $backendMutex.ReleaseMutex() } catch {}
        }

        $backendMutex.Dispose()
    }
}

Write-Host 'V103_BUILD_BACKEND_IDLE=PASS' -ForegroundColor Green

$targetDllPath = [System.IO.Path]::GetFullPath(
    (Join-Path $build 'Release\InlineEqAsioProxyV103.dll'))

$canonicalClsid = '{2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}'
$lm = [Microsoft.Win32.RegistryKey]::OpenBaseKey(
    [Microsoft.Win32.RegistryHive]::LocalMachine,
    [Microsoft.Win32.RegistryView]::Registry64)

try {
    $inproc = $lm.OpenSubKey(
        "SOFTWARE\Classes\CLSID\$canonicalClsid\InprocServer32",
        $false)

    if ($null -ne $inproc) {
        try {
            $registeredDll =
                [string]$inproc.GetValue('', '')

            if ($registeredDll) {
                $registeredFull =
                    [System.IO.Path]::GetFullPath(
                        $registeredDll)

                if ([string]::Equals(
                        $registeredFull,
                        $targetDllPath,
                        [System.StringComparison]::OrdinalIgnoreCase)) {
                    throw 'Refusing to rebuild the v1.0.3 successor path while it is registered. Do not rebuild a registered successor path.'
                }
            }
        }
        finally {
            $inproc.Dispose()
        }
    }
}
finally {
    $lm.Dispose()
}

Write-Host 'V103_BUILD_CANONICAL_PATH_ISOLATION=PASS' -ForegroundColor Green

if (Test-Path -LiteralPath $build) {
    Remove-Item -LiteralPath $build -Recurse -Force
}

$deepCallbackDiagnosticsValue =
    if ($DeepCallbackDiagnostics) {
        'ON'
    }
    else {
        'OFF'
    }

Write-Host (
    'INLINEEQ_DEEP_CALLBACK_DIAGNOSTICS=' +
    $deepCallbackDiagnosticsValue)

& cmake -S $root -B $build `
    -G "Visual Studio 17 2022" `
    -A x64 `
    "-DASIO_SDK_DIR=$AsioSdkDir" `
    "-DINLINEEQ_DEEP_CALLBACK_DIAGNOSTICS=$deepCallbackDiagnosticsValue"
if ($LASTEXITCODE -ne 0) { throw "CMake configure failed with exit code $LASTEXITCODE" }

& cmake --build $build --config Release --parallel
if ($LASTEXITCODE -ne 0) { throw "CMake build failed with exit code $LASTEXITCODE" }

$release = Join-Path $build 'Release'
$dll = Join-Path $release 'InlineEqAsioProxyV103.dll'
$control = Join-Path $release 'YamahaInlineEQControl.exe'
$probe = Join-Path $release 'InlineEqPresetProbe.exe'
$persistenceProbe = Join-Path $release 'InlineEqPresetPersistenceProbe.exe'
$eqapoProbe = Join-Path $release 'InlineEqEqApoProbe.exe'
$outputPairProbe = Join-Path $release 'InlineEqOutputPairProbe.exe'
$headroomProbe = Join-Path $release 'InlineEqHeadroomProbe.exe'
$livePresetControl = Join-Path $release 'InlineEqPresetControl.exe'
$livePresetProbe = Join-Path $release 'InlineEqLivePresetProbe.exe'
$bypassStateProbe = Join-Path $release 'InlineEqBypassStateProbe.exe'
$bypassClientProbe = Join-Path $release 'InlineEqBypassClientProbe.exe'
$runtimeStatus = Join-Path $release 'InlineEqRuntimeStatus.exe'
$runtimeStatusProbe = Join-Path $release 'InlineEqRuntimeStatusProbe.exe'
$controlServicesProbe = Join-Path $release 'InlineEqControlServicesProbe.exe'
$controlServicesLib = Join-Path $release 'InlineEqControlServices.lib'
$livePresetClientLib = Join-Path $release 'InlineEqLivePresetClient.lib'
$previewClientLib = Join-Path $release 'InlineEqPreviewClient.lib'
$bypassClientLib = Join-Path $release 'InlineEqBypassClient.lib'
$runtimeStatusClientLib = Join-Path $release 'InlineEqRuntimeStatusClient.lib'
$controlPanelModelLib = Join-Path $release 'InlineEqControlPanelModel.lib'
$presetEditorModelLib = Join-Path $release 'InlineEqPresetEditorModel.lib'
$controlPanel = Join-Path $release 'InlineEqControlPanel.exe'
$backendPanelLauncher = Join-Path $release 'InlineEqBackendPanelLauncher.exe'
$backendPanelClientLib = Join-Path $release 'InlineEqBackendPanelClient.lib'
$backendPanelControlProbe = Join-Path $release 'InlineEqBackendPanelControlProbe.exe'
$backendPanelLifetimeProbe = Join-Path $release 'InlineEqBackendPanelLifetimeProbe.exe'
$backendPanelLifetimeLib = Join-Path $release 'InlineEqBackendPanelLifetime.lib'
$backendInstanceGuardProbe = Join-Path $release 'InlineEqBackendInstanceGuardProbe.exe'
$backendInstanceGuardLib = Join-Path $release 'InlineEqBackendInstanceGuard.lib'
$controlPanelStateProbe = Join-Path $release 'InlineEqControlPanelStateProbe.exe'
$previewLatencyProbe = Join-Path $release 'InlineEqPreviewLatencyProbe.exe'
$timingObserverProbe = Join-Path $release 'InlineEqTimingObserverProbe.exe'
$presetEditorModelProbe = Join-Path $release 'InlineEqPresetEditorModelProbe.exe'
$asioCallbackContractProbe = Join-Path $release 'InlineEqAsioCallbackContractProbe.exe'
$callbackBridgeModelProbe = Join-Path $release 'InlineEqCallbackCompletionBridgeProbe.exe'
$callbackCompletionStateProbe = Join-Path $release 'InlineEqCallbackCompletionStateProbe.exe'
$sampleRateReconfigurationProbe = Join-Path $release 'InlineEqSampleRateReconfigurationProbe.exe'
$bufferSizeContractProbe = Join-Path $release 'InlineEqBufferSizeContractProbe.exe'
$sampleRateCapabilityProbe = Join-Path $release 'InlineEqSampleRateCapabilityProbe.exe'
$sampleFormatProbe = Join-Path $release 'InlineEqSampleFormatProbe.exe'
$pcmFidelityProbe = Join-Path $release 'InlineEqPcmFidelityProbe.exe'
$filterFidelityProbe = Join-Path $release 'InlineEqFilterFidelityProbe.exe'
$previewControlProbe = Join-Path $release 'InlineEqPreviewControlProbe.exe'
$previewStatus = Join-Path $release 'InlineEqPreviewStatus.exe'
$preset = Join-Path $release 'presets\DT770-Oratory1990.json'
$neutralPreset = Join-Path $release 'presets\InlineEQ-Neutral.json'
$sourceOratoryPreset = Join-Path $release 'presets\DT770-Oratory1990-Source-2025-07-30.json'
$livePreset = Join-Path $release 'presets\DT770-PreampMinus6.json'

foreach ($path in @($dll,$control,$probe,$persistenceProbe,$eqapoProbe,$outputPairProbe,$headroomProbe,$livePresetControl,$livePresetProbe,$bypassStateProbe,$bypassClientProbe,$runtimeStatus,$runtimeStatusProbe,$controlServicesProbe,$controlServicesLib,$livePresetClientLib,$previewClientLib,$bypassClientLib,$runtimeStatusClientLib,$controlPanelModelLib,$presetEditorModelLib,$backendInstanceGuardLib,$backendPanelLifetimeLib,$backendPanelClientLib,$controlPanel,$backendPanelLauncher,$backendPanelControlProbe,$backendPanelLifetimeProbe,$backendInstanceGuardProbe,$controlPanelStateProbe,$previewLatencyProbe,$timingObserverProbe,$presetEditorModelProbe,$asioCallbackContractProbe,$previewControlProbe,$previewStatus,$callbackBridgeModelProbe,$callbackCompletionStateProbe,$sampleRateReconfigurationProbe,$bufferSizeContractProbe,$sampleRateCapabilityProbe,$sampleFormatProbe,$pcmFidelityProbe,$filterFidelityProbe,$preset,$neutralPreset,$sourceOratoryPreset,$livePreset)) {
    if (-not (Test-Path -LiteralPath $path)) {
        throw "Expected build artifact is missing: $path"
    }
}

function Assert-ReleaseBinaryVersion {
    param(
        [Parameter(Mandatory=$true)][string]$Path,
        [Parameter(Mandatory=$true)][string]$Label
    )

    $info = [System.Diagnostics.FileVersionInfo]::GetVersionInfo($Path)
    if ($info.FileMajorPart -ne 1 -or
        $info.FileMinorPart -ne 0 -or
        $info.FileBuildPart -ne 3 -or
        $info.FilePrivatePart -ne 0 -or
        $info.ProductMajorPart -ne 1 -or
        $info.ProductMinorPart -ne 0 -or
        $info.ProductBuildPart -ne 3 -or
        $info.ProductPrivatePart -ne 0) {
        throw "$Label does not carry Windows file/product version 1.0.3.0: $Path"
    }

    Write-Host ("V103_BINARY_VERSION={0}:file={1}:product={2}" -f $Label, $info.FileVersion, $info.ProductVersion)
}

Assert-ReleaseBinaryVersion -Path $dll -Label 'proxy'
Assert-ReleaseBinaryVersion -Path $controlPanel -Label 'control-panel'
Assert-ReleaseBinaryVersion -Path $backendPanelLauncher -Label 'backend-panel-launcher'
Write-Host 'V103_BINARY_VERSION_GATE=PASS' -ForegroundColor Green

Write-Host ''
Write-Host 'Running external preset semantic gate...' -ForegroundColor Cyan
& $probe $preset --reference
if ($LASTEXITCODE -ne 0) {
    throw "Preset semantic gate failed with exit code $LASTEXITCODE"
}

$repoRoot = [System.IO.Path]::GetFullPath((Join-Path $root '..\..'))
$schemaTests = Join-Path $repoRoot 'tests\preset-schema-v1'
$validGeneric = Join-Path $schemaTests 'valid-generic.json'

Write-Host ''
Write-Host 'Running schema-v1 generic-valid gate...' -ForegroundColor Cyan
& $probe $validGeneric
if ($LASTEXITCODE -ne 0) {
    throw "Schema-v1 generic-valid gate failed with exit code $LASTEXITCODE"
}

function Assert-PresetRejected {
    param(
        [Parameter(Mandatory=$true)]
        [string]$Path,
        [Parameter(Mandatory=$true)]
        [string]$Name
    )

    $stdout = [System.IO.Path]::GetTempFileName()
    $stderr = [System.IO.Path]::GetTempFileName()
    try {
        $p = Start-Process -FilePath $probe -ArgumentList @(('"'+$Path+'"')) -Wait -PassThru -NoNewWindow -RedirectStandardOutput $stdout -RedirectStandardError $stderr

        if ($p.ExitCode -ne 3) {
            $diagnostic = (Get-Content -LiteralPath $stderr -Raw -ErrorAction SilentlyContinue)
            throw "Schema-v1 negative gate expected validation exit 3 for $Name; got $($p.ExitCode). $diagnostic"
        }
    }
    finally {
        Remove-Item -LiteralPath $stdout,$stderr -Force -ErrorAction SilentlyContinue
    }
}

foreach ($invalidName in @(
    'invalid-schema-2.json',
    'invalid-extra-key.json',
    'invalid-duplicate-channels.json',
    'invalid-fractional-channel.json'
)) {
    Assert-PresetRejected -Path (Join-Path $schemaTests $invalidName) -Name $invalidName
}

Write-Host ''
Write-Host 'Running universal neutral-preset schema gate...' -ForegroundColor Cyan
& $probe $neutralPreset
if ($LASTEXITCODE -ne 0) {
    throw "Neutral preset schema gate failed with exit code $LASTEXITCODE"
}
Write-Host 'UNIVERSAL_ZERO_FILTER_PRESET=PASS' -ForegroundColor Green

& $probe $sourceOratoryPreset
if ($LASTEXITCODE -ne 0) {
    throw "Source-faithful Oratory preset validation failed with exit code $LASTEXITCODE"
}

$sourceOratoryJson =
    Get-Content -LiteralPath $sourceOratoryPreset -Raw |
    ConvertFrom-Json

if ([double]$sourceOratoryJson.preampDb -ne -3.3 -or
    @($sourceOratoryJson.filters).Count -ne 10) {
    throw 'Source-faithful Oratory preset semantic gate failed.'
}
Write-Host 'ORATORY_SOURCE_PRESET=PASS' -ForegroundColor Green

Write-Host ''
Write-Host 'Running current-preset persistence self-test...' -ForegroundColor Cyan
& $persistenceProbe
if ($LASTEXITCODE -ne 0) {
    throw "Current-preset persistence self-test failed with exit code $LASTEXITCODE"
}

Write-Host 'SCHEMA_V1_TESTS=PASS' -ForegroundColor Green

$eqapoReference = Join-Path $repoRoot 'tests\eqapo-text-v1\DT770-Oratory1990.txt'

Write-Host ''
Write-Host 'Running Equalizer APO text self-test...' -ForegroundColor Cyan
& $eqapoProbe --self-test
if ($LASTEXITCODE -ne 0) {
    throw "Equalizer APO text self-test failed with exit code $LASTEXITCODE"
}

Write-Host ''
Write-Host 'Running Equalizer APO DT770 reference/round-trip gate...' -ForegroundColor Cyan
& $eqapoProbe $eqapoReference --reference
if ($LASTEXITCODE -ne 0) {
    throw "Equalizer APO reference gate failed with exit code $LASTEXITCODE"
}

Write-Host ''
Write-Host 'Running output-pair routing self-test...' -ForegroundColor Cyan
& $outputPairProbe
if ($LASTEXITCODE -ne 0) {
    throw "Output-pair routing self-test failed with exit code $LASTEXITCODE"
}

Write-Host ''
Write-Host 'Running headroom analysis self-test...' -ForegroundColor Cyan
& $headroomProbe --self-test
if ($LASTEXITCODE -ne 0) {
    throw "Headroom analysis self-test failed with exit code $LASTEXITCODE"
}

Write-Host ''
Write-Host 'Running DT770 headroom reference gate...' -ForegroundColor Cyan
& $headroomProbe $preset --reference
if ($LASTEXITCODE -ne 0) {
    throw "DT770 headroom reference gate failed with exit code $LASTEXITCODE"
}

Write-Host ''
Write-Host 'Running live-preset capability self-test...' -ForegroundColor Cyan
& $livePresetProbe
if ($LASTEXITCODE -ne 0) {
    throw "Live-preset capability self-test failed with exit code $LASTEXITCODE"
}

Write-Host ''
Write-Host 'Running live-preset fixture schema gate...' -ForegroundColor Cyan
& $probe $livePreset
if ($LASTEXITCODE -ne 0) {
    throw "Live-preset fixture schema gate failed with exit code $LASTEXITCODE"
}
Write-Host 'LIVE_PRESET_FIXTURE=PASS' -ForegroundColor Green

Write-Host ''
Write-Host 'Running deterministic bypass state self-test...' -ForegroundColor Cyan
& $bypassStateProbe
if ($LASTEXITCODE -ne 0) {
    throw "Bypass state self-test failed with exit code $LASTEXITCODE"
}

Write-Host ''
Write-Host 'Testing reusable bypass client...'
& $bypassClientProbe
if ($LASTEXITCODE -ne 0) {
    throw "Bypass client self-test failed with exit code $LASTEXITCODE"
}

Write-Host ''
Write-Host 'Running runtime-status math self-test...' -ForegroundColor Cyan
& $runtimeStatusProbe
if ($LASTEXITCODE -ne 0) {
    throw "Runtime-status math self-test failed with exit code $LASTEXITCODE"
}

Write-Host ''
Write-Host 'Running reusable control-services self-test...' -ForegroundColor Cyan
& $controlServicesProbe
if ($LASTEXITCODE -ne 0) {
    throw "Control-services self-test failed with exit code $LASTEXITCODE"
}

Write-Host ''
Write-Host 'Running live backend-panel control self-test...' -ForegroundColor Cyan
& $backendPanelControlProbe
if ($LASTEXITCODE -ne 0) {
    throw "Live backend-panel control self-test failed with exit code $LASTEXITCODE"
}

Write-Host ''
Write-Host 'Running backend-panel lifetime self-test...' -ForegroundColor Cyan
& $backendPanelLifetimeProbe
if ($LASTEXITCODE -ne 0) {
    throw "Backend-panel lifetime self-test failed with exit code $LASTEXITCODE"
}

Write-Host ''
Write-Host 'Running backend-instance ownership guard self-test...' -ForegroundColor Cyan
& $backendInstanceGuardProbe
if ($LASTEXITCODE -ne 0) {
    throw "Backend-instance ownership guard self-test failed with exit code $LASTEXITCODE"
}

Write-Host ''
Write-Host 'Running control-panel state self-test...' -ForegroundColor Cyan
& $controlPanelStateProbe
if ($LASTEXITCODE -ne 0) {
    throw "Control-panel state self-test failed with exit code $LASTEXITCODE"
}

Write-Host ''
Write-Host 'Running preview-latency policy self-test...' -ForegroundColor Cyan
& $previewLatencyProbe
if ($LASTEXITCODE -ne 0) {
    throw "Preview-latency policy self-test failed with exit code $LASTEXITCODE"
}

Write-Host ''
Write-Host 'Running QPC timing observer-cost probe...' -ForegroundColor Cyan
& $timingObserverProbe
if ($LASTEXITCODE -ne 0) {
    throw "QPC timing observer-cost probe failed with exit code $LASTEXITCODE"
}

Write-Host ''
Write-Host 'Running preset-editor model self-test...' -ForegroundColor Cyan
& $presetEditorModelProbe
if ($LASTEXITCODE -ne 0) {
    throw "Preset-editor model self-test failed with exit code $LASTEXITCODE"
}

Write-Host ''
Write-Host 'Running ASIO callback-contract self-test...' -ForegroundColor Cyan
& $asioCallbackContractProbe
if ($LASTEXITCODE -ne 0) {
    throw "ASIO callback-contract self-test failed with exit code $LASTEXITCODE"
}

Write-Host ''
Write-Host 'Running callback-completion bridge model...' -ForegroundColor Cyan
& $callbackBridgeModelProbe
if ($LASTEXITCODE -ne 0) {
    throw "Callback-completion bridge model failed with exit code $LASTEXITCODE"
}

Write-Host ''
Write-Host 'Running concrete callback-completion state tests...' -ForegroundColor Cyan
& $callbackCompletionStateProbe
if ($LASTEXITCODE -ne 0) {
    throw "Callback-completion state tests failed with exit code $LASTEXITCODE"
}

Write-Host ''
Write-Host 'Running sample-rate reconfiguration model...' -ForegroundColor Cyan
& $sampleRateReconfigurationProbe
if ($LASTEXITCODE -ne 0) {
    throw "Sample-rate reconfiguration model failed with exit code $LASTEXITCODE"
}
Write-Host ''
Write-Host 'Running buffer-size/stream-configuration contract tests...' -ForegroundColor Cyan
& $bufferSizeContractProbe
if ($LASTEXITCODE -ne 0) {
    throw "Buffer-size contract tests failed with exit code $LASTEXITCODE"
}
Write-Host 'SAMPLE_RATE_CAPABILITY_PROBE_BUILT=PASS' -ForegroundColor Green
Write-Host 'BUFFER_SIZE_CAPABILITY_PROBE_BUILT=PASS' -ForegroundColor Green

Write-Host ''
Write-Host 'Running ASIO PCM sample-format adapter tests...' -ForegroundColor Cyan
& $sampleFormatProbe
if ($LASTEXITCODE -ne 0) {
    throw "Sample-format adapter tests failed with exit code $LASTEXITCODE"
}
Write-Host 'SAMPLE_FORMAT_ADAPTER_TESTS=PASS' -ForegroundColor Green

Write-Host ''
Write-Host 'Running full ASIO PCM fidelity regression...' -ForegroundColor Cyan
& $pcmFidelityProbe
if ($LASTEXITCODE -ne 0) {
    throw "Full PCM fidelity regression failed with exit code $LASTEXITCODE"
}
Write-Host 'PCM_FIDELITY_REGRESSION=PASS' -ForegroundColor Green

Write-Host ''
Write-Host 'Running Equalizer APO filter-fidelity compatibility/cramping tests...' -ForegroundColor Cyan
& $filterFidelityProbe
if ($LASTEXITCODE -ne 0) {
    throw "Filter-fidelity compatibility tests failed with exit code $LASTEXITCODE"
}
Write-Host 'FILTER_FIDELITY_PROBE_TESTS=PASS' -ForegroundColor Green

Write-Host ''
Write-Host 'Running preview commit/restore self-test...' -ForegroundColor Cyan
& $previewControlProbe
if ($LASTEXITCODE -ne 0) {
    throw "Preview control self-test failed with exit code $LASTEXITCODE"
}

$proxySource = Join-Path $PSScriptRoot 'src\YamahaA1InlineEQProxy.cpp'
$proxySourceText = Get-Content -LiteralPath $proxySource -Raw

if (-not $proxySourceText.Contains('constexpr wchar_t kAsioRegistryName[] = L"InlineEQ ASIO";')) {
    throw 'Canonical ASIO registry name is not pinned in the proxy source.'
}

if (-not $proxySourceText.Contains('constexpr wchar_t kLegacyAsioRegistryName[] = L"InlineEQ ASIO Phase1";')) {
    throw 'Legacy ASIO migration identity is not pinned in the proxy source.'
}

if (-not $proxySourceText.Contains('constexpr wchar_t kDescription[] = L"InlineEQ ASIO";')) {
    throw 'Canonical ASIO description is not pinned in the proxy source.'
}

if (-not $proxySourceText.Contains('std::strcpy(name, "InlineEQ ASIO");')) {
    throw 'Canonical ASIO driver name is not pinned in getDriverName().'
}

$registerStart = $proxySourceText.IndexOf('extern "C" HRESULT __stdcall DllRegisterServer()')
$unregisterStart = $proxySourceText.IndexOf('extern "C" HRESULT __stdcall DllUnregisterServer()')

if ($registerStart -lt 0 -or $unregisterStart -le $registerStart) {
    throw 'v1.0.3 successor registration exports are missing from source.'
}

$registerBlock = $proxySourceText.Substring(
    $registerStart,
    $unregisterStart - $registerStart)

$unregisterTail = $proxySourceText.Substring($unregisterStart)
$nextFunction = $unregisterTail.IndexOf('YamahaA1InlineEQProxy::YamahaA1InlineEQProxy()')
if ($nextFunction -lt 0) {
    throw 'v1.0.3 successor unregister source boundary is missing.'
}
$unregisterBlock = $unregisterTail.Substring(0,$nextFunction)

if (-not $registerBlock.Contains('return E_ACCESSDENIED;') -or
    -not $unregisterBlock.Contains('return E_ACCESSDENIED;')) {
    throw 'v1.0.3 successor registration-disable source gate failed.'
}

foreach ($forbiddenBridgeSymbol in @('insideHostCallback_','pendingOutputReady_')) {
    if ($proxySourceText.Contains($forbiddenBridgeSymbol)) {
        throw "Legacy callback bridge symbol remains in v1.0.3 source: $forbiddenBridgeSymbol"
    }
}

Write-Host 'SUCCESSOR_LEGACY_BOOLEAN_BRIDGE_ABSENT=PASS' -ForegroundColor Green

if ($proxySourceText.Contains('InlineEQ validated runtime requires exactly 96 kHz') -or
    $proxySourceText.Contains('normalizeTargetSampleRate') -or
    $proxySourceText.Contains('isTargetSampleRate') -or
    $proxySourceText.Contains('unsupported-target-rate')) {
    throw 'v1.0.3 runtime still contains a fixed sample-rate whitelist.'
}
if (-not $proxySourceText.Contains('isUsableSampleRate') -or
    -not $proxySourceText.Contains('backend_->canSampleRate') -or
    -not $proxySourceText.Contains('backend_->setSampleRate')) {
    throw 'v1.0.3 backend-driven sample-rate capability gate is incomplete.'
}
Write-Host 'SAMPLE_RATE_RUNTIME_BACKEND_DRIVEN=PASS' -ForegroundColor Green

if (-not $proxySourceText.Contains('sampleRateGate_.observeSampleRateDidChange') -or
    -not $proxySourceText.Contains('callbackStaleRateBypassedBlocks_') -or
    -not $proxySourceText.Contains('processingTokenStillValid')) {
    throw 'v1.0.3 stale-rate fail-safe source gate failed.'
}
Write-Host 'SAMPLE_RATE_STALE_BANK_FAILSAFE_SOURCE=PASS' -ForegroundColor Green

if (-not $proxySourceText.Contains('callback publication telemetry') -or
    -not $proxySourceText.Contains('callbackEqChangedBlocks_') -or
    -not $proxySourceText.Contains('callbackReturnCommitNow_') -or
    -not $proxySourceText.Contains('callbackOutputReadyDeferredCommit_') -or
    -not $proxySourceText.Contains('callbackBackendPreCommitNonzeroBlocks_') -or
    -not $proxySourceText.Contains('callbackShadowPostActiveCommitNonzeroBlocks_')) {
    throw 'v1.0.3 callback publication diagnostic source gate failed.'
}
Write-Host 'CALLBACK_PUBLICATION_DIAGNOSTICS_SOURCE=PASS' -ForegroundColor Green

if ($proxySourceText -match 'bufferSize\s*(==|!=|<=|>=|<|>)\s*64') {
    throw 'v1.0.3 source contains a 64-frame runtime comparison; buffer length must remain runtime-variable.'
}
if (-not $proxySourceText.Contains('eqBufferSize_ = bufferSize;')) {
    throw 'v1.0.3 variable buffer-size preparation assignment is missing.'
}
Write-Host 'BUFFER_SIZE_RUNTIME_VARIABLE_SOURCE=PASS' -ForegroundColor Green

if ($proxySourceText.Contains('requires ASIOSTInt32LSB') -or
    $proxySourceText -match 'type\s*!=\s*ASIOSTInt32LSB' -or
    $proxySourceText -match 'sizeof\s*\(\s*std::int32_t\s*\)') {
    throw 'v1.0.3 runtime still contains an Int32LSB-only selected-output transport gate.'
}
if (-not $proxySourceText.Contains('InlineEqSampleFormat::describe') -or
    -not $proxySourceText.Contains('InlineEqSampleFormat::decode') -or
    -not $proxySourceText.Contains('InlineEqSampleFormat::encode') -or
    -not $proxySourceText.Contains('outputSampleFormat_.bytesPerSample') -or
    -not $proxySourceText.Contains('shadowBufferBytes_')) {
    throw 'v1.0.3 PCM sample-format runtime integration gate is incomplete.'
}
Write-Host 'SAMPLE_FORMAT_RUNTIME_PCM_ADAPTERS=PASS' -ForegroundColor Green

$commitStart = $proxySourceText.IndexOf('bool YamahaA1InlineEQProxy::commitOutputBuffer(')
$prepareStart = $proxySourceText.IndexOf('bool YamahaA1InlineEQProxy::prepareInitialOutputBuffer()', $commitStart)

if ($commitStart -lt 0 -or $prepareStart -le $commitStart) {
    throw 'PCM fidelity source gate cannot isolate commitOutputBuffer().'
}

$commitBlock = $proxySourceText.Substring(
    $commitStart,
    $prepareStart - $commitStart)

$bypassStart = $commitBlock.IndexOf('if (!bypass.processEq)')
$sampleRateStart = $commitBlock.IndexOf('if (!sampleRateGate_.beginProcessing(')
$bankStart = $commitBlock.IndexOf('unsigned bankIndex = 0;')

if ($bypassStart -lt 0 -or
    $sampleRateStart -le $bypassStart -or
    $bankStart -le $sampleRateStart) {
    throw 'PCM fidelity source gate cannot isolate raw-copy fail-safe blocks.'
}

$bypassBlock = $commitBlock.Substring(
    $bypassStart,
    $sampleRateStart - $bypassStart)

$staleRateBlock = $commitBlock.Substring(
    $sampleRateStart,
    $bankStart - $sampleRateStart)

foreach ($rawCopyBlock in @($bypassBlock,$staleRateBlock)) {
    if (-not $rawCopyBlock.Contains('std::memcpy(') -or
        -not $rawCopyBlock.Contains('destinationLeft') -or
        -not $rawCopyBlock.Contains('sourceLeft') -or
        -not $rawCopyBlock.Contains('destinationRight') -or
        -not $rawCopyBlock.Contains('sourceRight') -or
        -not $rawCopyBlock.Contains('shadowBufferBytes_') -or
        $rawCopyBlock.Contains('InlineEqSampleFormat::decode') -or
        $rawCopyBlock.Contains('InlineEqSampleFormat::encode')) {
        throw 'Bypass/stale-rate path is not a raw byte-copy path.'
    }
}

Write-Host 'PCM_RAW_COPY_BYPASS_FAILSAFE_SOURCE=PASS' -ForegroundColor Green

$realtimeInt32Header = Join-Path $PSScriptRoot 'src\RealtimeInt32Pcm.h'
$realtimeInt32Text = Get-Content -LiteralPath $realtimeInt32Header -Raw

if (-not $proxySourceText.Contains('nativeInt32LittleFastPath') -or
    -not $proxySourceText.Contains('InlineEqRealtimePcm::decodeInt32') -or
    -not $proxySourceText.Contains('InlineEqRealtimePcm::encodeInt32') -or
    -not $realtimeInt32Text.Contains('kInt32ToDouble') -or
    -not $realtimeInt32Text.Contains('std::isfinite(sample)')) {
    throw 'v1.0.3 verified Int32LSB realtime fast path is incomplete.'
}
Write-Host 'SAMPLE_FORMAT_ACCEPTED_INT32_FAST_PATH=PASS' -ForegroundColor Green
Write-Host 'PCM_FIDELITY_INT32_FAST_PATH_SHARED_CODEC=PASS' -ForegroundColor Green

$headroomSource = Join-Path $PSScriptRoot 'src\HeadroomAnalysis.cpp'
$headroomSourceText = Get-Content -LiteralPath $headroomSource -Raw
$filterDesignSource = Join-Path $PSScriptRoot 'src\FilterDesign.cpp'
$filterDesignSourceText = Get-Content -LiteralPath $filterDesignSource -Raw

if ($proxySourceText.Contains('makeBiquad(') -or
    $headroomSourceText.Contains('designBiquad(')) {
    throw 'v1.0.3 still contains a duplicated legacy coefficient designer.'
}

if (-not $proxySourceText.Contains('InlineEqFilterDesign::design') -or
    -not $proxySourceText.Contains('kFilterDesignMode') -or
    -not $proxySourceText.Contains('filterMode=%s') -or
    -not $headroomSourceText.Contains('InlineEqFilterDesign::design') -or
    -not $filterDesignSourceText.Contains('d8acbd795cc7792161653c4be437439c9a6c7562') -or
    -not $filterDesignSourceText.Contains('alpha =') -or
    -not $filterDesignSourceText.Contains('filter.q')) {
    throw 'v1.0.3 shared Equalizer APO compatibility-mode source gate is incomplete.'
}
Write-Host 'FILTER_FIDELITY_SHARED_DESIGN_SOURCE=PASS' -ForegroundColor Green

$controlPanelSource = Join-Path $PSScriptRoot 'src\InlineEqControlPanel.cpp'
$controlPanelSourceText = Get-Content -LiteralPath $controlPanelSource -Raw

$filterCapacityHeader = Join-Path $PSScriptRoot 'src\FilterCapacity.h'
$filterCapacityText = Get-Content -LiteralPath $filterCapacityHeader -Raw
$previewControlHeader = Join-Path $PSScriptRoot 'src\PreviewControl.h'
$previewControlText = Get-Content -LiteralPath $previewControlHeader -Raw
$presetPersistenceSource = Join-Path $PSScriptRoot 'src\PresetPersistence.cpp'
$presetPersistenceText = Get-Content -LiteralPath $presetPersistenceSource -Raw

if (-not $filterCapacityText.Contains('kMaxFilterCount = 64u')) {
    throw 'v1.0.3 universal filter capacity is not pinned to 64.'
}
Write-Host 'UNIVERSAL_FILTER_CAPACITY=64' -ForegroundColor Green

if ($proxySourceText.Contains('DT770-Oratory1990.json') -or
    $controlPanelSourceText.Contains('DT770-Oratory1990.json')) {
    throw 'v1.0.3 still hard-codes DT770 as startup preset.'
}
Write-Host 'UNIVERSAL_STARTUP_DT770_HARDCODE_ABSENT=PASS' -ForegroundColor Green

if (-not $proxySourceText.Contains('InlineEQ-Neutral.json') -or
    -not $proxySourceText.Contains('InlineEqPresetPersistence::loadCurrentPreset') -or
    -not $controlPanelSourceText.Contains('InlineEqPresetPersistence::saveCurrentPreset') -or
    -not $presetPersistenceText.Contains('CurrentPreset.json')) {
    throw 'v1.0.3 neutral fallback/current-preset persistence source contract is incomplete.'
}
Write-Host 'UNIVERSAL_NEUTRAL_FALLBACK=PASS' -ForegroundColor Green
Write-Host 'UNIVERSAL_COMMITTED_PRESET_PERSISTENCE=PASS' -ForegroundColor Green

if (-not $controlPanelSourceText.Contains('Runtime allocation can become visible before its live-preset') -or
    -not $controlPanelSourceText.Contains('const bool liveControlsNeedRetry =') -or
    -not $controlPanelSourceText.Contains('refreshLivePublicationCapability(*app);') -or
    -not $controlPanelSourceText.Contains('refreshPreviewStatus(*app);') -or
    -not $controlPanelSourceText.Contains('refreshBypassStatus(*app);') -or
    -not $controlPanelSourceText.Contains('if (runtimeChanged &&')) {
    throw 'v1.0.3 Control Panel runtime-capability retry source contract is incomplete.'
}
Write-Host 'CONTROL_PANEL_RUNTIME_CAPABILITY_RETRY_SOURCE=PASS' -ForegroundColor Green

$sectionLabelWidthUses =
    [regex]::Matches(
        $controlPanelSourceText,
        'sectionLabelWidth').Count

if (-not $controlPanelSourceText.Contains('constexpr int sectionLabelWidth = 120;') -or
    $sectionLabelWidthUses -lt 3) {
    throw 'Control Panel ASIO Device / EQ Preset section header widths are not balanced.'
}
Write-Host 'CONTROL_PANEL_SECTION_HEADER_BALANCE_SOURCE=PASS' -ForegroundColor Green

if (-not $controlPanelSourceText.Contains('CS_DBLCLKS') -or
    -not $controlPanelSourceText.Contains('case WM_LBUTTONDBLCLK:') -or
    -not $controlPanelSourceText.Contains('resetPlotFilterGain(') -or
    -not $controlPanelSourceText.Contains('presetModel.resetSelectedFilterGain(') -or
    -not $controlPanelSourceText.Contains('if (currentGain == previousGain)')) {
    throw 'Control Panel graph double-click gain-reset source contract is incomplete.'
}
Write-Host 'CONTROL_PANEL_GRAPH_DOUBLE_CLICK_GAIN_RESET_SOURCE=PASS' -ForegroundColor Green

if (-not $proxySourceText.Contains('bank.filterCount') -or
    -not $proxySourceText.Contains('prepared.filterCount') -or
    -not $proxySourceText.Contains('filterCount)') -or
    $proxySourceText.Contains('supports exactly 10 filters')) {
    throw 'v1.0.3 active filter-count realtime contract is incomplete.'
}
Write-Host 'UNIVERSAL_FILTER_STATE_SIGNATURE=PASS' -ForegroundColor Green

if (-not $controlPanelSourceText.Contains('kButtonAddBand') -or
    -not $controlPanelSourceText.Contains('kButtonRemoveBand') -or
    -not $controlPanelSourceText.Contains('presetModel.addFilter') -or
    -not $controlPanelSourceText.Contains('presetModel.removeSelectedFilter')) {
    throw 'v1.0.3 variable-band editor controls are incomplete.'
}
Write-Host 'UNIVERSAL_EDITOR_BAND_CONTROLS=PASS' -ForegroundColor Green

if (-not $previewControlText.Contains('kVersion = 2u') -or
    -not $previewControlText.Contains('kMaxFilterCount') -or
    -not $previewControlText.Contains('InlineEQPreviewControl_v2')) {
    throw 'v1.0.3 preview v2 source contract is incomplete.'
}
Write-Host 'UNIVERSAL_PREVIEW_PROTOCOL_V2=PASS' -ForegroundColor Green

$headroomHeader = Join-Path $PSScriptRoot 'src\HeadroomAnalysis.h'
$headroomHeaderText = Get-Content -LiteralPath $headroomHeader -Raw
$controlPanelSource = Join-Path $PSScriptRoot 'src\InlineEqControlPanel.cpp'
$controlPanelSourceText = Get-Content -LiteralPath $controlPanelSource -Raw

if (-not $headroomHeaderText.Contains('SteadyStateDigitalMagnitudeResponse') -or
    -not $headroomHeaderText.Contains('kProvidesTruePeakGuarantee = false') -or
    -not $headroomHeaderText.Contains('kProvidesIntersamplePeakGuarantee = false') -or
    -not $headroomHeaderText.Contains('kRecommendedSafetyMarginDb = 0.3') -or
    -not $headroomHeaderText.Contains('kRecommendedPreampStepDb = 0.1')) {
    throw 'v1.0.3 headroom claim scope source contract is incomplete.'
}
Write-Host 'HEADROOM_CLAIM_SOURCE_CONTRACT=PASS' -ForegroundColor Green

if (-not $controlPanelSourceText.Contains('Modeled DSP headroom:') -or
    $controlPanelSourceText.Contains('   Headroom: ')) {
    throw 'v1.0.3 user-visible headroom wording does not match the modeled-DSP claim.'
}
Write-Host 'HEADROOM_CLAIM_UI_LABEL=PASS' -ForegroundColor Green
Write-Host 'HEADROOM_CLAIM_CONTRACT=PASS' -ForegroundColor Green

if (-not (Get-Content -LiteralPath (Join-Path $PSScriptRoot 'src\InlineEqAsioProxy.def') -Raw).Contains('LIBRARY InlineEqAsioProxyV103')) {
    throw 'v1.0.3 distinct DLL module identity gate failed.'
}

Write-Host ''
Write-Host 'Canonical ASIO source identity gate...' -ForegroundColor Cyan
Write-Host 'CANONICAL_ASIO_IDENTITY_SOURCE=PASS'
Write-Host 'SUCCESSOR_REGISTRATION_DISABLED=PASS'
Write-Host 'SUCCESSOR_DISTINCT_DLL_NAME=PASS'

$buildIdentity = Join-Path $release 'InlineEqV103BuildIdentity.txt'
$proxyHash = (Get-FileHash -LiteralPath $dll -Algorithm SHA256).Hash

@(
    'CANONICAL_ASIO_NAME=InlineEQ ASIO'
    "PROXY_SHA256=$proxyHash"
) | Set-Content -LiteralPath $buildIdentity -Encoding ASCII

Write-Host ''
Write-Host 'Canonical ASIO identity gate...' -ForegroundColor Cyan
Write-Host 'CANONICAL_ASIO_NAME=InlineEQ ASIO'
Write-Host "PROXY_SHA256=$proxyHash"
Write-Host 'CANONICAL_ASIO_IDENTITY_BUILD=PASS'

Write-Host ''
Write-Host 'Build succeeded.' -ForegroundColor Green
Get-Item $dll,$control,$probe,$persistenceProbe,$eqapoProbe,$outputPairProbe,$headroomProbe,$livePresetControl,$livePresetProbe,$bypassStateProbe,$bypassClientProbe,$runtimeStatus,$runtimeStatusProbe,$controlServicesProbe,$controlServicesLib,$livePresetClientLib,$previewClientLib,$bypassClientLib,$runtimeStatusClientLib,$controlPanelModelLib,$presetEditorModelLib,$backendInstanceGuardLib,$backendPanelLifetimeLib,$backendPanelClientLib,$controlPanel,$backendPanelLauncher,$backendPanelControlProbe,$backendPanelLifetimeProbe,$backendInstanceGuardProbe,$controlPanelStateProbe,$previewLatencyProbe,$timingObserverProbe,$presetEditorModelProbe,$asioCallbackContractProbe,$callbackBridgeModelProbe,$callbackCompletionStateProbe,$previewControlProbe,$previewStatus,$sampleRateReconfigurationProbe,$bufferSizeContractProbe,$sampleRateCapabilityProbe,$sampleFormatProbe,$filterFidelityProbe,$buildIdentity,$preset,$neutralPreset,$sourceOratoryPreset,$livePreset | Format-List FullName,Length,LastWriteTime
Get-FileHash $dll,$control,$probe,$persistenceProbe,$eqapoProbe,$outputPairProbe,$headroomProbe,$livePresetControl,$livePresetProbe,$bypassStateProbe,$bypassClientProbe,$runtimeStatus,$runtimeStatusProbe,$controlServicesProbe,$controlServicesLib,$livePresetClientLib,$previewClientLib,$bypassClientLib,$runtimeStatusClientLib,$controlPanelModelLib,$presetEditorModelLib,$backendInstanceGuardLib,$backendPanelLifetimeLib,$backendPanelClientLib,$controlPanel,$backendPanelLauncher,$backendPanelControlProbe,$backendPanelLifetimeProbe,$backendInstanceGuardProbe,$controlPanelStateProbe,$previewLatencyProbe,$timingObserverProbe,$presetEditorModelProbe,$asioCallbackContractProbe,$callbackBridgeModelProbe,$callbackCompletionStateProbe,$previewControlProbe,$previewStatus,$sampleRateReconfigurationProbe,$bufferSizeContractProbe,$sampleRateCapabilityProbe,$sampleFormatProbe,$filterFidelityProbe,$buildIdentity,$preset,$neutralPreset,$sourceOratoryPreset,$livePreset -Algorithm SHA256 | Format-Table -AutoSize
