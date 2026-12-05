[CmdletBinding()]
param(
    [ValidateSet('Status','Candidate','Restore','Rollback')]
    [string]$Action = 'Status',

    [string]$RollbackDll = (Join-Path (Split-Path -Parent $PSScriptRoot) 'production\phase5-headroom-claim-v0.38\build-headroom-claim-x64\Release\InlineEqAsioProxyV038.dll'),

    [string]$AcceptedDll = (Join-Path (Split-Path -Parent $PSScriptRoot) 'production\phase5-release-universal-v0.39\build-release-universal-x64\Release\InlineEqAsioProxyV039.dll')
)

Set-StrictMode -Version 2.0
$ErrorActionPreference = 'Stop'

$canonicalName = 'InlineEQ ASIO'
$clsid = '{2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}'

$rollbackHash = '89BBB5A7CDF5FADAA0B5C422EE8296AA3AA435FD72554D661EC66F71C238873D'
$rollbackBytes = 261120

$acceptedHash = '123C7D5AED33BC51C5A497AD3A108D28E0FF5D6FF236AD56947696E6AF0362F0'
$acceptedBytes = 273920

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
        throw ("{0} SHA256 mismatch. Expected {1}, got {2}: {3}" -f $Label,$ExpectedHash,$hash,$full)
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

$rollback = Get-VerifiedFile -Path $RollbackDll -ExpectedHash $rollbackHash -ExpectedBytes $rollbackBytes -Label 'ROLLBACK_V038'
$accepted = Get-VerifiedFile -Path $AcceptedDll -ExpectedHash $acceptedHash -ExpectedBytes $acceptedBytes -Label 'ACCEPTED_V039'

$snapshot = Get-RegistrationSnapshot
Assert-CanonicalMetadata -Snapshot $snapshot

"ACTION=$Action"
"ROLLBACK_V038_DLL=$($rollback.FullPath)"
"ROLLBACK_V038_BYTES=$($rollback.Bytes)"
"ROLLBACK_V038_SHA256=$($rollback.SHA256)"
"ACCEPTED_V039_DLL=$($accepted.FullPath)"
"ACCEPTED_V039_BYTES=$($accepted.Bytes)"
"ACCEPTED_V039_SHA256=$($accepted.SHA256)"
"CURRENT_INPROC_SERVER32=$($snapshot.InprocServer32)"
"CURRENT_THREADING_MODEL=$($snapshot.ThreadingModel)"
"CURRENT_ASIO_DESCRIPTION=$($snapshot.AsioDescription)"
"CURRENT_ASIO_CLSID=$($snapshot.AsioClsid)"

if ($Action -eq 'Status') {
    $currentFull = [System.IO.Path]::GetFullPath($snapshot.InprocServer32)

    if ([string]::Equals(
            $currentFull,
            $accepted.FullPath,
            [System.StringComparison]::OrdinalIgnoreCase)) {
        'INLINEEQ_V039_STATE=ACCEPTED_V039'
    }
    elseif ([string]::Equals(
            $currentFull,
            $rollback.FullPath,
            [System.StringComparison]::OrdinalIgnoreCase)) {
        'INLINEEQ_V039_STATE=ROLLBACK_V038'
    }
    else {
        'INLINEEQ_V039_STATE=UNKNOWN'
    }

    'INLINEEQ_V039_SWITCH_STATUS=PASS'
    exit 0
}

Assert-Elevated
Assert-BackendIdle

if ($Action -eq 'Candidate' -or $Action -eq 'Restore') {
    Invoke-RegistrationAudit -ExpectedDll $rollback.FullPath
    Assert-RegisteredPath -Actual $snapshot.InprocServer32 -Expected $rollback.FullPath -Context 'accepted-v0.39 restore preflight'

    try {
        Set-InprocServer32 -DllPath $accepted.FullPath
        Invoke-RegistrationAudit -ExpectedDll $accepted.FullPath
    }
    catch {
        $primary = $_

        try {
            Set-InprocServer32 -DllPath $rollback.FullPath
            Invoke-RegistrationAudit -ExpectedDll $rollback.FullPath
            'V039_RESTORE_AUTOMATIC_ROLLBACK=PASS'
        }
        catch {
            Write-Error 'Automatic rollback audit failed. Do not start an ASIO host until registration is manually inspected.'
        }

        throw $primary
    }

    'V039_SWITCH_REGISTRY_MUTATION=INPROC_SERVER32_ONLY'
    'V039_RESTORE_ACCEPTED_V039=PASS'
    if ($Action -eq 'Candidate') {
        'V039_LEGACY_CANDIDATE_ALIAS=RESTORE'
    }
    exit 0
}

if ($Action -eq 'Rollback') {
    Invoke-RegistrationAudit -ExpectedDll $accepted.FullPath
    Assert-RegisteredPath -Actual $snapshot.InprocServer32 -Expected $accepted.FullPath -Context 'rollback-to-v0.38 preflight'

    Set-InprocServer32 -DllPath $rollback.FullPath
    Invoke-RegistrationAudit -ExpectedDll $rollback.FullPath

    'V039_ROLLBACK_REGISTRY_MUTATION=INPROC_SERVER32_ONLY'
    'V039_ROLLBACK_TO_V038=PASS'
    exit 0
}

throw "Unsupported action: $Action"
