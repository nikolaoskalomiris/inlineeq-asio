[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)]
    [ValidateSet('Install', 'Uninstall')]
    [string]$Mode,

    [Parameter(Mandatory=$true)]
    [string]$InstallDirectory,

    [string]$StageDirectory = '',
    [string]$Version = '',
    [string]$Publisher = '',
    [string]$RegistrationAuditScript = '',
    [string]$LogPath = '',

    [ValidateRange(0, 1)]
    [int]$CreateStartMenuShortcut = 1,

    [ValidateRange(0, 1)]
    [int]$CreateDesktopShortcut = 1,

    # Developer-only deterministic rollback injection. NSIS never supplies this
    # parameter; acceptance tests may invoke the helper directly.
    [ValidateSet('', 'AfterPayloadMove', 'AfterRegistry', 'AfterShortcut')]
    [string]$TestFailPoint = ''
)

Set-StrictMode -Version 2.0
$ErrorActionPreference = 'Stop'

$canonicalName = 'InlineEQ ASIO'
$legacyName = 'InlineEQ ASIO Phase1'
$targetClsid = '{2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}'
$backendMutexName = 'Local\InlineEQBackendInstanceOwner_v1'
$uninstallKeyPath = 'SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\InlineEQ ASIO'
$canonicalAsioPath = 'SOFTWARE\ASIO\InlineEQ ASIO'
$legacyAsioPath = 'SOFTWARE\ASIO\InlineEQ ASIO Phase1'
$classPath = 'SOFTWARE\Classes\CLSID\{2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}'
$inprocPath = $classPath + '\InprocServer32'

# Exact development artifacts that the v1 installer is allowed to migrate.
# Unknown hashes fail closed instead of being silently replaced.
$reviewedManualProxyHashes = @(
    '123C7D5AED33BC51C5A497AD3A108D28E0FF5D6FF236AD56947696E6AF0362F0', # accepted v0.39
    '89BBB5A7CDF5FADAA0B5C422EE8296AA3AA435FD72554D661EC66F71C238873D', # accepted v0.38
    'D34D43D955FDDEC189DB6D21C447D47D286FEA3E8112AF3122439D2C32A8AEEE', # accepted v0.37
    'C3A9483149CD7313B4672F31FDE7FBF630185070517B0C60B56BEC2375DA88D0', # accepted v0.36
    'ACB44EDB80345DEC107918304B2AC4A3C9BB8BF732EA59907A2202348DE1479C', # accepted v0.35
    'B47334F86FA9ECF868AEAD5AD857B9BDE6771B2A03DD0904B6A70F2886DBE3BE', # accepted v0.34
    '83EC24F5F305C797D78D7DC9144E7E1DC26E734AFE6348259E833B1F90FF7E59'  # accepted Phase 3 runtime
)

$reviewedLegacyProxyHashes = @(
    '254FAF768E334FB2D749DF2A575F6E92939F215F21CA23AD33757603A4525AEC',
    'FE7F9A794D2AD25EB8EC1C0437FAEE4528CEC92F0DE001017228388F6BF8ED26',
    '29B987D87374947A8C944B7FE11667F182D2DD857D5F83DD21CA47C95EAE2FDB',
    '69B4BF97DC0D5CD16D08212D43D9C3069119FF9E830B656A97B1A30B6AD718B1'
)


# The setup and generated uninstaller embed the exact v1.0.2 release manifest
# as a private transaction ledger. This keeps destructive ownership decisions
# hash-pinned even when the installed manifest is missing or corrupt.
$payloadLedgerPath = Join-Path $PSScriptRoot 'InlineEqPayloadLedger.json'
if (-not (Test-Path -LiteralPath $payloadLedgerPath -PathType Leaf))
{
    throw "Embedded v1.0.2 payload ledger is missing: $payloadLedgerPath"
}

try
{
    $payloadLedger = Get-Content -LiteralPath $payloadLedgerPath -Raw | ConvertFrom-Json
}
catch
{
    throw ('Embedded v1.0.2 payload ledger is invalid JSON: ' + $_.Exception.Message)
}

if ([int]$payloadLedger.schema -ne 1 -or
    [string]$payloadLedger.productName -ne $canonicalName -or
    [string]$payloadLedger.productVersion -ne '1.0.2' -or
    [string]$payloadLedger.releaseRuntime.version -ne 'v1.0.2' -or
    [string]$payloadLedger.releaseRuntime.behaviorBaseline -ne 'v1.0.1' -or
    [string]$payloadLedger.releaseRuntime.behaviorBaselineCommit -ne '1e021a0156e01577597e0b3196288339161b9e8e')
{
    throw 'Embedded payload ledger does not identify the reviewed InlineEQ ASIO v1.0.2 release contract.'
}

$payloadLedgerSha256 = (Get-FileHash -LiteralPath $payloadLedgerPath -Algorithm SHA256).Hash
$expectedPayloadPaths = @(
    'InlineEqAsioProxy.dll',
    'InlineEqControlPanel.exe',
    'InlineEqBackendPanelLauncher.exe',
    'presets\InlineEQ-Neutral.json',
    'presets\DT770-Oratory1990.json',
    'LICENSE.txt',
    'THIRD_PARTY_NOTICES.txt'
)
$expectedPayloadPathSet = New-Object 'System.Collections.Generic.HashSet[string]' -ArgumentList ([System.StringComparer]::OrdinalIgnoreCase)
foreach ($relative in $expectedPayloadPaths)
{
    [void]$expectedPayloadPathSet.Add($relative)
}

$expectedPinnedPayload = @{}
foreach ($entry in @($payloadLedger.files))
{
    $relative = ([string]$entry.path).Replace('/', '\')
    if (-not $expectedPayloadPathSet.Contains($relative))
    {
        throw "Embedded payload ledger contains an unreviewed path: $relative"
    }
    if ($expectedPinnedPayload.ContainsKey($relative))
    {
        throw "Embedded payload ledger contains a duplicate path: $relative"
    }

    [Int64]$bytes = [Int64]$entry.bytes
    $sha256 = ([string]$entry.sha256).ToUpperInvariant()
    if ($bytes -le 0 -or $sha256 -notmatch '^[0-9A-F]{64}$')
    {
        throw "Embedded payload ledger contains an invalid identity: $relative"
    }

    $expectedPinnedPayload[$relative] = @($bytes, $sha256)
}

if ($expectedPinnedPayload.Count -ne $expectedPayloadPaths.Count)
{
    throw "Embedded payload ledger file count mismatch. Expected $($expectedPayloadPaths.Count), got $($expectedPinnedPayload.Count)."
}

foreach ($relative in $expectedPayloadPaths)
{
    if (-not $expectedPinnedPayload.ContainsKey($relative))
    {
        throw "Embedded payload ledger omits required path: $relative"
    }
}

if ([string]::IsNullOrWhiteSpace($LogPath))
{
    $LogPath = Join-Path $env:TEMP ('InlineEQ-ASIO-Installer-' + $Mode + '.log')
}

$script:ExitCode = 1
$script:TransactionMutex = $null
$script:TransactionMutexOwned = $false
$script:RegisteredProxyFileGuard = $null
$transactionSourceRoot = [System.IO.Path]::GetFullPath($PSScriptRoot)


# Transaction implementation is split into dot-sourced source modules so each
# lifecycle surface can be reviewed independently while sharing one process scope.
. (Join-Path $transactionSourceRoot 'InlineEqInstallerCommon.ps1')
. (Join-Path $transactionSourceRoot 'InlineEqInstallerRegistry.ps1')
. (Join-Path $transactionSourceRoot 'InlineEqInstallerClassification.ps1')
. (Join-Path $transactionSourceRoot 'InlineEqInstallerPayload.ps1')
. (Join-Path $transactionSourceRoot 'InlineEqInstallerMachineState.ps1')
. (Join-Path $transactionSourceRoot 'InlineEqInstallerInstall.ps1')
. (Join-Path $transactionSourceRoot 'InlineEqInstallerUninstall.ps1')

try
{
    Set-Content -LiteralPath $LogPath -Value ('InlineEQ installer transaction start mode=' + $Mode) -Encoding UTF8
    Write-InstallerLog ('INSTALL_DIRECTORY=' + (Normalize-FullPath $InstallDirectory))
    if (-not [string]::IsNullOrWhiteSpace($StageDirectory))
    {
        Write-InstallerLog ('STAGE_DIRECTORY=' + (Normalize-FullPath $StageDirectory))
    }

    Acquire-BackendTransactionMutex

    if ($Mode -eq 'Install')
    {
        Invoke-InstallTransaction
        Write-Output 'PHASE4_INSTALL_TRANSACTION=PASS'
    }
    else
    {
        Invoke-UninstallTransaction
        Write-Output 'PHASE4_UNINSTALL_TRANSACTION=PASS'
    }

    $script:ExitCode = 0
}
catch
{
    if ($script:ExitCode -eq 1)
    {
        $script:ExitCode = 99
    }

    Write-InstallerLog ('FINAL_FAILURE=' + $_.Exception.Message)
    Write-InstallerLog ('FINAL_FAILURE_TYPE=' + $_.Exception.GetType().FullName)
    Write-InstallerLog ('FINAL_FAILURE_POSITION=' + [string]$_.InvocationInfo.PositionMessage)
    Write-InstallerLog ('FINAL_FAILURE_SCRIPT_STACK=' + [string]$_.ScriptStackTrace)
    Write-Output ('PHASE4_' + $Mode.ToUpperInvariant() + '_TRANSACTION=FAIL')
    Write-Output ('DETAIL_LOG=' + $LogPath)
}
finally
{
    Release-RegisteredProxyFileGuard
    Release-BackendTransactionMutex
}

exit $script:ExitCode
