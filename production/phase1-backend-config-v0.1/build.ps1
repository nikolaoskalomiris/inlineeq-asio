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

$dll = Join-Path $build 'Release\InlineEqAsioProxy.dll'
$control = Join-Path $build 'Release\YamahaInlineEQControl.exe'

Write-Host ''
Write-Host 'Build succeeded.' -ForegroundColor Green
Get-Item $dll,$control | Format-List FullName,Length,LastWriteTime
Get-FileHash $dll,$control -Algorithm SHA256 | Format-Table -AutoSize
