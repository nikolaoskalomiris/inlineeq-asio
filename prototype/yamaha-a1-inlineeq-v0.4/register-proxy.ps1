param(
    [string]$Dll = (Join-Path $PSScriptRoot 'build-x64\Release\YamahaA1InlineEQProxy.dll')
)

$ErrorActionPreference = 'Stop'

if (-not (Test-Path -LiteralPath $Dll)) {
    throw "DLL not found: $Dll"
}

# Do not leave an old lifecycle log mixed with this test.
$log = Join-Path $env:TEMP 'Yamaha_A1_InlineEQ_Proxy_v0_4.log'
Remove-Item -LiteralPath $log -Force -ErrorAction SilentlyContinue

$backend = 'HKLM:\SOFTWARE\ASIO\Yamaha Steinberg USB ASIO'
if (-not (Test-Path -LiteralPath $backend)) {
    $found = Get-ChildItem 'HKLM:\SOFTWARE\ASIO' | Where-Object {
        $p = Get-ItemProperty -LiteralPath $_.PSPath
        $_.PSChildName -eq 'Yamaha Steinberg USB ASIO' -or
        $p.Description -eq 'Yamaha Steinberg USB ASIO'
    }
    if (-not $found) {
        throw 'Yamaha Steinberg USB ASIO backend not found. Registration aborted.'
    }
}

# Uses HKLM\SOFTWARE\ASIO and HKCR\CLSID; run elevated.
$regsvr = Join-Path $env:SystemRoot 'System32\regsvr32.exe'
$p = Start-Process -FilePath $regsvr `
    -ArgumentList @('/s', ('"' + $Dll + '"')) `
    -Wait -PassThru

if ($p.ExitCode -ne 0) {
    throw "regsvr32 failed with exit code $($p.ExitCode)"
}

$key = 'HKLM:\SOFTWARE\ASIO\Yamaha A1 Inline EQ Proxy'
if (-not (Test-Path -LiteralPath $key)) {
    throw "ASIO registry key was not created: $key"
}

Write-Host 'Registered Yamaha A1 Inline EQ Proxy.' -ForegroundColor Green
Get-ItemProperty -LiteralPath $key |
    Select-Object CLSID, Description | Format-List
