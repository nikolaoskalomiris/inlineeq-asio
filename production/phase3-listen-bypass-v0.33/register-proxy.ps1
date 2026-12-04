param(
    [string]$Dll = (Join-Path $PSScriptRoot 'build-x64\Release\InlineEqAsioProxy.dll')
)

$ErrorActionPreference = 'Stop'
if (-not (Test-Path -LiteralPath $Dll)) { throw "DLL not found: $Dll" }

$manifest = Join-Path (Split-Path -Parent $Dll) 'InlineEqBuildIdentity.txt'

if (-not (Test-Path -LiteralPath $manifest)) {
    throw "Canonical build identity manifest is missing. Rebuild v0.33 before registration."
}

$identity = @{}
Get-Content -LiteralPath $manifest | ForEach-Object {
    if ($_ -match '^([^=]+)=(.*)

$log = Join-Path $env:TEMP 'InlineEQ_ASIO_Phase3_v0_33.log'
Remove-Item -LiteralPath $log -Force -ErrorAction SilentlyContinue

$regsvr = Join-Path $env:SystemRoot 'System32\regsvr32.exe'
$p = Start-Process -FilePath $regsvr -ArgumentList @('/s',('"' + $Dll + '"')) -Wait -PassThru
if ($p.ExitCode -ne 0) { throw "regsvr32 failed with exit code $($p.ExitCode)" }

$key = 'HKLM:\SOFTWARE\ASIO\InlineEQ ASIO'
$legacyKey = 'HKLM:\SOFTWARE\ASIO\InlineEQ ASIO Phase1'

if (-not (Test-Path -LiteralPath $key)) {
    throw "Canonical ASIO registry key was not created: $key"
}

if (Test-Path -LiteralPath $legacyKey) {
    throw "Legacy ASIO registry key still exists after registration: $legacyKey"
}

$registration = Get-ItemProperty -LiteralPath $key

if ([string]$registration.Description -ne 'InlineEQ ASIO') {
    throw "Canonical ASIO description mismatch: $($registration.Description)"
}

"Registered canonical InlineEQ ASIO to v0.33 validation DLL."
$registration | Select-Object CLSID,Description | Format-List

"REGISTERED_DLL=$Dll"
"REGISTERED_SHA256=$actualDllHash"
"CANONICAL_ASIO_NAME=InlineEQ ASIO"
"LEGACY_PHASE1_KEY_PRESENT=$([bool](Test-Path -LiteralPath $legacyKey))"
) {
        $identity[$matches[1]] = $matches[2]
    }
}

if (-not $identity.ContainsKey('CANONICAL_ASIO_NAME')) {
    throw "Canonical build identity manifest has no CANONICAL_ASIO_NAME."
}

if ($identity['CANONICAL_ASIO_NAME'] -ne 'InlineEQ ASIO') {
    throw "Build identity is not canonical InlineEQ ASIO."
}

if (-not $identity.ContainsKey('PROXY_SHA256')) {
    throw "Canonical build identity manifest has no PROXY_SHA256."
}

$actualDllHash = (Get-FileHash -LiteralPath $Dll -Algorithm SHA256).Hash

if ($actualDllHash -ne $identity['PROXY_SHA256']) {
    throw "DLL hash does not match the successful-build manifest. Rebuild before registration."
}

& (Join-Path $PSScriptRoot 'preflight.ps1')

$log = Join-Path $env:TEMP 'InlineEQ_ASIO_Phase3_v0_33.log'
Remove-Item -LiteralPath $log -Force -ErrorAction SilentlyContinue

$regsvr = Join-Path $env:SystemRoot 'System32\regsvr32.exe'
$p = Start-Process -FilePath $regsvr -ArgumentList @('/s',('"' + $Dll + '"')) -Wait -PassThru
if ($p.ExitCode -ne 0) { throw "regsvr32 failed with exit code $($p.ExitCode)" }

$key = 'HKLM:\SOFTWARE\ASIO\InlineEQ ASIO'
$legacyKey = 'HKLM:\SOFTWARE\ASIO\InlineEQ ASIO Phase1'

if (-not (Test-Path -LiteralPath $key)) {
    throw "Canonical ASIO registry key was not created: $key"
}

if (Test-Path -LiteralPath $legacyKey) {
    throw "Legacy ASIO registry key still exists after registration: $legacyKey"
}

$registration = Get-ItemProperty -LiteralPath $key

if ([string]$registration.Description -ne 'InlineEQ ASIO') {
    throw "Canonical ASIO description mismatch: $($registration.Description)"
}

"Registered canonical InlineEQ ASIO to v0.33 validation DLL."
$registration | Select-Object CLSID,Description | Format-List

$hash = Get-FileHash -LiteralPath $Dll -Algorithm SHA256
"REGISTERED_DLL=$Dll"
"REGISTERED_SHA256=$($hash.Hash)"
