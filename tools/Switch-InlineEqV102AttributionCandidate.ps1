[CmdletBinding()]
param(
    [ValidateSet('Status','Candidate','Restore')]
    [string]$Action = 'Status',

    [string]$CandidateDll = (Join-Path (Split-Path -Parent $PSScriptRoot) 'production\phase5-release-universal-v0.39\build-release-universal-x64\Release\InlineEqAsioProxyV101.dll')
)

Set-StrictMode -Version 2.0
$ErrorActionPreference = 'Stop'

$canonicalName = 'InlineEQ ASIO'
$clsid = '{2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}'
$backendMutexName = 'Local\InlineEQBackendInstanceOwner_v1'

$repoRoot = Split-Path -Parent $PSScriptRoot
$auditScript = Join-Path $repoRoot 'tools\Audit-InlineEqRegistration.ps1'
$stateFile = Join-Path $env:TEMP 'InlineEQ-v102-attribution-registration.json'

function Assert-Elevated {
    $identity = [Security.Principal.WindowsIdentity]::GetCurrent()
    $principal = New-Object Security.Principal.WindowsPrincipal($identity)

    if (-not $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
        throw 'Candidate/restore substitution requires elevated 64-bit PowerShell.'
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
            throw 'InlineEQ backend ownership is active. Close Voicemeeter/DAW/ASIO hosts before changing registration.'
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

function Get-FileIdentity {
    param(
        [Parameter(Mandatory=$true)]
        [string]$Path,
        [Parameter(Mandatory=$true)]
        [string]$Label
    )

    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) {
        throw "$Label file is missing: $Path"
    }

    $file = Get-Item -LiteralPath $Path
    $full = [System.IO.Path]::GetFullPath($file.FullName)
    $hash = (Get-FileHash -LiteralPath $full -Algorithm SHA256).Hash

    [pscustomobject]@{
        Label = $Label
        FullPath = $full
        Bytes = [Int64]$file.Length
        SHA256 = $hash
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

function Assert-CanonicalMetadata {
    param([Parameter(Mandatory=$true)]$Snapshot)

    if ($Snapshot.ThreadingModel -ne 'Apartment') {
        throw "Unexpected ThreadingModel: $($Snapshot.ThreadingModel)"
    }

    if ($Snapshot.AsioDescription -ne $canonicalName) {
        throw "Unexpected ASIO Description: $($Snapshot.AsioDescription)"
    }

    if (-not [string]::Equals(
            $Snapshot.AsioClsid,
            $clsid,
            [System.StringComparison]::OrdinalIgnoreCase)) {
        throw "Unexpected ASIO CLSID: $($Snapshot.AsioClsid)"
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
            $key.SetValue(
                '',
                $DllPath,
                [Microsoft.Win32.RegistryValueKind]::String)
        }
        finally {
            $key.Dispose()
        }
    }
    finally {
        $lm.Dispose()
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

function Read-RestoreState {
    if (-not (Test-Path -LiteralPath $stateFile -PathType Leaf)) {
        throw "Attribution restore state is missing: $stateFile"
    }

    return (Get-Content -LiteralPath $stateFile -Raw | ConvertFrom-Json)
}

function Write-RestoreState {
    param([Parameter(Mandatory=$true)]$State)

    $State |
        ConvertTo-Json -Depth 4 |
        Set-Content -LiteralPath $stateFile -Encoding UTF8
}

function Assert-PathEqual {
    param(
        [Parameter(Mandatory=$true)][string]$Actual,
        [Parameter(Mandatory=$true)][string]$Expected,
        [Parameter(Mandatory=$true)][string]$Context
    )

    $actualFull = [System.IO.Path]::GetFullPath($Actual)
    $expectedFull = [System.IO.Path]::GetFullPath($Expected)

    if (-not [string]::Equals(
            $actualFull,
            $expectedFull,
            [System.StringComparison]::OrdinalIgnoreCase)) {
        throw "$Context expected $expectedFull but found $actualFull"
    }
}

$snapshot = Get-RegistrationSnapshot
Assert-CanonicalMetadata -Snapshot $snapshot

"V102_ATTR_SWITCH_ACTION=$Action"
"V102_ATTR_CURRENT_INPROC=$($snapshot.InprocServer32)"
"V102_ATTR_RESTORE_STATE=$stateFile"
$restoreStatePresent = Test-Path -LiteralPath $stateFile -PathType Leaf
"V102_ATTR_RESTORE_STATE_PRESENT=$($restoreStatePresent.ToString().ToUpperInvariant())"

if ($Action -eq 'Status') {
    if (Test-Path -LiteralPath $stateFile -PathType Leaf) {
        $state = Read-RestoreState
        "V102_ATTR_ORIGINAL_DLL=$($state.OriginalDll)"
        "V102_ATTR_CANDIDATE_DLL=$($state.CandidateDll)"
        "V102_ATTR_SOURCE_HEAD=$($state.SourceHead)"
    }

    'V102_ATTR_SWITCH_STATUS=PASS'
    exit 0
}

Assert-Elevated
Assert-BackendIdle

if ($Action -eq 'Candidate') {
    if (Test-Path -LiteralPath $stateFile -PathType Leaf) {
        throw "Attribution restore state already exists. Run -Action Status and restore the previous substitution first: $stateFile"
    }

    $candidate = Get-FileIdentity -Path $CandidateDll -Label 'PHASE2_CANDIDATE'
    $original = Get-FileIdentity -Path $snapshot.InprocServer32 -Label 'CURRENT_REGISTERED'

    if ([string]::Equals(
            $candidate.FullPath,
            $original.FullPath,
            [System.StringComparison]::OrdinalIgnoreCase)) {
        throw 'Candidate DLL is already the registered DLL; no substitution is required.'
    }

    $sourceHead = ''
    try {
        $sourceHead = [string](& git -C $repoRoot rev-parse HEAD 2>$null)
    }
    catch {
        $sourceHead = ''
    }

    $state = [pscustomobject]@{
        OriginalDll = $original.FullPath
        OriginalBytes = $original.Bytes
        OriginalSha256 = $original.SHA256
        CandidateDll = $candidate.FullPath
        CandidateBytes = $candidate.Bytes
        CandidateSha256 = $candidate.SHA256
        SourceHead = $sourceHead.Trim()
    }

    Write-RestoreState -State $state

    try {
        Set-InprocServer32 -DllPath $candidate.FullPath
        Invoke-RegistrationAudit -ExpectedDll $candidate.FullPath
    }
    catch {
        $primary = $_

        try {
            Set-InprocServer32 -DllPath $original.FullPath
            Invoke-RegistrationAudit -ExpectedDll $original.FullPath
            Remove-Item -LiteralPath $stateFile -Force -ErrorAction SilentlyContinue
            'V102_ATTR_SWITCH_AUTOMATIC_ROLLBACK=PASS'
        }
        catch {
            Write-Error 'Automatic rollback audit failed. Do not start an ASIO host until registration is manually inspected.'
        }

        throw $primary
    }

    "V102_ATTR_ORIGINAL_DLL=$($original.FullPath)"
    "V102_ATTR_ORIGINAL_BYTES=$($original.Bytes)"
    "V102_ATTR_ORIGINAL_SHA256=$($original.SHA256)"
    "V102_ATTR_CANDIDATE_DLL=$($candidate.FullPath)"
    "V102_ATTR_CANDIDATE_BYTES=$($candidate.Bytes)"
    "V102_ATTR_CANDIDATE_SHA256=$($candidate.SHA256)"
    "V102_ATTR_SOURCE_HEAD=$($state.SourceHead)"
    'V102_ATTR_SWITCH_REGISTRY_MUTATION=INPROC_SERVER32_ONLY'
    'V102_ATTR_SWITCH_CANDIDATE=PASS'
    exit 0
}

if ($Action -eq 'Restore') {
    $state = Read-RestoreState

    Assert-PathEqual -Actual $snapshot.InprocServer32 -Expected ([string]$state.CandidateDll) -Context 'restore preflight current registration'

    $candidate = Get-FileIdentity -Path ([string]$state.CandidateDll) -Label 'PHASE2_CANDIDATE'
    $original = Get-FileIdentity -Path ([string]$state.OriginalDll) -Label 'ORIGINAL_REGISTERED'

    if ($candidate.Bytes -ne [Int64]$state.CandidateBytes -or
        -not [string]::Equals(
            $candidate.SHA256,
            [string]$state.CandidateSha256,
            [System.StringComparison]::OrdinalIgnoreCase)) {
        throw 'Candidate DLL identity changed after substitution. Refusing automatic restore until inspected.'
    }

    if ($original.Bytes -ne [Int64]$state.OriginalBytes -or
        -not [string]::Equals(
            $original.SHA256,
            [string]$state.OriginalSha256,
            [System.StringComparison]::OrdinalIgnoreCase)) {
        throw 'Original registered DLL identity changed after substitution. Refusing automatic restore until inspected.'
    }

    Set-InprocServer32 -DllPath $original.FullPath
    Invoke-RegistrationAudit -ExpectedDll $original.FullPath

    Remove-Item -LiteralPath $stateFile -Force

    "V102_ATTR_RESTORED_DLL=$($original.FullPath)"
    "V102_ATTR_RESTORED_BYTES=$($original.Bytes)"
    "V102_ATTR_RESTORED_SHA256=$($original.SHA256)"
    'V102_ATTR_SWITCH_REGISTRY_MUTATION=INPROC_SERVER32_ONLY'
    'V102_ATTR_SWITCH_RESTORE=PASS'
    exit 0
}

throw "Unsupported action: $Action"
