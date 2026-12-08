[CmdletBinding()]
param(
    [string]$NsisScript = (Join-Path (Split-Path -Parent $PSScriptRoot) 'packaging\nsis\InlineEQ-ASIO.nsi'),
    [string]$TransactionHelper = (Join-Path (Split-Path -Parent $PSScriptRoot) 'packaging\nsis\InlineEqInstallerTransaction.ps1'),
    [string]$TransactionSupportDirectory = (Join-Path (Split-Path -Parent $PSScriptRoot) 'packaging\nsis'),
    [string]$RegistrationAudit = (Join-Path (Split-Path -Parent $PSScriptRoot) 'tools\Audit-InlineEqRegistration.ps1'),
    [string]$BuildScript = (Join-Path (Split-Path -Parent $PSScriptRoot) 'tools\Build-InlineEqInstaller.ps1'),
    [string]$NsisBootstrap = (Join-Path (Split-Path -Parent $PSScriptRoot) 'tools\Bootstrap-Nsis.ps1'),
    [string]$CleanBaselinePrep = (Join-Path (Split-Path -Parent $PSScriptRoot) 'tools\Prepare-InlineEqInstallerCleanBaseline.ps1')
)

Set-StrictMode -Version 2.0
$ErrorActionPreference = 'Stop'

foreach ($path in @($NsisScript, $TransactionHelper, $RegistrationAudit, $BuildScript, $NsisBootstrap, $CleanBaselinePrep))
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

$tokens = $null
$errors = $null
[void][System.Management.Automation.Language.Parser]::ParseFile(
    (Resolve-Path $CleanBaselinePrep),
    [ref]$tokens,
    [ref]$errors)

if ($errors.Count -ne 0)
{
    $errors | Format-List *
    throw 'PowerShell parser rejected Prepare-InlineEqInstallerCleanBaseline.ps1.'
}

'PHASE4_CLEAN_BASELINE_PREP_PARSE=PASS'

$nsis = Get-Content -LiteralPath $NsisScript -Raw
$helper = ($transactionSources | ForEach-Object { Get-Content -LiteralPath $_ -Raw }) -join "`n"
$activeAsioClassificationSource = Get-Content -LiteralPath (Join-Path $TransactionSupportDirectory 'InlineEqInstallerClassification.ps1') -Raw
$audit = Get-Content -LiteralPath $RegistrationAudit -Raw
$build = Get-Content -LiteralPath $BuildScript -Raw
$bootstrap = Get-Content -LiteralPath $NsisBootstrap -Raw
$cleanBaseline = Get-Content -LiteralPath $CleanBaselinePrep -Raw
$combined = $nsis + "`n" + $helper + "`n" + $audit + "`n" + $build + "`n" + $bootstrap + "`n" + $cleanBaseline

$requiredNsis = @(
    'RequestExecutionLevel admin',
    'SetRegView 64',
    'SetShellVarContext all',
    '$PROGRAMFILES64\InlineEQ ASIO',
    'InlineEqInstallerTransaction.ps1',
    'InlineEqPayloadLedger.json',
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
    'NSIS cannot remove its current working directory',
    'SetOutPath "$PROGRAMFILES64"',
    'no third-party ASIO backend was detected',
    'DeleteRegKey HKCU "Software\InlineEQ ASIO"',
    'Delete "$LOCALAPPDATA\InlineEQ\CurrentPreset.json"',
    'RMDir /r "$LOCALAPPDATA\InlineEQ\Staging"',
    'RMDir "$LOCALAPPDATA\InlineEQ"',
    'INLINEEQ_UNINSTALL_MANAGED_USER_STATE=REMOVED',
    'install_active_asio_blocked:',
    'setup detected a registered ASIO driver already loaded by a running application',
    'close Voicemeeter',
    'restart the ASIO host',
    'nsDialogs.nsh',
    'Page custom ShortcutOptionsCreate ShortcutOptionsLeave',
    'Create Start Menu shortcut for InlineEQ Control Panel',
    'Create Desktop shortcut for InlineEQ Control Panel',
    'StrCpy $CreateStartMenuShortcut "1"',
    'StrCpy $CreateDesktopShortcut "1"',
    '${NSD_SetState} $StartMenuShortcutCheckbox ${BST_CHECKED}',
    '${NSD_SetState} $DesktopShortcutCheckbox ${BST_CHECKED}',
    '-CreateStartMenuShortcut "$CreateStartMenuShortcut"',
    '-CreateDesktopShortcut "$CreateDesktopShortcut"'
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
    'REPAIR_OWNERSHIP_LEDGER=STAGED_V103',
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
    'Get-ThirdPartyAsioBackends',
    'Assert-ThirdPartyAsioBackendsNotLoaded',
    'THIRD_PARTY_ASIO_ACTIVE_MODULE',
    'A registered ASIO backend is currently loaded by',
    'Get-UninstallMetadataState',
    'Test-InstalledReleaseUninstallMetadata',
    'INSTALLED_RELEASE_REGISTRATION_DRIFT=',
    'Installed release CLSID points outside its owned Program Files proxy path.',
    'UNINSTALL_OWNERSHIP_LEDGER=EMBEDDED_V103',
    'UNINSTALL_MANIFEST_OWNERSHIP_MOVE=PASS',
    'UNINSTALL_MANIFEST_OWNERSHIP_MOVE=MISSING_REPAIRABLE',
    'Program Files registration lacks coherent installer-owned uninstall metadata.',
    'Software\InlineEQ ASIO',
    'LocalApplicationData',
    'InlineEQ\CurrentPreset.json',
    'CurrentPreset = $currentPreset',
    'LICENSE.txt',
    'THIRD_PARTY_NOTICES.txt',
    'Release manifest contains an unreviewed payload path:',
    'recommendationIsSeparateFromSourcePreamp',
    'payloadLedgerSha256',
    'expectedPinnedPayload',
    'Embedded payload ledger',
    'Get-DesktopShortcutPath',
    'CommonDesktopDirectory',
    'Test-ControlPanelShortcutTarget',
    'Write-DesktopShortcut',
    'Remove-DesktopShortcut',
    'Set-ControlPanelShortcutState',
    'CreateStartMenuShortcut = 1',
    'CreateDesktopShortcut = 1',
    'SHORTCUT_SELECTION startMenu=',
    'FINAL_FAILURE_TYPE=',
    'FINAL_FAILURE_POSITION=',
    'FINAL_FAILURE_SCRIPT_STACK='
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
    'dcbe3c0b6a8a8ed908aeaafc7d5945a87a7731df',
    'HEAD:tools/Stage-InlineEqRelease.ps1',
    'PHASE4_RELEASE_STAGE_TOOL_GIT_BLOB=',
    'PHASE4_RELEASE_STAGE_TOOL_IDENTITY_MODE=TRACKED_GIT_BLOB_PLUS_CLEAN_TREE',
    'PHASE4_RELEASE_STAGE_TOOL_IDENTITY=PASS',
    'E57F1C320B8CF8798A7D2FF83A6F9E06A33A03585F6E065FEA97F1D86DB84052',
    '51133C3413A9D1CD65E54728695789ADD0BD2542971BA0D051AF09649119A09A',
    'Release manifest contains an unreviewed payload path:',
    'PHASE4_STAGE_MANIFEST_SHA256=',
    'PHASE4_INSTALLER_SOURCE_TREE=CLEAN',
    'PHASE4_RELEASE_TEXT_GIT_BLOBS=PASS',
    '53d1f3d01864c35841739c55aeba9700657627b7',
    '95b2db32f970902ffc90d744989c1c6af9268c2a',
    'BFDE1FD94C3B17B89FBBFA6321660C8284F631BF126DB1E0A32C897944A842DB',
    '140546CB3F046B7817E9D1279103B4D693A657FB904E207480A47CB77BC3DC11',
    'PHASE4_TEXT_LINE_ENDING_VARIANT=',
    'acceptedTextLineEndingAlternates',
    'PHASE4_V103_SOURCE_COMMIT_MATCH=PASS',
    'PHASE4_V103_BINARY_VERSION=',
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
    'https://github.com/tauri-apps/binary-releases/releases/download/nsis-3.13/nsis-3.13.zip',
    '2363925',
    'BA63DFFC4410EE89193E1CB5A41989991BD77C61068DA17E3156D136B7B0B3D8',
    'Invoke-WebRequest',
    'Get-FileHash',
    'NSIS_BOOTSTRAP_ARCHIVE_BYTES=PASS',
    'Assert-ZipSignature',
    'NSIS_BOOTSTRAP_ZIP_SIGNATURE=PASS',
    'NSIS download is not a ZIP payload.',
    'Expand-Archive',
    'Join-Path $extractRoot (''nsis-'' + $nsisVersion)',
    'Join-Path $candidateRoot ''makensis.exe''',
    'NSIS_BOOTSTRAP_ARCHIVE_LAYOUT=PASS',
    'nsis-3.13',
    'makensis.exe',
    '^(?i:v?3\.13)$',
    'NSIS_BOOTSTRAP=PASS'
)

foreach ($needle in $requiredBootstrap)
{
    if (-not $bootstrap.Contains($needle))
    {
        throw "NSIS bootstrap source contract is missing: $needle"
    }
}

$requiredCleanBaseline = @(
    '123C7D5AED33BC51C5A497AD3A108D28E0FF5D6FF236AD56947696E6AF0362F0',
    'Local\InlineEQBackendInstanceOwner_v1',
    'CLEAN_BASELINE_BACKEND_GUARD=ACQUIRED',
    'CLEAN_BASELINE_PROXY_MODULE_SCAN=PASS',
    'CLEAN_BASELINE_PROXY_FILE_GUARD=ACQUIRED',
    'HKLM64-ASIO-InlineEQ-ASIO.reg',
    'HKLM64-CLSID-InlineEQ-ASIO.reg',
    'PristineUserState',
    'CLEAN_BASELINE_USER_STATE=REMOVED_AND_BACKED_UP',
    'Audit-InlineEqRegistration.ps1',
    '-ExpectAbsent',
    'reg.exe',
    'import $path /reg:64',
    'CLEAN_BASELINE_ROLLBACK=PASS',
    'CLEAN_BASELINE_REGISTRATION_AUDIT=PASS',
    'CLEAN_BASELINE=PASS'
)

foreach ($needle in $requiredCleanBaseline)
{
    if (-not $cleanBaseline.Contains($needle))
    {
        throw "Clean-baseline preparation source contract is missing: $needle"
    }
}

if ($build.Contains("throw 'Release stage manifest does not match the owner-validated 0.39.0 staging identity.'") -or
    $helper.Contains("throw 'Release manifest does not match the owner-validated 0.39.0 staging identity.'"))
{
    throw 'Installer must not require a non-reproducible whole-manifest SHA; immutable files and semantics are pinned independently.'
}

if ($build.Contains('977B4268BFE8446405C96238EC3C12ECC80F3BD6B091D7556C41EA7D81B268D6') -or
    $build.Contains('releaseStageToolFile.Length -ne 11139'))
{
    throw 'Installer build must not pin checkout-sensitive staging-tool bytes; pin the tracked Git blob plus a clean working tree.'
}

if ($combined -match '(?i)regsvr32|DllRegisterServer|DllUnregisterServer')
{
    throw 'Installer source must not use self-registration.'
}

if ($nsis.Contains('/REBOOTOK'))
{
    throw 'Installer source must not schedule normal payload replacement at reboot.'
}

$nsisCleanupPatterns = @(
    'SetOutPath "\$PROGRAMFILES64"\s*RMDir /r "\$StageDir"\s*CreateDirectory "\$StageDir"',
    'SetErrorLevel \$TransactionExit\s*; NSIS cannot remove its current working directory\.[\s\S]*?SetOutPath "\$PROGRAMFILES64"\s*RMDir /r "\$StageDir"\s*RMDir /r "\$TxnDir"',
    'stage_create_failed:\s*SetErrorLevel 50\s*SetOutPath "\$PROGRAMFILES64"\s*RMDir /r "\$StageDir"',
    'stage_uninstaller_failed:\s*SetErrorLevel 50\s*SetOutPath "\$PROGRAMFILES64"\s*RMDir /r "\$StageDir"',
    'transaction_stage_failed:\s*SetErrorLevel 50\s*SetOutPath "\$PROGRAMFILES64"\s*RMDir /r "\$StageDir"\s*RMDir /r "\$TxnDir"',
    'no_backend_warning:\s*SetOutPath "\$PROGRAMFILES64"\s*RMDir /r "\$TxnDir"\s*SetOutPath "\$INSTDIR"',
    'SetErrorLevel \$TransactionExit\s*; The transaction source directory is the current working directory here\.[\s\S]*?SetOutPath "\$PROGRAMFILES64"\s*RMDir /r "\$TxnDir"',
    'uninstall_transaction_stage_failed:\s*SetErrorLevel 80\s*SetOutPath "\$PROGRAMFILES64"\s*RMDir /r "\$TxnDir"',
    'uninstall_success:\s*SetOutPath "\$PROGRAMFILES64"\s*RMDir /r "\$TxnDir"'
)

foreach ($pattern in $nsisCleanupPatterns)
{
    if ($nsis -notmatch $pattern)
    {
        throw "NSIS transaction cleanup source contract is missing safe working-directory escape: $pattern"
    }
}

if ($helper -match 'Remove-Item\s+[^\r\n]*HKCU')
{
    throw 'Installer helper contains an HKCU removal path.'
}

# nsDialogs is also used by the legitimate install-time shortcut-options page.
# Reject only the obsolete uninstall user-state choice itself, not the dialog
# framework used elsewhere by setup.
if ($nsis.Contains('UninstallRemoveUserState') -or
    $nsis.Contains('Remove my InlineEQ settings and local state'))
{
    throw 'Managed InlineEQ current-user state must be removed automatically; the obsolete uninstall checkbox must remain absent.'
}

if ($nsis -match 'RMDir /r "\$LOCALAPPDATA\\InlineEQ"')
{
    throw 'Uninstall must not recursively delete the whole InlineEQ LocalAppData root; unknown/user-added files must remain outside installer ownership.'
}

if ($nsis -notmatch 'uninstall_success:[\s\S]*?DeleteRegKey HKCU "Software\\InlineEQ ASIO"[\s\S]*?Delete "\$LOCALAPPDATA\\InlineEQ\\CurrentPreset\.json"[\s\S]*?RMDir /r "\$LOCALAPPDATA\\InlineEQ\\Staging"[\s\S]*?RMDir "\$LOCALAPPDATA\\InlineEQ"')
{
    throw 'Managed current-user state cleanup must occur only after a successful machine uninstall transaction.'
}

if ($helper -notmatch 'Write-BackendDetectionEvidence\s+Assert-ThirdPartyAsioBackendsNotLoaded\s+\$manifest = Read-ReleaseManifest')
{
    throw 'Install must run the third-party ASIO active-module preflight before staged-payload mutation/classification work.'
}

# This ban is intentionally scoped to the active-ASIO classifier. Other
# transaction code may safely use Generic.List for unrelated rollback journals;
# the PS5.1 defect requires the binder-sensitive collection/array-expression
# pattern in the active backend matcher itself.
if ($activeAsioClassificationSource.Contains("New-Object 'System.Collections.Generic.List[object]'") -or
    $activeAsioClassificationSource.Contains('@($paths[$normalized])'))
{
    throw 'Active-ASIO source reintroduced the Windows PowerShell 5.1 Generic.List array-expression binder hazard.'
}

# Execute the replacement collection pattern in the same Windows PowerShell 5.1
# process that runs this source gate. This is intentionally synthetic: it
# proves the hashtable-of-native-arrays enumeration semantics without requiring
# a live ASIO driver during build.
$asioGuardRegressionPaths = @{}
$asioGuardRegressionBackend = [pscustomobject]@{
    Name = 'Synthetic ASIO'
    InprocServer32 = 'C:\Synthetic\asio64.dll'
}
$asioGuardRegressionKey = $asioGuardRegressionBackend.InprocServer32.ToUpperInvariant()
$asioGuardRegressionPaths[$asioGuardRegressionKey] = @()
$asioGuardRegressionPaths[$asioGuardRegressionKey] += $asioGuardRegressionBackend

$asioGuardRegressionMatches = @()
foreach ($asioGuardRegressionMatch in $asioGuardRegressionPaths[$asioGuardRegressionKey])
{
    $asioGuardRegressionMatches += $asioGuardRegressionMatch
}

if ($asioGuardRegressionMatches.Count -ne 1 -or
    $asioGuardRegressionMatches[0].Name -ne 'Synthetic ASIO')
{
    throw 'Active-ASIO native-array PowerShell 5.1 regression probe failed.'
}

'PHASE4_THIRD_PARTY_ASIO_PS51_COLLECTION_REGRESSION=PASS'
'PHASE4_SELFREG_ABSENT=PASS'
'PHASE4_REGISTRATION_AUDIT_REUSE_SOURCE=PASS'
'PHASE4_REGISTRATION_OWNERSHIP_SOURCE=PASS'
'PHASE4_REGISTRY_AUTHORING_SOURCE=PASS'
'PHASE4_REGISTRY64_ONLY_SOURCE=PASS'
'PHASE4_ACTIVE_RUNTIME_GUARD_SOURCE=PASS'
'PHASE4_TRANSACTION_CLEANUP_CWD_SOURCE=PASS'
'PHASE4_LEGACY_ACTIVE_MODULE_GUARD_SOURCE=PASS'
'PHASE4_UPGRADE_ROLLBACK_SOURCE=PASS'
'PHASE4_INJECTED_FAILURE_HOOK_SOURCE=PASS'
'PHASE4_UNINSTALLER_IDENTITY_SOURCE=PASS'
'PHASE4_BACKEND_DETECTION_SOURCE=PASS'
'PHASE4_THIRD_PARTY_ASIO_ACTIVE_GUARD_SOURCE=PASS'
'PHASE4_THIRD_PARTY_ASIO_PS51_COLLECTION_SOURCE=PASS'
'PHASE4_USER_STATE_PRESERVATION_SOURCE=PASS'
'PHASE4_MANAGED_USER_STATE_CLEANUP_SOURCE=PASS'
'PHASE4_DESKTOP_SHORTCUT_SOURCE=PASS'
'PHASE4_ASIO_HOST_GUIDANCE_SOURCE=PASS'
'PHASE4_RELEASE_STAGE_TOOL_PIN_SOURCE=PASS'
'PHASE4_FULL_PAYLOAD_PIN_SOURCE=PASS'
'PHASE4_EMBEDDED_V103_PAYLOAD_LEDGER_SOURCE=PASS'
'PHASE4_TEXT_LINE_ENDING_PIN_SOURCE=PASS'
'PHASE4_REPRODUCIBLE_MANIFEST_POLICY_SOURCE=PASS'
'PHASE4_NSIS_BOOTSTRAP_PIN_SOURCE=PASS'
'PHASE4_CLEAN_BASELINE_PREP_SOURCE=PASS'
'PHASE4_INSTALLER_SOURCE_GATES=PASS'
