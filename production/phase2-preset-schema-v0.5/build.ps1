param(
    [Parameter(Mandatory=$true)]
    [string]$AsioSdkDir
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
$build = Join-Path $root 'build-x64'

foreach ($name in @('asio.h','asiosys.h')) {
    $p = Join-Path $AsioSdkDir ("common\" + $name)
    if (-not (Test-Path -LiteralPath $p)) {
        throw "ASIO SDK subset is missing: $p"
    }
}

if (Test-Path -LiteralPath $build) {
    Remove-Item -LiteralPath $build -Recurse -Force
}

& cmake -S $root -B $build `
    -G "Visual Studio 17 2022" `
    -A x64 `
    "-DASIO_SDK_DIR=$AsioSdkDir"
if ($LASTEXITCODE -ne 0) { throw "CMake configure failed with exit code $LASTEXITCODE" }

& cmake --build $build --config Release --parallel
if ($LASTEXITCODE -ne 0) { throw "CMake build failed with exit code $LASTEXITCODE" }

$release = Join-Path $build 'Release'
$dll = Join-Path $release 'InlineEqAsioProxy.dll'
$control = Join-Path $release 'YamahaInlineEQControl.exe'
$probe = Join-Path $release 'InlineEqPresetProbe.exe'
$preset = Join-Path $release 'presets\DT770-Oratory1990.json'

foreach ($path in @($dll,$control,$probe,$preset)) {
    if (-not (Test-Path -LiteralPath $path)) {
        throw "Expected build artifact is missing: $path"
    }
}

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

foreach ($invalidName in @(
    'invalid-schema-2.json',
    'invalid-extra-key.json',
    'invalid-duplicate-channels.json',
    'invalid-fractional-channel.json'
)) {
    $invalidPath = Join-Path $schemaTests $invalidName
    & $probe $invalidPath 1>$null 2>$null
    if ($LASTEXITCODE -eq 0) {
        throw "Schema-v1 negative gate unexpectedly accepted: $invalidName"
    }
}

Write-Host 'SCHEMA_V1_TESTS=PASS' -ForegroundColor Green

Write-Host ''
Write-Host 'Build succeeded.' -ForegroundColor Green
Get-Item $dll,$control,$probe,$preset | Format-List FullName,Length,LastWriteTime
Get-FileHash $dll,$control,$probe,$preset -Algorithm SHA256 | Format-Table -AutoSize
