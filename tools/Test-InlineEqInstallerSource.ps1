[CmdletBinding()]
param(
    [string]$NsisScript = (Join-Path (Split-Path -Parent $PSScriptRoot) 'packaging\nsis\InlineEQ-ASIO.nsi'),
    [string]$TransactionHelper = (Join-Path (Split-Path -Parent $PSScriptRoot) 'packaging\nsis\InlineEqInstallerTransaction.ps1'),
    [string]$TransactionSupportDirectory = (Join-Path (Split-Path -Parent $PSScriptRoot) 'packaging\nsis'),
    [string]$RegistrationAudit = (Join-Path (Split-Path -Parent $PSScriptRoot) 'tools\Audit-InlineEqRegistration.ps1'),
    [string]$BuildScript = (Join-Path (Split-Path -Parent $PSScriptRoot) 'tools\Build-InlineEqInstaller.ps1'),
    [string]$NsisBootstrap = (Join-Path (Split-Path -Parent $PSScriptRoot) 'tools\Bootstrap-Nsis.ps1')
)

Set-StrictMode -Version 2.0
$ErrorActionPreference = 'Stop'

foreach ($path in @($NsisScript, $TransactionHelper, $RegistrationAudit, $BuildScript, $NsisBootstrap))
{
    if (-not (Test-Path -LiteralPath $path -PathType Leaf))
    {
        throw "Installer source file is missing: $path"
    }
}

$transactionSources = @($TransactionHelper)
$transactionSources += @(
    'InlineEqInstallerCommon.ps1',
    'InlineEqInstallerRegistry.ps1',
    'InlineEqInstallerClassification.ps1',
    'InlineEqInstallerPayload.ps1',
    'InlineEqInstallerMachineState.ps1',
    'InlineEqInstallerInstall.ps1',
    'InlineEqInstallerUninstall.ps1'
) | ForEach-Object { Join-Path $TransactionSupportDirectory $_ }

foreach ($sourcePath in $transactionSources)
{
    if (-not (Test-Path -LiteralPath $sourcePath -PathType Leaf))
    {
        throw "Installer transaction source file is missing: $sourcePath"
    }

    $tokens = $null
    $errors = $null
    [void][System.Management.Automation.Language.Parser]::ParseFile(
        (Resolve-Path $sourcePath),
        [ref]$tokens,
        [ref]$errors)

    if ($errors.Count -ne 0)
    {
        $errors | Format-List *
        throw "PowerShell parser rejected installer transaction source: $sourcePath"
    }
}

'PHASE4_INSTALLER_TRANSACTION_SOURCES_PARSE=PASS'

$tokens = $null
$errors = $null
[void][System.Management.Automation.Language.Parser]::ParseFile(
    (Resolve-Path $RegistrationAudit),
    [ref]$tokens,
    [ref]$errors)

if ($errors.Count -ne 0)
{
    $errors | Format-List *
    throw 'PowerShell parser rejected Audit-InlineEqRegistration.ps1.'
}

'PHASE4_REGISTRATION_AUDIT_PARSE=PASS'

$tokens = $null
$errors = $null
[void][System.Management.Automation.Language.Parser]::ParseFile(
    (Resolve-Path $BuildScript),
    [ref]$tokens,
    [ref]$errors)

if ($errors.Count -ne 0)
{
    $errors | Format-List *
    throw 'PowerShell parser rejected Build-InlineEqInstaller.ps1.'
}

'PHASE4_INSTALLER_BUILD_SCRIPT_PARSE=PASS'

$tokens = $null
$errors = $null
[void][System.Management.Automation.Language.Parser]::ParseFile(
    (Resolve-Path $NsisBootstrap),
    [ref]$tokens,
    [ref]$errors)

if ($errors.Count -ne 0)
{
    $errors | Format-List *
    throw 'PowerShell parser rejected Bootstrap-Nsis.ps1.'
}

'PHASE4_NSIS_BOOTSTRAP_PARSE=PASS'

$nsis = Get-Content -LiteralPath $NsisScript -Raw
$helper = ($transactionSources | ForEach-Object { Get-Content -LiteralPath $_ -Raw }) -join "`n"
$audit = Get-Content -LiteralPath $RegistrationAudit -Raw
$build = Get-Content -LiteralPath $BuildScript -Raw
$bootstrap = Get-Content -LiteralPath $NsisBootstrap -Raw
$combined = $nsis + "`n" + $helper + "`n" + $audit + "`n" + $build + "`n" + $bootstrap

$requiredNsis = @(
    'RequestExecutionLevel admin',
    'SetRegView 64',
    'SetShellVarContext all',
    '$PROGRAMFILES64\InlineEQ ASIO',
    'InlineEqInstallerTransaction.ps1',
    'Audit-InlineEqRegistration.ps1',
    'REGISTRATION_AUDIT',
    'TRANSACTION_SUPPORT_DIR',
    'InlineEqInstallerMachineState.ps1',
    'WriteUninstaller "$StageDir\uninstall.exe"',
    'ExecutionPolicy Bypass',
    '${IsNativeAMD64}',
    '${IsWow64}',
    '$PowerShellExe',
    '$WINDIR\Sysnative\WindowsPowerShell\v1.0\powershell.exe',
    '$WINDIR\System32\WindowsPowerShell\v1.0\powershell.exe',
    'InlineEqAsioProxy.dll',
    'InlineEQ-Neutral.json',
    'DT770-Oratory1990.json',
    'backend-warning.flag',
    'GetCurrentProcessId',
    '$INSTDIR.__stage.$0',
    '$INSTDIR.__txn.$0',
    'protected transaction directory',
    'no third-party ASIO backend was detected'
)

foreach ($needle in $requiredNsis)
{
    if (-not $nsis.Contains($needle))
    {
        throw "NSIS source contract is missing: $needle"
    }
}

$requiredHelper = @(
    'Local\InlineEQBackendInstanceOwner_v1',
    'RegistryView]::Registry64',
    'RegistryView]::Registry32',
    'Get-FileHash',
    'InlineEqReleaseManifest.json',
    '.__stage.',
    'process-unique same-parent transaction path',
    '.__rollback',
    'RecognizedManualCanonical',
    'RecognizedLegacy',
    'InstalledRelease',
    'Ambiguous',
    'Downgrade is blocked',
    'Restore-RegistrySnapshots',
    'PHASE4_INSTALL_ROLLBACK=PASS',
    'PHASE4_UNINSTALL_ROLLBACK=PASS',
    'TestFailPoint',
    'AfterPayloadMove',
    'REPAIR_OWNERSHIP_LEDGER=STAGED_ACCEPTED_V039',
    'EXISTING_INSTALLED_RELEASE_OWNERSHIP=VERIFIED',
    'INSTALLED_OWNERSHIP_LAYOUT=PASS',
    'INSTALLED_PAYLOAD_DRIFT_COUNT=',
    'PHASE4_REPAIR_DRIFT_COUNT=',
    'Invoke-CanonicalRegistrationAudit',
    'RegistrationAuditScript',
    'InlineEqUninstallerSha256',
    'Assert-InstalledUninstallerIdentity',
    'PHASE4_BACKEND_SELECTION_REQUIRED=YES',
    'backend-warning.flag',
    'Registry32',
    'Acquire-RegisteredProxyFileGuard',
    'REGISTERED_PROXY_FILE_GUARD=ACQUIRED',
    'Assert-RegisteredProxyModuleNotLoaded',
    'REGISTERED_PROXY_MODULE_SCAN=PASS',
    'Get-UninstallMetadataState',
    'Test-InstalledReleaseUninstallMetadata',
    'INSTALLED_RELEASE_REGISTRATION_DRIFT=',
    'Installed release CLSID points outside its owned Program Files proxy path.',
    'UNINSTALL_OWNERSHIP_LEDGER=PINNED_V039',
    'UNINSTALL_MANIFEST_OWNERSHIP_MOVE=PASS',
    'UNINSTALL_MANIFEST_OWNERSHIP_MOVE=MISSING_REPAIRABLE',
    'Program Files registration lacks coherent installer-owned uninstall metadata.',
    'Software\InlineEQ ASIO',
    'LICENSE.txt',
    'E57F1C320B8CF8798A7D2FF83A6F9E06A33A03585F6E065FEA97F1D86DB84052',
    'THIRD_PARTY_NOTICES.txt',
    '51133C3413A9D1CD65E54728695789ADD0BD2542971BA0D051AF09649119A09A',
    'Release manifest contains an unreviewed payload path:',
    'recommendationIsSeparateFromSourcePreamp'
)

foreach ($needle in $requiredHelper)
{
    if (-not $helper.Contains($needle))
    {
        throw "Installer transaction source contract is missing: $needle"
    }
}

foreach ($needle in @('ExpectAbsent', 'RegistryView]::Registry64', 'RegistryView]::Registry32', 'INLINEEQ_REGISTRATION_AUDIT=PASS'))
{
    if (-not $audit.Contains($needle))
    {
        throw "Registration audit source contract is missing: $needle"
    }
}

$requiredBuild = @(
    '977B4268BFE8446405C96238EC3C12ECC80F3BD6B091D7556C41EA7D81B268D6',
    'PHASE4_RELEASE_STAGE_TOOL_IDENTITY=PASS',
    'E57F1C320B8CF8798A7D2FF83A6F9E06A33A03585F6E065FEA97F1D86DB84052',
    '51133C3413A9D1CD65E54728695789ADD0BD2542971BA0D051AF09649119A09A',
    'Release manifest contains an unreviewed payload path:',
    'PHASE4_STAGE_MANIFEST_SHA256=',
    'PHASE4_INSTALLER_SOURCE_TREE=CLEAN',
    'Bootstrap-Nsis.ps1',
    '.tools\nsis\nsis-3.13\makensis.exe',
    'PHASE4_INSTALLER_TOOL_SOURCE='
)

foreach ($needle in $requiredBuild)
{
    if (-not $build.Contains($needle))
    {
        throw "Installer build source contract is missing: $needle"
    }
}

$requiredBootstrap = @(
    'https://sourceforge.net/projects/nsis/files/NSIS%203/3.13/nsis-3.13.zip/download',
    'BA63DFFC4410EE89193E1CB5A41989991BD77C61068DA17E3156D136B7B0B3D8',
    'Invoke-WebRequest',
    'Get-FileHash',
    'Expand-Archive',
    'nsis-3.13',
    'makensis.exe',
    '^(?i:v?3\.13)("throw 'Release stage manifest does not match the owner-validated 0.39.0 staging identity.'") -or
    $helper.Contains("throw 'Release manifest does not match the owner-validated 0.39.0 staging identity.'"))
{
    throw 'Installer must not require a non-reproducible whole-manifest SHA; immutable files and semantics are pinned independently.'
}

if ($combined -match '(?i)regsvr32|DllRegisterServer|DllUnregisterServer')
{
    throw 'Installer source must not use self-registration.'
}

if ($nsis.Contains('/REBOOTOK'))
{
    throw 'Installer source must not schedule normal payload replacement at reboot.'
}

if ($helper -match 'Remove-Item\s+[^\r\n]*HKCU')
{
    throw 'Installer helper contains an HKCU removal path.'
}

'PHASE4_SELFREG_ABSENT=PASS'
'PHASE4_REGISTRATION_AUDIT_REUSE_SOURCE=PASS'
'PHASE4_REGISTRATION_OWNERSHIP_SOURCE=PASS'
'PHASE4_REGISTRY_AUTHORING_SOURCE=PASS'
'PHASE4_REGISTRY64_ONLY_SOURCE=PASS'
'PHASE4_ACTIVE_RUNTIME_GUARD_SOURCE=PASS'
'PHASE4_LEGACY_ACTIVE_MODULE_GUARD_SOURCE=PASS'
'PHASE4_UPGRADE_ROLLBACK_SOURCE=PASS'
'PHASE4_INJECTED_FAILURE_HOOK_SOURCE=PASS'
'PHASE4_UNINSTALLER_IDENTITY_SOURCE=PASS'
'PHASE4_BACKEND_DETECTION_SOURCE=PASS'
'PHASE4_USER_STATE_PRESERVATION_SOURCE=PASS'
'PHASE4_RELEASE_STAGE_TOOL_PIN_SOURCE=PASS'
'PHASE4_FULL_PAYLOAD_PIN_SOURCE=PASS'
'PHASE4_REPRODUCIBLE_MANIFEST_POLICY_SOURCE=PASS'
'PHASE4_NSIS_BOOTSTRAP_PIN_SOURCE=PASS'
'PHASE4_INSTALLER_SOURCE_GATES=PASS'
,
    'NSIS_BOOTSTRAP=PASS'
)

foreach ($needle in $requiredBootstrap)
{
    if (-not $bootstrap.Contains($needle))
    {
        throw "NSIS bootstrap source contract is missing: $needle"
    }
}

if ($build.Contains("throw 'Release stage manifest does not match the owner-validated 0.39.0 staging identity.'") -or
    $helper.Contains("throw 'Release manifest does not match the owner-validated 0.39.0 staging identity.'"))
{
    throw 'Installer must not require a non-reproducible whole-manifest SHA; immutable files and semantics are pinned independently.'
}

if ($combined -match '(?i)regsvr32|DllRegisterServer|DllUnregisterServer')
{
    throw 'Installer source must not use self-registration.'
}

if ($nsis.Contains('/REBOOTOK'))
{
    throw 'Installer source must not schedule normal payload replacement at reboot.'
}

if ($helper -match 'Remove-Item\s+[^\r\n]*HKCU')
{
    throw 'Installer helper contains an HKCU removal path.'
}

'PHASE4_SELFREG_ABSENT=PASS'
'PHASE4_REGISTRATION_AUDIT_REUSE_SOURCE=PASS'
'PHASE4_REGISTRATION_OWNERSHIP_SOURCE=PASS'
'PHASE4_REGISTRY_AUTHORING_SOURCE=PASS'
'PHASE4_REGISTRY64_ONLY_SOURCE=PASS'
'PHASE4_ACTIVE_RUNTIME_GUARD_SOURCE=PASS'
'PHASE4_LEGACY_ACTIVE_MODULE_GUARD_SOURCE=PASS'
'PHASE4_UPGRADE_ROLLBACK_SOURCE=PASS'
'PHASE4_INJECTED_FAILURE_HOOK_SOURCE=PASS'
'PHASE4_UNINSTALLER_IDENTITY_SOURCE=PASS'
'PHASE4_BACKEND_DETECTION_SOURCE=PASS'
'PHASE4_USER_STATE_PRESERVATION_SOURCE=PASS'
'PHASE4_RELEASE_STAGE_TOOL_PIN_SOURCE=PASS'
'PHASE4_FULL_PAYLOAD_PIN_SOURCE=PASS'
'PHASE4_REPRODUCIBLE_MANIFEST_POLICY_SOURCE=PASS'
'PHASE4_INSTALLER_SOURCE_GATES=PASS'
