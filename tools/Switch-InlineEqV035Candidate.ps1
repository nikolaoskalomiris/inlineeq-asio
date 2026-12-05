[CmdletBinding()]
param(
    [ValidateSet('Status','Candidate','Restore','Rollback')]
    [string]$Action = 'Status',

    [string]$AcceptedDll = (Join-Path (Split-Path -Parent $PSScriptRoot) 'production\phase3-listen-bypass-v0.33\build-x64\Release\InlineEqAsioProxy.dll'),

    [string]$CandidateDll = (Join-Path (Split-Path -Parent $PSScriptRoot) 'production\phase5-sample-rate-v0.35\build-sample-rate-x64\Release\InlineEqAsioProxyV035.dll')
)

Set-StrictMode -Version 2.0
$ErrorActionPreference = 'Stop'

$canonicalName = 'InlineEQ ASIO'
$clsid = '{2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}'
$acceptedHash = '83EC24F5F305C797D78D7DC9144E7E1DC26E734AFE6348259E833B1F90FF7E59'
$acceptedBytes = 252928
$candidateHash = 'ACB44EDB80345DEC107918304B2AC4A3C9BB8BF732EA59907A2202348DE1479C'
$candidateBytes = 255488
$backendMutexName = 'Local\InlineEQBackendInstanceOwner_v1'

$repoRoot = Split-Path -Parent $PSScriptRoot
$auditScript = Join-Path $repoRoot 'tools\Audit-InlineEqRegistration.ps1'

function Get-VerifiedFile {
    param(
        [Parameter(Mandatory=$true)]
        [string]$Path,
        [Parameter(Mandatory=$true)]
        [string]$ExpectedHash,
        [Parameter(Mandatory=$true)]
        [Int64]$ExpectedBytes,
        [Parameter(Mandatory=$true)]
        [string]$Label
    )

    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) {
        throw "$Label file is missing: $Path"
    }

    $file = Get-Item -LiteralPath $Path
    $full = [System.IO.Path]::GetFullPath($file.FullName)
    $hash = (Get-FileHash -LiteralPath $full -Algorithm SHA256).Hash

    if ($file.Length -ne $ExpectedBytes) {
        throw "$Label byte count mismatch. Expected $ExpectedBytes, got $($file.Length): $full"
    }

    if (-not [string]::Equals($hash,$ExpectedHash,[System.StringComparison]::OrdinalIgnoreCase)) {
        throw "$Label SHA256 mismatch. Expected $ExpectedHash, got $($hash): $full"
    }

    [pscustomobject]@{
        Label = $Label
        FullPath = $full
        Bytes = [Int64]$file.Length
        SHA256 = $hash
    }
}

function Assert-Elevated {
    $identity = [Security.Principal.WindowsIdentity]::GetCurrent()
    $principal = New-Object Security.Principal.WindowsPrincipal($identity)

    if (-not $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
        throw 'Candidate/rollback substitution requires elevated 64-bit PowerShell.'
    }

    if (-not [Environment]::Is64BitProcess) {
        throw 'Use 64-bit PowerShell for the InlineEQ 64-bit registration gate.'
    }
}

function Assert-BackendIdle {
    $mutex = $null
    $acquired = $false

    try {
        try {
            $mutex = [System.Threading.Mutex]::OpenExisting($backendMutexName)
        }
        catch [System.Threading.WaitHandleCannotBeOpenedException] {
            return
        }

        try {
            $acquired = $mutex.WaitOne(0, $false)
        }
        catch [System.Threading.AbandonedMutexException] {
            $acquired = $true
        }

        if (-not $acquired) {
            throw 'InlineEQ backend ownership is active. Close Potato/DAW/InlineEQ hardware-panel users before changing registration.'
        }
    }
    finally {
        if ($null -ne $mutex) {
            if ($acquired) {
                try { $mutex.ReleaseMutex() } catch {}
            }
            $mutex.Dispose()
        }
    }
}

function Get-RegistrationSnapshot {
    $lm = [Microsoft.Win32.RegistryKey]::OpenBaseKey(
        [Microsoft.Win32.RegistryHive]::LocalMachine,
        [Microsoft.Win32.RegistryView]::Registry64)

    try {
        $inprocPath = "SOFTWARE\Classes\CLSID\$clsid\InprocServer32"
        $inproc = $lm.OpenSubKey($inprocPath, $false)

        if ($null -eq $inproc) {
            throw "Canonical 64-bit InprocServer32 key is missing: HKLM\$inprocPath"
        }

        try {
            $dll = [string]$inproc.GetValue('', '')
            $threading = [string]$inproc.GetValue('ThreadingModel', '')
        }
        finally {
            $inproc.Dispose()
        }

        $asioPath = "SOFTWARE\ASIO\$canonicalName"
        $asio = $lm.OpenSubKey($asioPath, $false)

        if ($null -eq $asio) {
            throw "Canonical 64-bit ASIO key is missing: HKLM\$asioPath"
        }

        try {
            $description = [string]$asio.GetValue('Description', '')
            $registeredClsid = [string]$asio.GetValue('CLSID', '')
        }
        finally {
            $asio.Dispose()
        }

        [pscustomobject]@{
            InprocServer32 = $dll
            ThreadingModel = $threading
            AsioDescription = $description
            AsioClsid = $registeredClsid
        }
    }
    finally {
        $lm.Dispose()
    }
}

function Set-InprocServer32 {
    param([Parameter(Mandatory=$true)][string]$DllPath)

    $lm = [Microsoft.Win32.RegistryKey]::OpenBaseKey(
        [Microsoft.Win32.RegistryHive]::LocalMachine,
        [Microsoft.Win32.RegistryView]::Registry64)

    try {
        $path = "SOFTWARE\Classes\CLSID\$clsid\InprocServer32"
        $key = $lm.OpenSubKey($path, $true)

        if ($null -eq $key) {
            throw "Cannot open canonical InprocServer32 for write: HKLM\$path"
        }

        try {
            $key.SetValue('', $DllPath, [Microsoft.Win32.RegistryValueKind]::String)
        }
        finally {
            $key.Dispose()
        }
    }
    finally {
        $lm.Dispose()
    }
}

function Assert-CanonicalMetadata {
    param([Parameter(Mandatory=$true)]$Snapshot)

    if ($Snapshot.ThreadingModel -ne 'Apartment') {
        throw "Unexpected ThreadingModel: $($Snapshot.ThreadingModel)"
    }

    if ($Snapshot.AsioDescription -ne $canonicalName) {
        throw "Unexpected ASIO Description: $($Snapshot.AsioDescription)"
    }

    if (-not [string]::Equals($Snapshot.AsioClsid,$clsid,[System.StringComparison]::OrdinalIgnoreCase)) {
        throw "Unexpected ASIO CLSID: $($Snapshot.AsioClsid)"
    }
}

function Assert-RegisteredPath {
    param(
        [Parameter(Mandatory=$true)][string]$Actual,
        [Parameter(Mandatory=$true)][string]$Expected,
        [Parameter(Mandatory=$true)][string]$Context
    )

    $actualFull = [System.IO.Path]::GetFullPath($Actual)
    $expectedFull = [System.IO.Path]::GetFullPath($Expected)

    if (-not [string]::Equals($actualFull,$expectedFull,[System.StringComparison]::OrdinalIgnoreCase)) {
        throw "$Context expected InprocServer32=$expectedFull but found $actualFull"
    }
}

function Invoke-RegistrationAudit {
    param([Parameter(Mandatory=$true)][string]$ExpectedDll)

    if (-not (Test-Path -LiteralPath $auditScript -PathType Leaf)) {
        throw "Registration audit tool is missing: $auditScript"
    }

    & $auditScript -ExpectedDll $ExpectedDll

    if ($LASTEXITCODE -ne 0) {
        throw "InlineEQ registration audit failed for expected DLL: $ExpectedDll"
    }
}

$accepted = Get-VerifiedFile -Path $AcceptedDll -ExpectedHash $acceptedHash -ExpectedBytes $acceptedBytes -Label 'ACCEPTED_V033'
$candidate = Get-VerifiedFile -Path $CandidateDll -ExpectedHash $candidateHash -ExpectedBytes $candidateBytes -Label 'CANDIDATE_V035'

$snapshot = Get-RegistrationSnapshot
Assert-CanonicalMetadata -Snapshot $snapshot

"ACTION=$Action"
"ROLLBACK_V033_DLL=$($accepted.FullPath)"
"ROLLBACK_V033_BYTES=$($accepted.Bytes)"
"ROLLBACK_V033_SHA256=$($accepted.SHA256)"
"ACCEPTED_V035_DLL=$($candidate.FullPath)"
"ACCEPTED_V035_BYTES=$($candidate.Bytes)"
"ACCEPTED_V035_SHA256=$($candidate.SHA256)"
"CURRENT_INPROC_SERVER32=$($snapshot.InprocServer32)"
"CURRENT_THREADING_MODEL=$($snapshot.ThreadingModel)"
"CURRENT_ASIO_DESCRIPTION=$($snapshot.AsioDescription)"
"CURRENT_ASIO_CLSID=$($snapshot.AsioClsid)"

if ($Action -eq 'Status') {
    $currentFull = [System.IO.Path]::GetFullPath($snapshot.InprocServer32)

    if ([string]::Equals(
            $currentFull,
            $candidate.FullPath,
            [System.StringComparison]::OrdinalIgnoreCase)) {
        'INLINEEQ_V035_CANONICAL_STATE=ACCEPTED_V035'
    }
    elseif ([string]::Equals(
            $currentFull,
            $accepted.FullPath,
            [System.StringComparison]::OrdinalIgnoreCase)) {
        'INLINEEQ_V035_CANONICAL_STATE=ROLLBACK_V033'
    }
    else {
        'INLINEEQ_V035_CANONICAL_STATE=UNKNOWN'
    }

    'INLINEEQ_V035_SWITCH_STATUS=PASS'
    exit 0
}

Assert-Elevated
Assert-BackendIdle

if ($Action -eq 'Candidate' -or $Action -eq 'Restore') {
    Invoke-RegistrationAudit -ExpectedDll $accepted.FullPath
    Assert-RegisteredPath -Actual $snapshot.InprocServer32 -Expected $accepted.FullPath -Context 'Accepted-v0.35 restore preflight'

    try {
        Set-InprocServer32 -DllPath $candidate.FullPath
        Invoke-RegistrationAudit -ExpectedDll $candidate.FullPath
    }
    catch {
        $primary = $_

        try {
            Set-InprocServer32 -DllPath $accepted.FullPath
            Invoke-RegistrationAudit -ExpectedDll $accepted.FullPath
            'V035_SWITCH_AUTOMATIC_ROLLBACK=PASS'
        }
        catch {
            Write-Error 'Automatic rollback audit failed. Do not start an ASIO host until registration is manually inspected.'
        }

        throw $primary
    }

    'V035_SWITCH_REGISTRY_MUTATION=INPROC_SERVER32_ONLY'
    'V035_RESTORE_ACCEPTED_V035=PASS'
    if ($Action -eq 'Candidate') {
        'V035_LEGACY_CANDIDATE_ALIAS=RESTORE'
    }
    exit 0
}

if ($Action -eq 'Rollback') {
    Invoke-RegistrationAudit -ExpectedDll $candidate.FullPath
    Assert-RegisteredPath -Actual $snapshot.InprocServer32 -Expected $candidate.FullPath -Context 'Rollback-to-v0.33 preflight'

    Set-InprocServer32 -DllPath $accepted.FullPath
    Invoke-RegistrationAudit -ExpectedDll $accepted.FullPath

    'V035_ROLLBACK_REGISTRY_MUTATION=INPROC_SERVER32_ONLY'
    'V035_ROLLBACK_TO_V033=PASS'
    exit 0
}

throw "Unsupported action: $Action"
