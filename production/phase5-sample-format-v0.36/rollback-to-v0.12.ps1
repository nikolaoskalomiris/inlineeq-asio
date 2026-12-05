param(
    [string]$ValidatedDll = (Join-Path $PSScriptRoot '..\phase3-control-services-v0.12\build-x64\Release\InlineEqAsioProxy.dll')
)

Set-StrictMode -Version 2.0
$ErrorActionPreference = 'Stop'

$expectedHash = '10468703C154318255A79008973321A123D7D0726032788DA3C34DFD6D8050AE'
$clsid = '{2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}'
$inproc = "Registry::HKEY_CLASSES_ROOT\CLSID\$clsid\InprocServer32"
$asioKey = 'HKLM:\SOFTWARE\ASIO\InlineEQ ASIO Phase1'
$canonicalKey = 'HKLM:\SOFTWARE\ASIO\InlineEQ ASIO'

if (-not (Test-Path -LiteralPath $ValidatedDll)) {
    throw "Validated v0.12 DLL not found: $ValidatedDll"
}

$actualHash = (Get-FileHash -LiteralPath $ValidatedDll -Algorithm SHA256).Hash

if ($actualHash -ne $expectedHash) {
    throw "Validated v0.12 DLL hash mismatch. Expected $expectedHash but found $actualHash"
}

if (Test-Path -LiteralPath $canonicalKey) {
    Remove-Item -LiteralPath $canonicalKey -Recurse -Force
}

$register = Join-Path $PSScriptRoot '..\phase3-control-services-v0.12\register-proxy.ps1'
& $register -Dll $ValidatedDll

if (-not (Test-Path -LiteralPath $inproc)) {
    throw "Rollback failed: CLSID InprocServer32 key is missing."
}

$registeredPath = (Get-Item -LiteralPath $inproc).GetValue('')

if ([string]::IsNullOrWhiteSpace($registeredPath)) {
    throw "Rollback failed: registered InprocServer32 path is empty."
}

$registeredFull = [System.IO.Path]::GetFullPath($registeredPath)
$expectedFull = [System.IO.Path]::GetFullPath($ValidatedDll)

if (-not [string]::Equals($registeredFull,$expectedFull,[System.StringComparison]::OrdinalIgnoreCase)) {
    throw "Rollback failed: registry points to $registeredFull instead of $expectedFull"
}

if (-not (Test-Path -LiteralPath $asioKey)) {
    throw "Rollback failed: legacy v0.12 ASIO registry key is missing."
}

if (Test-Path -LiteralPath $canonicalKey) {
    throw "Rollback failed: canonical v0.33 ASIO registry key still exists."
}

"ROLLBACK_V012=PASS"
"REGISTERED_INPROC=$registeredFull"
"REGISTERED_SHA256=$actualHash"
