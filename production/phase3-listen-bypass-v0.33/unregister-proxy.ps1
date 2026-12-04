param(
    [string]$Dll = (Join-Path $PSScriptRoot 'build-x64\Release\InlineEqAsioProxy.dll')
)

$ErrorActionPreference = 'Stop'
if (-not (Test-Path -LiteralPath $Dll)) { throw "DLL not found: $Dll" }

$regsvr = Join-Path $env:SystemRoot 'System32\regsvr32.exe'
$p = Start-Process -FilePath $regsvr -ArgumentList @('/s','/u',('"' + $Dll + '"')) -Wait -PassThru
if ($p.ExitCode -ne 0) { throw "regsvr32 /u failed with exit code $($p.ExitCode)" }

$canonicalKey = 'HKLM:\SOFTWARE\ASIO\InlineEQ ASIO'
$legacyKey = 'HKLM:\SOFTWARE\ASIO\InlineEQ ASIO Phase1'

if (Test-Path -LiteralPath $canonicalKey) {
    throw "Canonical ASIO key still exists after unregister: $canonicalKey"
}

if (Test-Path -LiteralPath $legacyKey) {
    throw "Legacy ASIO key still exists after unregister: $legacyKey"
}

'Unregistered InlineEQ ASIO and removed legacy InlineEQ ASIO Phase1 identity.'
