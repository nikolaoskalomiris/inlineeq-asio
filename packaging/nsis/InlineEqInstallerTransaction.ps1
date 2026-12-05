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


# Immutable accepted v0.39 payload identities. The setup embeds only a stage
# that passed the same checks in Build-InlineEqInstaller.ps1; the runtime helper
# re-pins them independently before any live machine mutation.
$expectedPinnedPayload = @{
    'InlineEqAsioProxy.dll' = @([Int64]273920, '123C7D5AED33BC51C5A497AD3A108D28E0FF5D6FF236AD56947696E6AF0362F0')
    'InlineEqControlPanel.exe' = @([Int64]475136, '24FE23AA96115A08A548946B467C93F6DDFDE7AE2B3E55845CF6BC6751EBFD41')
    'InlineEqBackendPanelLauncher.exe' = @([Int64]28672, 'E390A10A23A0D479C6A70BFE035650B0770BAC8B737FDEF0F950FE625F927EB6')
    'presets\InlineEQ-Neutral.json' = @([Int64]197, '779DACFC53957501F6F8345E432C9792729909B81B59836AC1C5AC3A8BAB7653')
    'presets\DT770-Oratory1990.json' = @([Int64]1131, '614EC32FC7FB79C555C38D8459E0A8F389AF8C407B09356D0B8DE782DA4021CA')
    'LICENSE.txt' = @([Int64]35150, 'E57F1C320B8CF8798A7D2FF83A6F9E06A33A03585F6E065FEA97F1D86DB84052')
    'THIRD_PARTY_NOTICES.txt' = @([Int64]2196, '51133C3413A9D1CD65E54728695789ADD0BD2542971BA0D051AF09649119A09A')
}

# Text payloads may use only the exact LF form above or the exact CRLF form
# below. The release manifest pins whichever representation the setup embeds.
$acceptedTextLineEndingAlternates = @{
    'LICENSE.txt' = @([Int64]35825, 'BFDE1FD94C3B17B89FBBFA6321660C8284F631BF126DB1E0A32C897944A842DB')
    'THIRD_PARTY_NOTICES.txt' = @([Int64]2258, '140546CB3F046B7817E9D1279103B4D693A657FB904E207480A47CB77BC3DC11')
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
    Write-Output ('PHASE4_' + $Mode.ToUpperInvariant() + '_TRANSACTION=FAIL')
    Write-Output ('DETAIL_LOG=' + $LogPath)
}
finally
{
    Release-RegisteredProxyFileGuard
    Release-BackendTransactionMutex
}

exit $script:ExitCode
