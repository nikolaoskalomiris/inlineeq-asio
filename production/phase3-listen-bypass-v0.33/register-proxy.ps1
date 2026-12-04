param(
    [string]$Dll = (Join-Path $PSScriptRoot 'build-x64\Release\InlineEqAsioProxy.dll')
)

Set-StrictMode -Version 2.0
$ErrorActionPreference = 'Stop'

if (-not (Test-Path -LiteralPath $Dll)) {
    throw "DLL not found: $Dll"
}

$manifest = Join-Path (Split-Path -Parent $Dll) 'InlineEqBuildIdentity.txt'

if (-not (Test-Path -LiteralPath $manifest)) {
    throw "Canonical build identity manifest is missing. Rebuild v0.33 before registration."
}

$identity = @{}

Get-Content -LiteralPath $manifest | ForEach-Object {
    if ($_ -match '^([^=]+)=(.*)$') {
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
$p = Start-Process -FilePath $regsvr -ArgumentList @('/s', ('"' + $Dll + '"')) -Wait -PassThru

if ($p.ExitCode -ne 0) {
    throw "regsvr32 failed with exit code $($p.ExitCode)"
}

$key = 'HKLM:\SOFTWARE\ASIO\InlineEQ ASIO'
$legacyKey = 'HKLM:\SOFTWARE\ASIO\InlineEQ ASIO Phase1'
$clsid = '{2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}'
$inproc = "Registry::HKEY_CLASSES_ROOT\CLSID\$clsid\InprocServer32"

if (-not (Test-Path -LiteralPath $key)) {
    throw "Canonical ASIO registry key was not created: $key"
}

if (Test-Path -LiteralPath $legacyKey) {
    throw "Legacy ASIO registry key still exists after registration: $legacyKey"
}

if (-not (Test-Path -LiteralPath $inproc)) {
    throw "Canonical CLSID InprocServer32 key is missing after registration."
}

$registration = Get-ItemProperty -LiteralPath $key
$registeredPath = (Get-Item -LiteralPath $inproc).GetValue('')

if ([string]$registration.Description -ne 'InlineEQ ASIO') {
    throw "Canonical ASIO description mismatch: $($registration.Description)"
}

if ([string]$registration.CLSID -ne $clsid) {
    throw "Canonical ASIO CLSID mismatch: $($registration.CLSID)"
}

$registeredFull = [System.IO.Path]::GetFullPath([string]$registeredPath)
$expectedFull = [System.IO.Path]::GetFullPath($Dll)

if (-not [string]::Equals($registeredFull,$expectedFull,[System.StringComparison]::OrdinalIgnoreCase)) {
    throw "Registered InprocServer32 path mismatch: $registeredFull"
}

"Registered canonical InlineEQ ASIO to v0.33 validation DLL."
$registration | Select-Object CLSID,Description | Format-List
"REGISTERED_DLL=$registeredFull"
"REGISTERED_SHA256=$actualDllHash"
"CANONICAL_ASIO_NAME=InlineEQ ASIO"
"LEGACY_PHASE1_KEY_PRESENT=$([bool](Test-Path -LiteralPath $legacyKey))"

$repoRoot = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$audit = Join-Path $repoRoot 'tools\Audit-InlineEqRegistration.ps1'

& $audit -ExpectedDll $Dll

if ($LASTEXITCODE -ne 0) {
    throw "InlineEQ registration audit reported stale state."
}
