param(
    [string]$Dll = (Join-Path $PSScriptRoot 'build-x64\Release\InlineEqAsioProxy.dll')
)

$ErrorActionPreference = 'Stop'
if (-not (Test-Path -LiteralPath $Dll)) { throw "DLL not found: $Dll" }

& (Join-Path $PSScriptRoot 'preflight.ps1')

$log = Join-Path $env:TEMP 'InlineEQ_ASIO_Phase3_v0_33.log'
Remove-Item -LiteralPath $log -Force -ErrorAction SilentlyContinue

$regsvr = Join-Path $env:SystemRoot 'System32\regsvr32.exe'
$p = Start-Process -FilePath $regsvr -ArgumentList @('/s',('"' + $Dll + '"')) -Wait -PassThru
if ($p.ExitCode -ne 0) { throw "regsvr32 failed with exit code $($p.ExitCode)" }

$key = 'HKLM:\SOFTWARE\ASIO\InlineEQ ASIO Phase1'
if (-not (Test-Path -LiteralPath $key)) { throw "ASIO registry key was not created: $key" }

"Registered InlineEQ ASIO Phase1 to v0.33 validation DLL."
Get-ItemProperty -LiteralPath $key | Select-Object CLSID,Description | Format-List

$hash = Get-FileHash -LiteralPath $Dll -Algorithm SHA256
"REGISTERED_DLL=$Dll"
"REGISTERED_SHA256=$($hash.Hash)"
