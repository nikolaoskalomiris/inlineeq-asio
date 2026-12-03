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
if ($LASTEXITCODE -ne 0) {
    throw "CMake configure failed with exit code $LASTEXITCODE"
}

& cmake --build $build --config Release --parallel
if ($LASTEXITCODE -ne 0) {
    throw "CMake build failed with exit code $LASTEXITCODE"
}

$dll = Join-Path $build 'Release\YamahaA1InlineEQProxy.dll'
if (-not (Test-Path -LiteralPath $dll)) {
    throw "Build reported success but DLL was not found: $dll"
}

Write-Host ''
Write-Host 'Build succeeded.' -ForegroundColor Green
Get-Item -LiteralPath $dll |
    Select-Object FullName, Length, LastWriteTime | Format-List
Get-FileHash -LiteralPath $dll -Algorithm SHA256 |
    Format-List Algorithm, Hash, Path


$control = Join-Path $build "Release\YamahaInlineEQControl.exe"
if (-not (Test-Path $control)) {
    throw "Build completed but control utility was not found: $control"
}

"`nControl utility:"
Get-Item $control | Format-List FullName,Length,LastWriteTime
Get-FileHash $control -Algorithm SHA256 | Format-List
