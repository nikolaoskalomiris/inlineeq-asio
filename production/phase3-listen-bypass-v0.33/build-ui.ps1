param(
    [Parameter(Mandatory=$true)]
    [string]$AsioSdkDir
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
$build = Join-Path $root 'build-ui-x64'

foreach ($name in @('asio.h','asiosys.h')) {
    $p = Join-Path $AsioSdkDir ("common\" + $name)
    if (-not (Test-Path -LiteralPath $p)) {
        throw "ASIO SDK subset is missing: $p"
    }
}

$tokens = $null
$parseErrors = $null
[void][System.Management.Automation.Language.Parser]::ParseFile(
    $MyInvocation.MyCommand.Path,
    [ref]$tokens,
    [ref]$parseErrors)

if ($parseErrors.Count -ne 0) {
    $parseErrors | ForEach-Object {
        Write-Host ("POWERSHELL_PARSE_ERROR=" + $_.Message) -ForegroundColor Red
    }
    throw "UI-only build script parser gate failed"
}

Write-Host 'UI_BUILD_SCRIPT_PARSER_GATE=PASS' -ForegroundColor Green

if (Test-Path -LiteralPath $build) {
    Remove-Item -LiteralPath $build -Recurse -Force
}

& cmake -S $root -B $build `
    -G "Visual Studio 17 2022" `
    -A x64 `
    "-DASIO_SDK_DIR=$AsioSdkDir"
if ($LASTEXITCODE -ne 0) {
    throw "CMake configure failed with exit code $LASTEXITCODE"
}

& cmake --build $build --config Release --parallel --target `
    InlineEqControlPanel `
    InlineEqControlPanelStateProbe `
    InlineEqPresetEditorModelProbe `
    InlineEqBackendPanelControlProbe
if ($LASTEXITCODE -ne 0) {
    throw "UI-only target build failed with exit code $LASTEXITCODE"
}

$release = Join-Path $build 'Release'
$panel = Join-Path $release 'InlineEqControlPanel.exe'
$stateProbe = Join-Path $release 'InlineEqControlPanelStateProbe.exe'
$editorProbe = Join-Path $release 'InlineEqPresetEditorModelProbe.exe'
$panelControlProbe = Join-Path $release 'InlineEqBackendPanelControlProbe.exe'
$preset = Join-Path $release 'presets\DT770-Oratory1990.json'
$livePreset = Join-Path $release 'presets\DT770-PreampMinus6.json'
$proxy = Join-Path $release 'InlineEqAsioProxy.dll'

foreach ($path in @(
    $panel,
    $stateProbe,
    $editorProbe,
    $panelControlProbe,
    $preset,
    $livePreset
)) {
    if (-not (Test-Path -LiteralPath $path)) {
        throw "Expected UI-only artifact is missing: $path"
    }
}

if (Test-Path -LiteralPath $proxy) {
    throw "UI-only build unexpectedly produced InlineEqAsioProxy.dll: $proxy"
}

Write-Host ''
Write-Host 'Running control-panel state/presentation self-test...' -ForegroundColor Cyan
& $stateProbe
if ($LASTEXITCODE -ne 0) {
    throw "Control-panel state/presentation self-test failed with exit code $LASTEXITCODE"
}

Write-Host ''
Write-Host 'Running preset-editor model self-test...' -ForegroundColor Cyan
& $editorProbe
if ($LASTEXITCODE -ne 0) {
    throw "Preset-editor model self-test failed with exit code $LASTEXITCODE"
}

Write-Host ''
Write-Host 'Running live backend-panel client self-test...' -ForegroundColor Cyan
& $panelControlProbe
if ($LASTEXITCODE -ne 0) {
    throw "Live backend-panel client self-test failed with exit code $LASTEXITCODE"
}

Write-Host ''
Write-Host 'UI_ONLY_PROXY_ARTIFACT=ABSENT' -ForegroundColor Green
Write-Host 'UI_ONLY_BUILD=PASS' -ForegroundColor Green

Get-Item $panel,$stateProbe,$editorProbe,$panelControlProbe,$preset,$livePreset |
    Format-List FullName,Length,LastWriteTime

Get-FileHash $panel,$stateProbe,$editorProbe,$panelControlProbe,$preset,$livePreset -Algorithm SHA256 |
    Format-Table -AutoSize
