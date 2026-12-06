# -*- coding: utf-8 -*-

!ifndef PRODUCT_VERSION
  !error "PRODUCT_VERSION define is required"
!endif
!ifndef VERSION_QUAD
  !error "VERSION_QUAD define is required"
!endif
!ifndef PUBLISHER
  !error "PUBLISHER define is required"
!endif
!ifndef STAGE_DIR
  !error "STAGE_DIR define is required"
!endif
!ifndef OUTPUT_DIR
  !error "OUTPUT_DIR define is required"
!endif
!ifndef ICON_FILE
  !error "ICON_FILE define is required"
!endif
!ifndef TRANSACTION_HELPER
  !error "TRANSACTION_HELPER define is required"
!endif
!ifndef REGISTRATION_AUDIT
  !error "REGISTRATION_AUDIT define is required"
!endif
!ifndef TRANSACTION_SUPPORT_DIR
  !error "TRANSACTION_SUPPORT_DIR define is required"
!endif

Unicode true

!include "MUI2.nsh"
!include "LogicLib.nsh"
!include "nsDialogs.nsh"
!include "x64.nsh"

!define PRODUCT_NAME "InlineEQ ASIO"
!define INSTALL_DIR "$PROGRAMFILES64\InlineEQ ASIO"

Name "${PRODUCT_NAME}"
OutFile "${OUTPUT_DIR}\InlineEQ-ASIO-Setup-${PRODUCT_VERSION}-x64.exe"
InstallDir "${INSTALL_DIR}"
RequestExecutionLevel admin
SetCompressor /SOLID lzma
ShowInstDetails show
ShowUninstDetails show
BrandingText "InlineEQ ASIO"

Icon "${ICON_FILE}"
UninstallIcon "${ICON_FILE}"

VIProductVersion "${VERSION_QUAD}"
VIAddVersionKey /LANG=1033 "ProductName" "${PRODUCT_NAME}"
VIAddVersionKey /LANG=1033 "ProductVersion" "${PRODUCT_VERSION}"
VIAddVersionKey /LANG=1033 "CompanyName" "${PUBLISHER}"
VIAddVersionKey /LANG=1033 "FileDescription" "InlineEQ ASIO Setup"
VIAddVersionKey /LANG=1033 "FileVersion" "${PRODUCT_VERSION}"
VIAddVersionKey /LANG=1033 "LegalCopyright" "GPL-3.0-or-later project distribution"

!define MUI_ABORTWARNING
!define MUI_ICON "${ICON_FILE}"
!define MUI_UNICON "${ICON_FILE}"
!define MUI_FINISHPAGE_RUN "$INSTDIR\InlineEqControlPanel.exe"
!define MUI_FINISHPAGE_RUN_TEXT "Open InlineEQ Control Panel"
!define MUI_WELCOMEPAGE_TEXT "Setup installs InlineEQ ASIO ${PRODUCT_VERSION}.$\r$\n$\r$\nBefore continuing, close Voicemeeter, DAWs, media players, and any application currently using ASIO. Existing InlineEQ user settings, including the last applied preset, are preserved during install/upgrade.$\r$\n$\r$\nAfter changing the selected ASIO backend in InlineEQ Control Panel, fully close and restart the ASIO host before streaming."
!define MUI_FINISHPAGE_TEXT "InlineEQ ASIO ${PRODUCT_VERSION} is installed.$\r$\n$\r$\nExisting InlineEQ user settings and the last applied preset were preserved. If you change the selected ASIO backend, fully close and restart the ASIO host before streaming."

!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_LICENSE "${STAGE_DIR}\LICENSE.txt"
Page custom ShortcutOptionsCreate ShortcutOptionsLeave
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES

!insertmacro MUI_LANGUAGE "English"

!macro EmbedTransactionSources
    File /oname=InlineEqPayloadLedger.json "${STAGE_DIR}\InlineEqReleaseManifest.json"
    File /oname=InlineEqInstallerTransaction.ps1 "${TRANSACTION_HELPER}"
    File /oname=InlineEqInstallerCommon.ps1 "${TRANSACTION_SUPPORT_DIR}\InlineEqInstallerCommon.ps1"
    File /oname=InlineEqInstallerRegistry.ps1 "${TRANSACTION_SUPPORT_DIR}\InlineEqInstallerRegistry.ps1"
    File /oname=InlineEqInstallerClassification.ps1 "${TRANSACTION_SUPPORT_DIR}\InlineEqInstallerClassification.ps1"
    File /oname=InlineEqInstallerPayload.ps1 "${TRANSACTION_SUPPORT_DIR}\InlineEqInstallerPayload.ps1"
    File /oname=InlineEqInstallerMachineState.ps1 "${TRANSACTION_SUPPORT_DIR}\InlineEqInstallerMachineState.ps1"
    File /oname=InlineEqInstallerInstall.ps1 "${TRANSACTION_SUPPORT_DIR}\InlineEqInstallerInstall.ps1"
    File /oname=InlineEqInstallerUninstall.ps1 "${TRANSACTION_SUPPORT_DIR}\InlineEqInstallerUninstall.ps1"
    File /oname=Audit-InlineEqRegistration.ps1 "${REGISTRATION_AUDIT}"
!macroend


Var StageDir
Var TxnDir
Var TransactionExit
Var TransactionOutput
Var PowerShellExe
Var StartMenuShortcutCheckbox
Var DesktopShortcutCheckbox
Var CreateStartMenuShortcut
Var CreateDesktopShortcut

Function ShortcutOptionsCreate
    !insertmacro MUI_HEADER_TEXT "Control Panel shortcuts" "Choose where setup should create InlineEQ Control Panel shortcuts."

    nsDialogs::Create 1018
    Pop $0
    ${If} $0 == error
        Abort
    ${EndIf}

    ${NSD_CreateLabel} 0 0 100% 24u "Both shortcuts are selected by default. Clear either option if you do not want that shortcut."
    Pop $0

    ${NSD_CreateCheckbox} 0 34u 100% 12u "Create Start Menu shortcut for InlineEQ Control Panel"
    Pop $StartMenuShortcutCheckbox
    ${If} $CreateStartMenuShortcut == "1"
        ${NSD_SetState} $StartMenuShortcutCheckbox ${BST_CHECKED}
    ${Else}
        ${NSD_SetState} $StartMenuShortcutCheckbox ${BST_UNCHECKED}
    ${EndIf}

    ${NSD_CreateCheckbox} 0 56u 100% 12u "Create Desktop shortcut for InlineEQ Control Panel"
    Pop $DesktopShortcutCheckbox
    ${If} $CreateDesktopShortcut == "1"
        ${NSD_SetState} $DesktopShortcutCheckbox ${BST_CHECKED}
    ${Else}
        ${NSD_SetState} $DesktopShortcutCheckbox ${BST_UNCHECKED}
    ${EndIf}

    nsDialogs::Show
FunctionEnd

Function ShortcutOptionsLeave
    ${NSD_GetState} $StartMenuShortcutCheckbox $0
    ${If} $0 == ${BST_CHECKED}
        StrCpy $CreateStartMenuShortcut "1"
    ${Else}
        StrCpy $CreateStartMenuShortcut "0"
    ${EndIf}

    ${NSD_GetState} $DesktopShortcutCheckbox $0
    ${If} $0 == ${BST_CHECKED}
        StrCpy $CreateDesktopShortcut "1"
    ${Else}
        StrCpy $CreateDesktopShortcut "0"
    ${EndIf}
FunctionEnd

Function .onInit
    ${IfNot} ${IsNativeAMD64}
        MessageBox MB_OK|MB_ICONSTOP "InlineEQ ASIO ${PRODUCT_VERSION} requires native AMD64/x64 Windows." /SD IDOK
        SetErrorLevel 10
        Quit
    ${EndIf}

    ${If} ${IsWow64}
        StrCpy $PowerShellExe "$WINDIR\Sysnative\WindowsPowerShell\v1.0\powershell.exe"
    ${Else}
        StrCpy $PowerShellExe "$WINDIR\System32\WindowsPowerShell\v1.0\powershell.exe"
    ${EndIf}
    IfFileExists "$PowerShellExe" +3 0
        SetErrorLevel 10
        Quit

    StrCpy $INSTDIR "${INSTALL_DIR}"
    StrCpy $CreateStartMenuShortcut "1"
    StrCpy $CreateDesktopShortcut "1"
    SetRegView 64
    SetShellVarContext all
FunctionEnd

Function un.onInit
    ${IfNot} ${IsNativeAMD64}
        MessageBox MB_OK|MB_ICONSTOP "InlineEQ ASIO ${PRODUCT_VERSION} requires native AMD64/x64 Windows." /SD IDOK
        SetErrorLevel 10
        Quit
    ${EndIf}

    ${If} ${IsWow64}
        StrCpy $PowerShellExe "$WINDIR\Sysnative\WindowsPowerShell\v1.0\powershell.exe"
    ${Else}
        StrCpy $PowerShellExe "$WINDIR\System32\WindowsPowerShell\v1.0\powershell.exe"
    ${EndIf}
    IfFileExists "$PowerShellExe" +3 0
        SetErrorLevel 10
        Quit

    SetRegView 64
    SetShellVarContext all
FunctionEnd

Section "InlineEQ ASIO" SEC_MAIN
    SectionIn RO

    System::Call 'kernel32::GetCurrentProcessId() i.r0'
    StrCpy $StageDir "$INSTDIR.__stage.$0"

    ; A stale stage contains no committed machine state. Remove it before
    ; extracting the immutable reviewed payload. The transaction helper refuses
    ; to overwrite any stale rollback directory. Keep NSIS's current working
    ; directory outside any tree that cleanup may remove.
    SetOutPath "$PROGRAMFILES64"
    RMDir /r "$StageDir"
    CreateDirectory "$StageDir"
    IfErrors stage_create_failed

    SetOutPath "$StageDir"
    File /oname=InlineEqAsioProxy.dll "${STAGE_DIR}\InlineEqAsioProxy.dll"
    File /oname=InlineEqControlPanel.exe "${STAGE_DIR}\InlineEqControlPanel.exe"
    File /oname=InlineEqBackendPanelLauncher.exe "${STAGE_DIR}\InlineEqBackendPanelLauncher.exe"
    File /oname=InlineEqReleaseManifest.json "${STAGE_DIR}\InlineEqReleaseManifest.json"
    File /oname=LICENSE.txt "${STAGE_DIR}\LICENSE.txt"
    File /oname=THIRD_PARTY_NOTICES.txt "${STAGE_DIR}\THIRD_PARTY_NOTICES.txt"

    CreateDirectory "$StageDir\presets"
    SetOutPath "$StageDir\presets"
    File /oname=InlineEQ-Neutral.json "${STAGE_DIR}\presets\InlineEQ-Neutral.json"
    File /oname=DT770-Oratory1990.json "${STAGE_DIR}\presets\DT770-Oratory1990.json"

    ; The uninstaller is generated by NSIS at install time and is deliberately
    ; outside the immutable release-manifest hash set. The setup EXE hash is
    ; published separately; all immutable staged runtime bytes remain manifest-pinned.
    SetOutPath "$StageDir"
    WriteUninstaller "$StageDir\uninstall.exe"
    IfErrors stage_uninstaller_failed

    ; Elevated transaction sources execute only from an installer-owned
    ; Program Files sibling, not from a per-user temp directory.
    System::Call 'kernel32::GetCurrentProcessId() i.r0'
    StrCpy $TxnDir "$INSTDIR.__txn.$0"
    RMDir /r "$TxnDir"
    CreateDirectory "$TxnDir"
    IfErrors transaction_stage_failed
    SetOutPath "$TxnDir"
    !insertmacro EmbedTransactionSources

    DetailPrint "Verifying staged payload and committing bounded installer transaction..."
    DetailPrint "Shortcut choices: Start Menu=$CreateStartMenuShortcut Desktop=$CreateDesktopShortcut"
    nsExec::ExecToStack '"$PowerShellExe" -NoLogo -NoProfile -NonInteractive -ExecutionPolicy Bypass -File "$TxnDir\InlineEqInstallerTransaction.ps1" -Mode Install -InstallDirectory "$INSTDIR" -StageDirectory "$StageDir" -Version "${PRODUCT_VERSION}" -Publisher "${PUBLISHER}" -RegistrationAuditScript "$TxnDir\Audit-InlineEqRegistration.ps1" -CreateStartMenuShortcut "$CreateStartMenuShortcut" -CreateDesktopShortcut "$CreateDesktopShortcut"'
    Pop $TransactionExit
    Pop $TransactionOutput
    DetailPrint "$TransactionOutput"

    StrCmp $TransactionExit "0" install_success

    SetErrorLevel $TransactionExit
    ; NSIS cannot remove its current working directory. Transaction sources were
    ; extracted with SetOutPath "$TxnDir", so escape before failure cleanup.
    SetOutPath "$PROGRAMFILES64"
    RMDir /r "$StageDir"
    RMDir /r "$TxnDir"

    StrCmp $TransactionExit "30" install_active_asio_blocked install_generic_failure

install_active_asio_blocked:
    IfSilent +2 0
        MessageBox MB_OK|MB_ICONSTOP "InlineEQ ASIO setup detected a registered ASIO driver already loaded by a running application.$\r$\n$\r$\nClose Voicemeeter, DAWs, media players and any other application using ASIO, then run setup again." /SD IDOK
    Quit

install_generic_failure:
    IfSilent +2 0
        MessageBox MB_OK|MB_ICONSTOP "InlineEQ ASIO installation failed. Machine state was left unchanged or rolled back. See the transaction log path in the installer details." /SD IDOK
    Quit

stage_create_failed:
    SetErrorLevel 50
    SetOutPath "$PROGRAMFILES64"
    RMDir /r "$StageDir"
    IfSilent +2 0
        MessageBox MB_OK|MB_ICONSTOP "InlineEQ ASIO could not create its same-volume staging directory." /SD IDOK
    Quit

stage_uninstaller_failed:
    SetErrorLevel 50
    SetOutPath "$PROGRAMFILES64"
    RMDir /r "$StageDir"
    IfSilent +2 0
        MessageBox MB_OK|MB_ICONSTOP "InlineEQ ASIO could not generate the staged uninstaller." /SD IDOK
    Quit

transaction_stage_failed:
    SetErrorLevel 50
    SetOutPath "$PROGRAMFILES64"
    RMDir /r "$StageDir"
    RMDir /r "$TxnDir"
    IfSilent +2 0
        MessageBox MB_OK|MB_ICONSTOP "InlineEQ ASIO could not create its protected transaction directory." /SD IDOK
    Quit

install_success:
    SetOutPath "$INSTDIR"
    IfFileExists "$TxnDir\backend-warning.flag" 0 no_backend_warning
    IfSilent no_backend_warning 0
    MessageBox MB_OK|MB_ICONEXCLAMATION "InlineEQ ASIO installed successfully, but no third-party ASIO backend was detected. Install an ASIO hardware driver and select it in InlineEQ Control Panel before streaming." /SD IDOK
no_backend_warning:
    SetOutPath "$PROGRAMFILES64"
    RMDir /r "$TxnDir"
    SetOutPath "$INSTDIR"
    DetailPrint "PHASE4_INSTALL_TRANSACTION=PASS"
SectionEnd

Section "Uninstall"
    System::Call 'kernel32::GetCurrentProcessId() i.r0'
    StrCpy $TxnDir "$INSTDIR.__txn.$0"
    RMDir /r "$TxnDir"
    CreateDirectory "$TxnDir"
    IfErrors uninstall_transaction_stage_failed
    SetOutPath "$TxnDir"
    !insertmacro EmbedTransactionSources

    DetailPrint "Validating active-runtime guard and removing installer-owned state..."
    nsExec::ExecToStack '"$PowerShellExe" -NoLogo -NoProfile -NonInteractive -ExecutionPolicy Bypass -File "$TxnDir\InlineEqInstallerTransaction.ps1" -Mode Uninstall -InstallDirectory "$INSTDIR" -RegistrationAuditScript "$TxnDir\Audit-InlineEqRegistration.ps1"'
    Pop $TransactionExit
    Pop $TransactionOutput
    DetailPrint "$TransactionOutput"

    StrCmp $TransactionExit "0" uninstall_success

    SetErrorLevel $TransactionExit
    ; The transaction source directory is the current working directory here.
    ; Escape before removal so a blocked uninstall leaves no helper residue.
    SetOutPath "$PROGRAMFILES64"
    RMDir /r "$TxnDir"
    IfSilent +2 0
        MessageBox MB_OK|MB_ICONSTOP "InlineEQ ASIO uninstall was blocked or failed. Installer-owned registration/files were preserved or rolled back. See the transaction log path in the uninstaller details." /SD IDOK
    Quit

uninstall_transaction_stage_failed:
    SetErrorLevel 80
    SetOutPath "$PROGRAMFILES64"
    RMDir /r "$TxnDir"
    IfSilent +2 0
        MessageBox MB_OK|MB_ICONSTOP "InlineEQ ASIO could not create its protected uninstall transaction directory." /SD IDOK
    Quit

uninstall_success:
    SetOutPath "$PROGRAMFILES64"
    RMDir /r "$TxnDir"
    ; The helper has already removed all manifest-owned files and machine
    ; registration. Remove only the generated uninstaller and now-empty owned
    ; directories; unknown Program Files content is deliberately preserved.
    Delete "$INSTDIR\uninstall.exe"
    RMDir "$INSTDIR\presets"
    RMDir "$INSTDIR"

    ; Remove only InlineEQ-owned current-user state. User-exported/imported
    ; preset files live at user-selected paths and are not owned by this cleanup.
    ; Unknown files under %LOCALAPPDATA%\InlineEQ are deliberately preserved.
    SetShellVarContext current
    DeleteRegKey HKCU "Software\InlineEQ ASIO"
    Delete "$LOCALAPPDATA\InlineEQ\CurrentPreset.json"
    RMDir /r "$LOCALAPPDATA\InlineEQ\Staging"
    RMDir "$LOCALAPPDATA\InlineEQ"
    DetailPrint "INLINEEQ_UNINSTALL_MANAGED_USER_STATE=REMOVED"
    SetShellVarContext all

    DetailPrint "PHASE4_UNINSTALL_TRANSACTION=PASS"
SectionEnd
