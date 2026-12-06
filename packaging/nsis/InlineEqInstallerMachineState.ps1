function Get-RegistrySnapshots {
    $lm = Open-LocalMachineBase -View ([Microsoft.Win32.RegistryView]::Registry64)
    try
    {
        return [pscustomobject]@{
            CanonicalAsio = Get-RegistryTreeSnapshot -Base $lm -Path $canonicalAsioPath
            LegacyAsio = Get-RegistryTreeSnapshot -Base $lm -Path $legacyAsioPath
            Class = Get-RegistryTreeSnapshot -Base $lm -Path $classPath
            Uninstall = Get-RegistryTreeSnapshot -Base $lm -Path $uninstallKeyPath
        }
    }
    finally
    {
        $lm.Dispose()
    }
}

function Restore-RegistrySnapshots {
    param([Parameter(Mandatory=$true)]$Snapshots)

    $lm = Open-LocalMachineBase -View ([Microsoft.Win32.RegistryView]::Registry64)
    try
    {
        Restore-RegistryTreeSnapshot -Base $lm -Path $canonicalAsioPath -Snapshot $Snapshots.CanonicalAsio
        Restore-RegistryTreeSnapshot -Base $lm -Path $legacyAsioPath -Snapshot $Snapshots.LegacyAsio
        Restore-RegistryTreeSnapshot -Base $lm -Path $classPath -Snapshot $Snapshots.Class
        Restore-RegistryTreeSnapshot -Base $lm -Path $uninstallKeyPath -Snapshot $Snapshots.Uninstall
    }
    finally
    {
        $lm.Dispose()
    }
}

function Assert-InstalledUninstallerIdentity {
    param([Parameter(Mandatory=$true)][string]$Root)

    $uninstallerPath = Join-Path $Root 'uninstall.exe'
    if (-not (Test-Path -LiteralPath $uninstallerPath -PathType Leaf))
    {
        Throw-InstallerFailure -Code 40 -Message "Installed uninstaller is missing: $uninstallerPath"
    }

    $expectedHash = ''
    [Int64]$expectedBytes = 0
    $lm = Open-LocalMachineBase -View ([Microsoft.Win32.RegistryView]::Registry64)
    try
    {
        $key = $lm.OpenSubKey($uninstallKeyPath, $false)
        if ($null -ne $key)
        {
            try
            {
                $expectedHash = [string]$key.GetValue('InlineEqUninstallerSha256', '')
                $expectedBytes = [Int64]$key.GetValue('InlineEqUninstallerBytes', 0)
            }
            finally
            {
                $key.Dispose()
            }
        }
    }
    finally
    {
        $lm.Dispose()
    }

    if ([string]::IsNullOrWhiteSpace($expectedHash) -or $expectedBytes -le 0)
    {
        Throw-InstallerFailure -Code 40 -Message 'Installed release does not contain pinned uninstaller identity metadata.'
    }

    $file = Get-Item -LiteralPath $uninstallerPath
    $actualHash = (Get-FileHash -LiteralPath $uninstallerPath -Algorithm SHA256).Hash
    if ($file.Length -ne $expectedBytes -or
        -not [string]::Equals($actualHash, $expectedHash, [System.StringComparison]::OrdinalIgnoreCase))
    {
        Throw-InstallerFailure -Code 40 -Message 'Installed uninstaller bytes do not match installer-owned identity metadata.'
    }

    Write-InstallerLog ("INSTALLED_UNINSTALLER_IDENTITY=VERIFIED bytes={0} sha256={1}" -f $file.Length, $actualHash)
}

function Write-CanonicalMachineState {
    param(
        [Parameter(Mandatory=$true)][string]$Root,
        [Parameter(Mandatory=$true)][string]$ProductVersion,
        [Parameter(Mandatory=$true)][string]$PublisherName
    )

    $lm = Open-LocalMachineBase -View ([Microsoft.Win32.RegistryView]::Registry64)
    try
    {
        Remove-RegistryTreeIfPresent -Base $lm -Path $canonicalAsioPath
        Remove-RegistryTreeIfPresent -Base $lm -Path $legacyAsioPath
        Remove-RegistryTreeIfPresent -Base $lm -Path $classPath
        Remove-RegistryTreeIfPresent -Base $lm -Path $uninstallKeyPath

        $asio = $lm.CreateSubKey($canonicalAsioPath)
        try
        {
            $asio.SetValue('CLSID', $targetClsid, [Microsoft.Win32.RegistryValueKind]::String)
            $asio.SetValue('Description', $canonicalName, [Microsoft.Win32.RegistryValueKind]::String)
        }
        finally
        {
            $asio.Dispose()
        }

        $class = $lm.CreateSubKey($classPath)
        try
        {
            $class.SetValue('', $canonicalName, [Microsoft.Win32.RegistryValueKind]::String)
        }
        finally
        {
            $class.Dispose()
        }

        $inproc = $lm.CreateSubKey($inprocPath)
        try
        {
            $inproc.SetValue('', (Join-Path $Root 'InlineEqAsioProxy.dll'), [Microsoft.Win32.RegistryValueKind]::String)
            $inproc.SetValue('ThreadingModel', 'Apartment', [Microsoft.Win32.RegistryValueKind]::String)
        }
        finally
        {
            $inproc.Dispose()
        }

        $uninstall = $lm.CreateSubKey($uninstallKeyPath)
        try
        {
            $uninstallPath = Join-Path $Root 'uninstall.exe'
            $displayIcon = Join-Path $Root 'InlineEqControlPanel.exe'
            $uninstallerFile = Get-Item -LiteralPath $uninstallPath
            $uninstallerSha256 = (Get-FileHash -LiteralPath $uninstallPath -Algorithm SHA256).Hash
            $estimatedBytes = [Int64]0
            foreach ($file in @(Get-ChildItem -LiteralPath $Root -Recurse -File -Force))
            {
                $estimatedBytes += [Int64]$file.Length
            }
            $estimatedKb = [Math]::Max(1, [int][Math]::Ceiling($estimatedBytes / 1024.0))

            $uninstall.SetValue('DisplayName', $canonicalName, [Microsoft.Win32.RegistryValueKind]::String)
            $uninstall.SetValue('DisplayVersion', $ProductVersion, [Microsoft.Win32.RegistryValueKind]::String)
            $uninstall.SetValue('Publisher', $PublisherName, [Microsoft.Win32.RegistryValueKind]::String)
            $uninstall.SetValue('InstallLocation', $Root, [Microsoft.Win32.RegistryValueKind]::String)
            $uninstall.SetValue('DisplayIcon', $displayIcon, [Microsoft.Win32.RegistryValueKind]::String)
            $uninstall.SetValue('UninstallString', ('"' + $uninstallPath + '"'), [Microsoft.Win32.RegistryValueKind]::String)
            $uninstall.SetValue('QuietUninstallString', ('"' + $uninstallPath + '" /S'), [Microsoft.Win32.RegistryValueKind]::String)
            $uninstall.SetValue('EstimatedSize', $estimatedKb, [Microsoft.Win32.RegistryValueKind]::DWord)
            $uninstall.SetValue('InlineEqUninstallerSha256', $uninstallerSha256, [Microsoft.Win32.RegistryValueKind]::String)
            $uninstall.SetValue('InlineEqUninstallerBytes', [Int64]$uninstallerFile.Length, [Microsoft.Win32.RegistryValueKind]::QWord)
            $uninstall.SetValue('NoModify', 1, [Microsoft.Win32.RegistryValueKind]::DWord)
            $uninstall.SetValue('NoRepair', 1, [Microsoft.Win32.RegistryValueKind]::DWord)
        }
        finally
        {
            $uninstall.Dispose()
        }
    }
    finally
    {
        $lm.Dispose()
    }
}

function Remove-CanonicalMachineState {
    $lm = Open-LocalMachineBase -View ([Microsoft.Win32.RegistryView]::Registry64)
    try
    {
        Remove-RegistryTreeIfPresent -Base $lm -Path $canonicalAsioPath
        Remove-RegistryTreeIfPresent -Base $lm -Path $legacyAsioPath
        Remove-RegistryTreeIfPresent -Base $lm -Path $classPath
        Remove-RegistryTreeIfPresent -Base $lm -Path $uninstallKeyPath
    }
    finally
    {
        $lm.Dispose()
    }
}

function Get-ShortcutPath {
    $commonPrograms = [System.Environment]::GetFolderPath([System.Environment+SpecialFolder]::CommonPrograms)
    return (Join-Path $commonPrograms 'InlineEQ ASIO\InlineEQ Control Panel.lnk')
}

function Get-DesktopShortcutPath {
    $commonDesktop = [System.Environment]::GetFolderPath([System.Environment+SpecialFolder]::CommonDesktopDirectory)
    return (Join-Path $commonDesktop 'InlineEQ Control Panel.lnk')
}

function Test-ControlPanelShortcutTarget {
    param(
        [Parameter(Mandatory=$true)][string]$Root,
        [Parameter(Mandatory=$true)][string]$ShortcutPath
    )

    if (-not (Test-Path -LiteralPath $ShortcutPath -PathType Leaf))
    {
        return $false
    }

    $expectedTarget = Join-Path $Root 'InlineEqControlPanel.exe'
    $shell = New-Object -ComObject WScript.Shell
    try
    {
        $shortcut = $shell.CreateShortcut($ShortcutPath)
        try
        {
            $actualTarget = [string]$shortcut.TargetPath
            if ([string]::IsNullOrWhiteSpace($actualTarget))
            {
                return $false
            }

            return Test-PathEqual -Left $actualTarget -Right $expectedTarget
        }
        finally
        {
            if ($null -ne $shortcut)
            {
                [void][System.Runtime.InteropServices.Marshal]::FinalReleaseComObject($shortcut)
            }
        }
    }
    finally
    {
        [void][System.Runtime.InteropServices.Marshal]::FinalReleaseComObject($shell)
    }
}

function Write-ShortcutFile {
    param(
        [Parameter(Mandatory=$true)][string]$Root,
        [Parameter(Mandatory=$true)][string]$ShortcutPath
    )

    $shortcutDirectory = Split-Path -Parent $ShortcutPath
    if (-not (Test-Path -LiteralPath $shortcutDirectory -PathType Container))
    {
        New-Item -ItemType Directory -Path $shortcutDirectory -Force | Out-Null
    }

    $target = Join-Path $Root 'InlineEqControlPanel.exe'
    $shell = New-Object -ComObject WScript.Shell
    try
    {
        $shortcut = $shell.CreateShortcut($ShortcutPath)
        try
        {
            $shortcut.TargetPath = $target
            $shortcut.WorkingDirectory = $Root
            $shortcut.IconLocation = $target + ',0'
            $shortcut.Save()
        }
        finally
        {
            if ($null -ne $shortcut)
            {
                [void][System.Runtime.InteropServices.Marshal]::FinalReleaseComObject($shortcut)
            }
        }
    }
    finally
    {
        [void][System.Runtime.InteropServices.Marshal]::FinalReleaseComObject($shell)
    }
}

function Write-StartMenuShortcut {
    param([Parameter(Mandatory=$true)][string]$Root)
    Write-ShortcutFile -Root $Root -ShortcutPath (Get-ShortcutPath)
}

function Write-DesktopShortcut {
    param([Parameter(Mandatory=$true)][string]$Root)
    Write-ShortcutFile -Root $Root -ShortcutPath (Get-DesktopShortcutPath)
}

function Write-ControlPanelShortcut {
    param([Parameter(Mandatory=$true)][string]$Root)
    Write-StartMenuShortcut -Root $Root
    Write-DesktopShortcut -Root $Root
}

function Remove-StartMenuShortcut {
    $shortcutPath = Get-ShortcutPath
    Remove-Item -LiteralPath $shortcutPath -Force -ErrorAction SilentlyContinue
    $directory = Split-Path -Parent $shortcutPath
    if (Test-Path -LiteralPath $directory -PathType Container)
    {
        try
        {
            Remove-Item -LiteralPath $directory -Force -ErrorAction Stop
        }
        catch
        {
            # Preserve a non-empty Start Menu directory rather than deleting unrelated entries.
        }
    }
}

function Remove-DesktopShortcut {
    Remove-Item -LiteralPath (Get-DesktopShortcutPath) -Force -ErrorAction SilentlyContinue
}

function Remove-ControlPanelShortcut {
    Remove-StartMenuShortcut
    Remove-DesktopShortcut
}

function Set-ControlPanelShortcutState {
    param(
        [Parameter(Mandatory=$true)][string]$Root,
        [Parameter(Mandatory=$true)][ValidateRange(0, 1)][int]$CreateStartMenuShortcut,
        [Parameter(Mandatory=$true)][ValidateRange(0, 1)][int]$CreateDesktopShortcut
    )

    if ($CreateStartMenuShortcut -eq 1)
    {
        Write-StartMenuShortcut -Root $Root
    }
    else
    {
        Remove-StartMenuShortcut
    }

    if ($CreateDesktopShortcut -eq 1)
    {
        Write-DesktopShortcut -Root $Root
    }
    else
    {
        Remove-DesktopShortcut
    }
}

function Invoke-CanonicalRegistrationAudit {
    param(
        [string]$ExpectedDll = '',
        [switch]$ExpectAbsent
    )

    $auditFailureCode = if ($ExpectAbsent) { 80 } else { 60 }

    if ([string]::IsNullOrWhiteSpace($RegistrationAuditScript) -or
        -not (Test-Path -LiteralPath $RegistrationAuditScript -PathType Leaf))
    {
        Throw-InstallerFailure -Code $auditFailureCode -Message 'Canonical registration audit script is unavailable.'
    }

    $powershellExe = Join-Path $env:SystemRoot 'System32\WindowsPowerShell\v1.0\powershell.exe'
    if (-not (Test-Path -LiteralPath $powershellExe -PathType Leaf))
    {
        Throw-InstallerFailure -Code $auditFailureCode -Message 'Windows PowerShell 5.1 executable is unavailable for the registration audit.'
    }

    $arguments = @(
        '-NoLogo',
        '-NoProfile',
        '-NonInteractive',
        '-ExecutionPolicy', 'Bypass',
        '-File', $RegistrationAuditScript
    )

    if ($ExpectAbsent)
    {
        $arguments += '-ExpectAbsent'
    }
    else
    {
        if ([string]::IsNullOrWhiteSpace($ExpectedDll))
        {
            Throw-InstallerFailure -Code $auditFailureCode -Message 'Expected DLL is required for canonical registration audit.'
        }
        $arguments += @('-ExpectedDll', $ExpectedDll)
    }

    $auditOutput = @(& $powershellExe @arguments 2>&1)
    $auditExitCode = $LASTEXITCODE
    foreach ($line in $auditOutput)
    {
        Write-InstallerLog ('REGISTRATION_AUDIT ' + [string]$line)
    }

    if ($auditExitCode -ne 0)
    {
        Throw-InstallerFailure -Code $auditFailureCode -Message "Canonical registration audit failed with exit code $auditExitCode."
    }

    Write-InstallerLog 'CANONICAL_REGISTRATION_AUDIT=PASS'
}

function Assert-PostflightRegistration {
    param([Parameter(Mandatory=$true)][string]$Root)

    $classification = Get-RegistrationClassification -InstallRoot $Root
    if ($classification.Classification -ne 'InstalledRelease')
    {
        Throw-InstallerFailure -Code 60 -Message ('Postflight registration audit failed: ' + $classification.Classification + ' ' + $classification.Reason)
    }

    Invoke-CanonicalRegistrationAudit -ExpectedDll (Join-Path $Root 'InlineEqAsioProxy.dll')
}

function Assert-RegistrationAbsent {
    $state64 = Get-RegistrationViewState -View ([Microsoft.Win32.RegistryView]::Registry64)
    $state32 = Get-RegistrationViewState -View ([Microsoft.Win32.RegistryView]::Registry32)

    if (@($state64.Matches).Count -ne 0 -or $state64.ClassPresent -or
        @($state32.Matches).Count -ne 0 -or $state32.ClassPresent)
    {
        Throw-InstallerFailure -Code 80 -Message 'InlineEQ registration remains after uninstall mutation.'
    }

    Invoke-CanonicalRegistrationAudit -ExpectAbsent
}

function Invoke-TestFailurePoint {
    param([Parameter(Mandatory=$true)][string]$Point)

    if (-not [string]::IsNullOrWhiteSpace($TestFailPoint) -and
        [string]::Equals($TestFailPoint, $Point, [System.StringComparison]::Ordinal))
    {
        Write-InstallerLog ('TEST_FAILURE_INJECTED=' + $Point)
        Throw-InstallerFailure -Code 62 -Message ('Deterministic installer rollback test failure: ' + $Point)
    }
}
