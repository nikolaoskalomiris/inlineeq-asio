param(
    [Parameter(Mandatory=$true)]
    [string]$AsioSdkDir
)

Set-StrictMode -Version 2.0
$ErrorActionPreference = 'Stop'

$root = Split-Path -Parent $MyInvocation.MyCommand.Path
$build = Join-Path $root 'build-bridge-probe-x64'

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
    throw "Bridge-probe build script parser gate failed"
}

Write-Host 'BRIDGE_PROBE_BUILD_SCRIPT_PARSER_GATE=PASS' -ForegroundColor Green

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
    InlineEqCallbackCompletionBridgeProbe
if ($LASTEXITCODE -ne 0) {
    throw "Bridge-probe build failed with exit code $LASTEXITCODE"
}

$release = Join-Path $build 'Release'
$probe = Join-Path $release 'InlineEqCallbackCompletionBridgeProbe.exe'
$proxy = Join-Path $release 'InlineEqAsioProxy.dll'

if (-not (Test-Path -LiteralPath $probe)) {
    throw "Expected bridge probe is missing: $probe"
}

if (Test-Path -LiteralPath $proxy) {
    throw "Bridge-probe build unexpectedly produced InlineEqAsioProxy.dll: $proxy"
}

Write-Host ''
Write-Host 'Running callback-completion bridge model...' -ForegroundColor Cyan
& $probe
if ($LASTEXITCODE -ne 0) {
    throw "Callback-completion bridge model failed with exit code $LASTEXITCODE"
}

Write-Host ''
Write-Host 'BRIDGE_PROBE_PROXY_ARTIFACT=ABSENT' -ForegroundColor Green
Write-Host 'BRIDGE_PROBE_BUILD=PASS' -ForegroundColor Green

Get-Item $probe |
    Format-List FullName,Length,LastWriteTime

Get-FileHash $probe -Algorithm SHA256 |
    Format-Table -AutoSize
