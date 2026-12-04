param(
    [Parameter(Mandatory=$true)]
    [string]$Label
)

Set-StrictMode -Version 2.0
$ErrorActionPreference = 'Stop'

$repo = Split-Path -Parent $PSScriptRoot
$release = Join-Path $repo 'production\phase3-listen-bypass-v0.33\build-x64\Release'

$runtimeStatus = Join-Path $release 'InlineEqRuntimeStatus.exe'
$previewStatus = Join-Path $release 'InlineEqPreviewStatus.exe'
$proxyDll = Join-Path $release 'InlineEqAsioProxy.dll'

foreach ($path in @($runtimeStatus,$previewStatus,$proxyDll)) {
    if (-not (Test-Path -LiteralPath $path)) {
        throw "Required v0.33 artifact is missing: $path"
    }
}

"=== PHASE 3 LISTEN / BYPASS STATE ==="
"LABEL=$Label"
"TIMESTAMP_LOCAL=$((Get-Date).ToString('o'))"

""
"=== V0.33 PROXY ARTIFACT ==="

$proxyItem = Get-Item -LiteralPath $proxyDll
$proxyHash = Get-FileHash -LiteralPath $proxyDll -Algorithm SHA256

"PROXY_PATH=$($proxyItem.FullName)"
"PROXY_BYTES=$($proxyItem.Length)"
"PROXY_SHA256=$($proxyHash.Hash)"

""
"=== CURRENT ASIO REGISTRATION ==="

$clsid = '{2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}'
$inproc = "Registry::HKEY_CLASSES_ROOT\CLSID\$clsid\InprocServer32"

$registeredPath = ''
$threadingModel = ''

if (Test-Path -LiteralPath $inproc) {
    $registeredPath = (Get-Item -LiteralPath $inproc).GetValue('')
    $threadingModel = (Get-ItemProperty -LiteralPath $inproc).ThreadingModel
}

"REGISTERED_INPROC=$registeredPath"
"REGISTERED_THREADING_MODEL=$threadingModel"

$canonicalAsioKey = 'HKLM:\SOFTWARE\ASIO\InlineEQ ASIO'
$legacyAsioKey = 'HKLM:\SOFTWARE\ASIO\InlineEQ ASIO Phase1'

$canonicalPresent = Test-Path -LiteralPath $canonicalAsioKey
$legacyPresent = Test-Path -LiteralPath $legacyAsioKey

"CANONICAL_ASIO_KEY_PRESENT=$canonicalPresent"
"LEGACY_PHASE1_KEY_PRESENT=$legacyPresent"

if (-not $canonicalPresent) {
    throw "Canonical InlineEQ ASIO registry key is missing."
}

if ($legacyPresent) {
    throw "Legacy InlineEQ ASIO Phase1 registry key is still present."
}

$canonicalRegistration = Get-ItemProperty -LiteralPath $canonicalAsioKey
"CANONICAL_ASIO_DESCRIPTION=$($canonicalRegistration.Description)"
"CANONICAL_ASIO_CLSID=$($canonicalRegistration.CLSID)"

if ([string]$canonicalRegistration.Description -ne 'InlineEQ ASIO') {
    throw "Canonical ASIO description mismatch."
}

""
"=== RUNTIME STATUS ==="

& $runtimeStatus status
$runtimeExit = $LASTEXITCODE
"RUNTIME_STATUS_EXIT_CODE=$runtimeExit"

""
"=== PREVIEW STATUS ==="

& $previewStatus
$previewExit = $LASTEXITCODE
"PREVIEW_STATUS_EXIT_CODE=$previewExit"

""
"CAPTURE_COMPLETE=PASS"
