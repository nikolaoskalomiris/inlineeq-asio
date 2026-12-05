function Invoke-InstallTransaction {
    $installRoot = Normalize-FullPath $InstallDirectory
    if ([string]::IsNullOrWhiteSpace($StageDirectory) -or
        [string]::IsNullOrWhiteSpace($Version) -or
        [string]::IsNullOrWhiteSpace($Publisher))
    {
        Throw-InstallerFailure -Code 50 -Message 'Install transaction requires stage directory, version and publisher.'
    }

    $stageRoot = Normalize-FullPath $StageDirectory
    $stagePrefix = $installRoot + '.__stage.'
    $rollbackRoot = $installRoot + '.__rollback'

    $stageParent = Split-Path -Parent $stageRoot
    $installParent = Split-Path -Parent $installRoot
    $stageLeaf = Split-Path -Leaf $stageRoot
    $installLeaf = Split-Path -Leaf $installRoot
    $expectedLeafPrefix = $installLeaf + '.__stage.'
    $stageSuffix =
        if ($stageLeaf.StartsWith($expectedLeafPrefix, [System.StringComparison]::OrdinalIgnoreCase))
        {
            $stageLeaf.Substring($expectedLeafPrefix.Length)
        }
        else
        {
            ''
        }

    if (-not (Test-PathEqual -Left $stageParent -Right $installParent) -or
        -not $stageRoot.StartsWith($stagePrefix, [System.StringComparison]::OrdinalIgnoreCase) -or
        $stageSuffix -notmatch '^\d+\z')
    {
        Throw-InstallerFailure -Code 50 -Message "Stage directory is not a reviewed process-unique same-parent transaction path: $stageRoot"
    }

    if (-not [string]::Equals(
        [System.IO.Path]::GetPathRoot($stageRoot),
        [System.IO.Path]::GetPathRoot($installRoot),
        [System.StringComparison]::OrdinalIgnoreCase))
    {
        Throw-InstallerFailure -Code 50 -Message 'Stage and install directories are not on the same volume.'
    }
    if (Test-Path -LiteralPath $rollbackRoot)
    {
        Throw-InstallerFailure -Code 40 -Message "A previous rollback directory exists and requires manual inspection: $rollbackRoot"
    }

    $staleUninstallRoot = $installRoot + '.__uninstall'
    if (Test-Path -LiteralPath $staleUninstallRoot)
    {
        Throw-InstallerFailure -Code 40 -Message "A previous uninstall tombstone exists and requires manual inspection: $staleUninstallRoot"
    }

    Write-BackendDetectionEvidence

    $manifest = Read-ReleaseManifest -Root $stageRoot
    Assert-ManifestContract -Manifest $manifest -ExpectedVersion $Version
    Assert-ManifestPayload -Root $stageRoot -Manifest $manifest -AllowGeneratedUninstaller
    Write-InstallerLog 'PHASE4_STAGED_PAYLOAD=VERIFIED'

    $classification = Get-RegistrationClassification -InstallRoot $installRoot
    Write-InstallerLog ('REGISTRATION_CLASSIFICATION=' + $classification.Classification)

    if ($classification.Classification -eq 'Ambiguous')
    {
        Throw-InstallerFailure -Code 40 -Message ('Ambiguous/stale InlineEQ registration: ' + $classification.Reason)
    }

    if ($classification.Classification -eq 'RecognizedManualCanonical' -or
        $classification.Classification -eq 'RecognizedLegacy')
    {
        # Early development binaries predate the backend ownership mutex. Hold
        # an exclusive read handle on their currently registered DLL so no new
        # host can race into that legacy proxy while registration is migrated.
        Acquire-RegisteredProxyFileGuard -DllPath $classification.State64.InprocServer32
    }

    if ($classification.Classification -ne 'Clean')
    {
        Assert-RegisteredProxyModuleNotLoaded -DllPath $classification.State64.InprocServer32
    }

    if ($classification.Classification -eq 'InstalledRelease')
    {
        if (-not (Test-Path -LiteralPath $installRoot -PathType Container))
        {
            Throw-InstallerFailure -Code 40 -Message 'Canonical installed-release registration exists but the Program Files directory is missing.'
        }

        Assert-InstallerExecutablesClosed -Root $installRoot
        $installedVersion = Get-InstalledVersion -Root $installRoot

        # A Program Files path alone is not sufficient proof of installer
        # ownership. Verify the complete existing manifest-owned payload before
        # allowing repair/upgrade to move it into the rollback snapshot.
        $installedManifest = Read-ReleaseManifest -Root $installRoot
        Assert-ManifestContract -Manifest $installedManifest -ExpectedVersion $installedVersion
        Assert-InstalledOwnershipLayout -Root $installRoot -Manifest $installedManifest
        Write-InstalledPayloadDriftEvidence -Root $installRoot -Manifest $installedManifest
        Write-InstallerLog 'EXISTING_INSTALLED_RELEASE_OWNERSHIP=VERIFIED'

        $comparison = Compare-SemVer -Left $installedVersion -Right $Version
        if ($comparison -gt 0)
        {
            Throw-InstallerFailure -Code 41 -Message "Downgrade is blocked: installed=$installedVersion requested=$Version"
        }
        Write-InstallerLog ("INSTALLED_VERSION={0} REQUESTED_VERSION={1} VERSION_COMPARISON={2}" -f $installedVersion, $Version, $comparison)
    }
    elseif (Test-Path -LiteralPath $installRoot)
    {
        Throw-InstallerFailure -Code 40 -Message "Program Files destination exists without a recognized installed release: $installRoot"
    }

    $shortcutPath = Get-ShortcutPath
    $shortcutExistedBefore = Test-Path -LiteralPath $shortcutPath -PathType Leaf
    if ($shortcutExistedBefore -and
        $classification.Classification -ne 'InstalledRelease')
    {
        Throw-InstallerFailure -Code 40 -Message "Start Menu shortcut already exists without a recognized installed release: $shortcutPath"
    }

    $userStateBefore = Get-UserStateFingerprint
    $registrySnapshots = Get-RegistrySnapshots
    $oldMoved = $false
    $newMoved = $false
    $mutationStarted = $false

    try
    {
        $mutationStarted = $true

        if ($classification.Classification -eq 'InstalledRelease')
        {
            Move-Item -LiteralPath $installRoot -Destination $rollbackRoot -ErrorAction Stop
            $oldMoved = $true
            Write-InstallerLog ('ROLLBACK_DIRECTORY=' + $rollbackRoot)
        }

        Move-Item -LiteralPath $stageRoot -Destination $installRoot -ErrorAction Stop
        $newMoved = $true
        Invoke-TestFailurePoint -Point 'AfterPayloadMove'

        Write-CanonicalMachineState -Root $installRoot -ProductVersion $Version -PublisherName $Publisher
        Invoke-TestFailurePoint -Point 'AfterRegistry'
        Write-ControlPanelShortcut -Root $installRoot
        Invoke-TestFailurePoint -Point 'AfterShortcut'

        $liveManifest = Read-ReleaseManifest -Root $installRoot
        Assert-ManifestContract -Manifest $liveManifest -ExpectedVersion $Version
        Assert-ManifestPayload -Root $installRoot -Manifest $liveManifest -AllowGeneratedUninstaller
        Assert-PostflightRegistration -Root $installRoot

        $userStateAfter = Get-UserStateFingerprint
        if ($userStateBefore -ne $userStateAfter)
        {
            Throw-InstallerFailure -Code 60 -Message 'HKCU InlineEQ user state changed during install transaction.'
        }

        # At this point the new payload, registration and HKCU preservation gates
        # have all passed. Rollback-directory deletion is post-commit cleanup; a
        # deletion failure must never trigger a destructive attempt to roll back
        # from a directory that may already be partly removed.
        $mutationStarted = $false
        $newMoved = $false

        if ($oldMoved)
        {
            try
            {
                Remove-Item -LiteralPath $rollbackRoot -Recurse -Force -ErrorAction Stop
                $oldMoved = $false
                Write-InstallerLog 'PHASE4_ROLLBACK_CLEANUP=PASS'
            }
            catch
            {
                Write-InstallerLog ('PHASE4_ROLLBACK_CLEANUP=STALE path=' + $rollbackRoot + ' message=' + $_.Exception.Message)
                Write-Output ('PHASE4_ROLLBACK_CLEANUP=STALE path=' + $rollbackRoot)
            }
        }
        else
        {
            Write-InstallerLog 'PHASE4_ROLLBACK_CLEANUP=NOT_REQUIRED'
        }

        Write-InstallerLog 'PHASE4_INSTALL_TRANSACTION=PASS'
    }
    catch
    {
        $original = $_
        if ($mutationStarted)
        {
            try
            {
                Write-InstallerLog ('ROLLBACK_BEGIN reason=' + $original.Exception.Message)

                if ($newMoved -and (Test-Path -LiteralPath $installRoot))
                {
                    Remove-Item -LiteralPath $installRoot -Recurse -Force -ErrorAction Stop
                    $newMoved = $false
                }

                if ($oldMoved -and (Test-Path -LiteralPath $rollbackRoot))
                {
                    Move-Item -LiteralPath $rollbackRoot -Destination $installRoot -ErrorAction Stop
                    $oldMoved = $false
                }

                Restore-RegistrySnapshots -Snapshots $registrySnapshots
                Remove-ControlPanelShortcut
                if ($shortcutExistedBefore -and (Test-Path -LiteralPath $installRoot -PathType Container))
                {
                    Write-ControlPanelShortcut -Root $installRoot
                }

                if ((Get-UserStateFingerprint) -ne $userStateBefore)
                {
                    throw 'HKCU InlineEQ user state changed during rollback.'
                }

                Write-InstallerLog 'PHASE4_INSTALL_ROLLBACK=PASS'
            }
            catch
            {
                $script:ExitCode = 70
                Write-InstallerLog ('ROLLBACK_FAILED message=' + $_.Exception.Message)
                throw "Installer commit failed and rollback was incomplete. Original failure: $($original.Exception.Message). Rollback failure: $($_.Exception.Message)"
            }
        }

        if ($script:ExitCode -eq 1)
        {
            $script:ExitCode = 60
        }
        throw $original
    }
}
)
    {
        Throw-InstallerFailure -Code 50 -Message "Stage directory is not a reviewed process-unique same-parent transaction path: $stageRoot"
    }

    if (-not [string]::Equals(
        [System.IO.Path]::GetPathRoot($stageRoot),
        [System.IO.Path]::GetPathRoot($installRoot),
        [System.StringComparison]::OrdinalIgnoreCase))
    {
        Throw-InstallerFailure -Code 50 -Message 'Stage and install directories are not on the same volume.'
    }

    if (Test-Path -LiteralPath $rollbackRoot)
    {
        Throw-InstallerFailure -Code 40 -Message "A previous rollback directory exists and requires manual inspection: $rollbackRoot"
    }

    $staleUninstallRoot = $installRoot + '.__uninstall'
    if (Test-Path -LiteralPath $staleUninstallRoot)
    {
        Throw-InstallerFailure -Code 40 -Message "A previous uninstall tombstone exists and requires manual inspection: $staleUninstallRoot"
    }

    Write-BackendDetectionEvidence

    $manifest = Read-ReleaseManifest -Root $stageRoot
    Assert-ManifestContract -Manifest $manifest -ExpectedVersion $Version
    Assert-ManifestPayload -Root $stageRoot -Manifest $manifest -AllowGeneratedUninstaller
    Write-InstallerLog 'PHASE4_STAGED_PAYLOAD=VERIFIED'

    $classification = Get-RegistrationClassification -InstallRoot $installRoot
    Write-InstallerLog ('REGISTRATION_CLASSIFICATION=' + $classification.Classification)

    if ($classification.Classification -eq 'Ambiguous')
    {
        Throw-InstallerFailure -Code 40 -Message ('Ambiguous/stale InlineEQ registration: ' + $classification.Reason)
    }

    if ($classification.Classification -eq 'RecognizedManualCanonical' -or
        $classification.Classification -eq 'RecognizedLegacy')
    {
        # Early development binaries predate the backend ownership mutex. Hold
        # an exclusive read handle on their currently registered DLL so no new
        # host can race into that legacy proxy while registration is migrated.
        Acquire-RegisteredProxyFileGuard -DllPath $classification.State64.InprocServer32
    }

    if ($classification.Classification -ne 'Clean')
    {
        Assert-RegisteredProxyModuleNotLoaded -DllPath $classification.State64.InprocServer32
    }

    if ($classification.Classification -eq 'InstalledRelease')
    {
        if (-not (Test-Path -LiteralPath $installRoot -PathType Container))
        {
            Throw-InstallerFailure -Code 40 -Message 'Canonical installed-release registration exists but the Program Files directory is missing.'
        }

        Assert-InstallerExecutablesClosed -Root $installRoot
        $installedVersion = Get-InstalledVersion -Root $installRoot

        # A Program Files path alone is not sufficient proof of installer
        # ownership. Verify the complete existing manifest-owned payload before
        # allowing repair/upgrade to move it into the rollback snapshot.
        $installedManifest = Read-ReleaseManifest -Root $installRoot
        Assert-ManifestContract -Manifest $installedManifest -ExpectedVersion $installedVersion
        Assert-InstalledOwnershipLayout -Root $installRoot -Manifest $installedManifest
        Write-InstalledPayloadDriftEvidence -Root $installRoot -Manifest $installedManifest
        Write-InstallerLog 'EXISTING_INSTALLED_RELEASE_OWNERSHIP=VERIFIED'

        $comparison = Compare-SemVer -Left $installedVersion -Right $Version
        if ($comparison -gt 0)
        {
            Throw-InstallerFailure -Code 41 -Message "Downgrade is blocked: installed=$installedVersion requested=$Version"
        }
        Write-InstallerLog ("INSTALLED_VERSION={0} REQUESTED_VERSION={1} VERSION_COMPARISON={2}" -f $installedVersion, $Version, $comparison)
    }
    elseif (Test-Path -LiteralPath $installRoot)
    {
        Throw-InstallerFailure -Code 40 -Message "Program Files destination exists without a recognized installed release: $installRoot"
    }

    $shortcutPath = Get-ShortcutPath
    $shortcutExistedBefore = Test-Path -LiteralPath $shortcutPath -PathType Leaf
    if ($shortcutExistedBefore -and
        $classification.Classification -ne 'InstalledRelease')
    {
        Throw-InstallerFailure -Code 40 -Message "Start Menu shortcut already exists without a recognized installed release: $shortcutPath"
    }

    $userStateBefore = Get-UserStateFingerprint
    $registrySnapshots = Get-RegistrySnapshots
    $oldMoved = $false
    $newMoved = $false
    $mutationStarted = $false

    try
    {
        $mutationStarted = $true

        if ($classification.Classification -eq 'InstalledRelease')
        {
            Move-Item -LiteralPath $installRoot -Destination $rollbackRoot -ErrorAction Stop
            $oldMoved = $true
            Write-InstallerLog ('ROLLBACK_DIRECTORY=' + $rollbackRoot)
        }

        Move-Item -LiteralPath $stageRoot -Destination $installRoot -ErrorAction Stop
        $newMoved = $true
        Invoke-TestFailurePoint -Point 'AfterPayloadMove'

        Write-CanonicalMachineState -Root $installRoot -ProductVersion $Version -PublisherName $Publisher
        Invoke-TestFailurePoint -Point 'AfterRegistry'
        Write-ControlPanelShortcut -Root $installRoot
        Invoke-TestFailurePoint -Point 'AfterShortcut'

        $liveManifest = Read-ReleaseManifest -Root $installRoot
        Assert-ManifestContract -Manifest $liveManifest -ExpectedVersion $Version
        Assert-ManifestPayload -Root $installRoot -Manifest $liveManifest -AllowGeneratedUninstaller
        Assert-PostflightRegistration -Root $installRoot

        $userStateAfter = Get-UserStateFingerprint
        if ($userStateBefore -ne $userStateAfter)
        {
            Throw-InstallerFailure -Code 60 -Message 'HKCU InlineEQ user state changed during install transaction.'
        }

        # At this point the new payload, registration and HKCU preservation gates
        # have all passed. Rollback-directory deletion is post-commit cleanup; a
        # deletion failure must never trigger a destructive attempt to roll back
        # from a directory that may already be partly removed.
        $mutationStarted = $false
        $newMoved = $false

        if ($oldMoved)
        {
            try
            {
                Remove-Item -LiteralPath $rollbackRoot -Recurse -Force -ErrorAction Stop
                $oldMoved = $false
                Write-InstallerLog 'PHASE4_ROLLBACK_CLEANUP=PASS'
            }
            catch
            {
                Write-InstallerLog ('PHASE4_ROLLBACK_CLEANUP=STALE path=' + $rollbackRoot + ' message=' + $_.Exception.Message)
                Write-Output ('PHASE4_ROLLBACK_CLEANUP=STALE path=' + $rollbackRoot)
            }
        }
        else
        {
            Write-InstallerLog 'PHASE4_ROLLBACK_CLEANUP=NOT_REQUIRED'
        }

        Write-InstallerLog 'PHASE4_INSTALL_TRANSACTION=PASS'
    }
    catch
    {
        $original = $_
        if ($mutationStarted)
        {
            try
            {
                Write-InstallerLog ('ROLLBACK_BEGIN reason=' + $original.Exception.Message)

                if ($newMoved -and (Test-Path -LiteralPath $installRoot))
                {
                    Remove-Item -LiteralPath $installRoot -Recurse -Force -ErrorAction Stop
                    $newMoved = $false
                }

                if ($oldMoved -and (Test-Path -LiteralPath $rollbackRoot))
                {
                    Move-Item -LiteralPath $rollbackRoot -Destination $installRoot -ErrorAction Stop
                    $oldMoved = $false
                }

                Restore-RegistrySnapshots -Snapshots $registrySnapshots
                Remove-ControlPanelShortcut
                if ($shortcutExistedBefore -and (Test-Path -LiteralPath $installRoot -PathType Container))
                {
                    Write-ControlPanelShortcut -Root $installRoot
                }

                if ((Get-UserStateFingerprint) -ne $userStateBefore)
                {
                    throw 'HKCU InlineEQ user state changed during rollback.'
                }

                Write-InstallerLog 'PHASE4_INSTALL_ROLLBACK=PASS'
            }
            catch
            {
                $script:ExitCode = 70
                Write-InstallerLog ('ROLLBACK_FAILED message=' + $_.Exception.Message)
                throw "Installer commit failed and rollback was incomplete. Original failure: $($original.Exception.Message). Rollback failure: $($_.Exception.Message)"
            }
        }

        if ($script:ExitCode -eq 1)
        {
            $script:ExitCode = 60
        }
        throw $original
    }
}
