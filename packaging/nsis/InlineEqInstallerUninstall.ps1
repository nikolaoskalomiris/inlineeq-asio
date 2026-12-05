function Invoke-UninstallTransaction {
    $installRoot = Normalize-FullPath $InstallDirectory
    if (-not (Test-Path -LiteralPath $installRoot -PathType Container))
    {
        Throw-InstallerFailure -Code 80 -Message "Install directory is missing: $installRoot"
    }

    $rollbackRoot = $installRoot + '.__rollback'
    if (Test-Path -LiteralPath $rollbackRoot)
    {
        Throw-InstallerFailure -Code 80 -Message "A previous rollback directory exists and requires manual inspection before uninstall: $rollbackRoot"
    }

    $classification = Get-RegistrationClassification -InstallRoot $installRoot
    Write-InstallerLog ('REGISTRATION_CLASSIFICATION=' + $classification.Classification)
    if ($classification.Classification -ne 'InstalledRelease')
    {
        Throw-InstallerFailure -Code 80 -Message ('Uninstall requires a recognized installed release. Current state: ' + $classification.Classification + ' ' + $classification.Reason)
    }

    Assert-RegisteredProxyModuleNotLoaded -DllPath $classification.State64.InprocServer32
    Assert-InstallerExecutablesClosed -Root $installRoot

    $installedVersion = Get-InstalledVersion -Root $installRoot
    # The generated uninstaller embeds the exact v1.0.0 payload ledger that its
    # setup packaged. Use that immutable ledger for destructive ownership
    # decisions so a missing/corrupt installed manifest cannot prevent
    # uninstall. Unknown paths are never moved or deleted.
    Write-InstallerLog ('UNINSTALL_PRODUCT_VERSION=' + $installedVersion)
    Write-InstallerLog 'UNINSTALL_OWNERSHIP_LEDGER=EMBEDDED_V100'
    Assert-InstalledUninstallerIdentity -Root $installRoot

    $tombstone = $installRoot + '.__uninstall'
    if (Test-Path -LiteralPath $tombstone)
    {
        Throw-InstallerFailure -Code 80 -Message "Uninstall tombstone already exists and requires manual inspection: $tombstone"
    }

    $userStateBefore = Get-UserStateFingerprint
    $registrySnapshots = Get-RegistrySnapshots
    $shortcutPath = Get-ShortcutPath
    $desktopShortcutPath = Get-DesktopShortcutPath
    $shortcutExistedBefore = Test-Path -LiteralPath $shortcutPath -PathType Leaf
    $desktopShortcutExistedBefore = Test-Path -LiteralPath $desktopShortcutPath -PathType Leaf
    $moved = New-Object 'System.Collections.Generic.List[object]'
    $machineMutationStarted = $false

    try
    {
        New-Item -ItemType Directory -Path $tombstone -Force | Out-Null

        # The release manifest is installer-owned but cannot include its own
        # hash in manifest.files. Move it explicitly so successful uninstall
        # leaves only the generated uninstaller for NSIS to delete afterward.
        $manifestSource = Join-Path $installRoot 'InlineEqReleaseManifest.json'
        if (Test-Path -LiteralPath $manifestSource -PathType Leaf)
        {
            $manifestDestination = Join-Path $tombstone 'InlineEqReleaseManifest.json'
            Move-Item -LiteralPath $manifestSource -Destination $manifestDestination -ErrorAction Stop
            $moved.Add([pscustomobject]@{
                Source = $manifestSource
                Destination = $manifestDestination
            })
            Write-InstallerLog 'UNINSTALL_MANIFEST_OWNERSHIP_MOVE=PASS'
        }
        else
        {
            Write-InstallerLog 'UNINSTALL_MANIFEST_OWNERSHIP_MOVE=MISSING_REPAIRABLE'
        }

        foreach ($relative in @($expectedPinnedPayload.Keys))
        {
            $source = Resolve-ContainedPath -Root $installRoot -RelativePath $relative
            if (-not (Test-Path -LiteralPath $source -PathType Leaf))
            {
                continue
            }

            $destination = Resolve-ContainedPath -Root $tombstone -RelativePath $relative
            $destinationDirectory = Split-Path -Parent $destination
            if (-not (Test-Path -LiteralPath $destinationDirectory -PathType Container))
            {
                New-Item -ItemType Directory -Path $destinationDirectory -Force | Out-Null
            }

            Move-Item -LiteralPath $source -Destination $destination -ErrorAction Stop
            $moved.Add([pscustomobject]@{ Source = $source; Destination = $destination })
        }

        $machineMutationStarted = $true
        Remove-CanonicalMachineState
        Remove-ControlPanelShortcut
        Assert-RegistrationAbsent

        if ((Get-UserStateFingerprint) -ne $userStateBefore)
        {
            Throw-InstallerFailure -Code 80 -Message 'HKCU InlineEQ user state changed during uninstall transaction.'
        }

        # Machine state is now clean and user state is preserved. Tombstone
        # deletion is post-commit cleanup and is deliberately outside rollback.
        $machineMutationStarted = $false
        $moved.Clear()

        try
        {
            Remove-Item -LiteralPath $tombstone -Recurse -Force -ErrorAction Stop
            Write-InstallerLog 'PHASE4_UNINSTALL_TOMBSTONE_CLEANUP=PASS'
        }
        catch
        {
            Write-InstallerLog ('PHASE4_UNINSTALL_TOMBSTONE_CLEANUP=STALE path=' + $tombstone + ' message=' + $_.Exception.Message)
            Write-Output ('PHASE4_UNINSTALL_TOMBSTONE_CLEANUP=STALE path=' + $tombstone)
        }

        Write-InstallerLog 'PHASE4_UNINSTALL_TRANSACTION=PASS'
    }
    catch
    {
        $original = $_
        try
        {
            for ($i = $moved.Count - 1; $i -ge 0; --$i)
            {
                $item = $moved[$i]
                if (Test-Path -LiteralPath $item.Destination -PathType Leaf)
                {
                    $directory = Split-Path -Parent $item.Source
                    if (-not (Test-Path -LiteralPath $directory -PathType Container))
                    {
                        New-Item -ItemType Directory -Path $directory -Force | Out-Null
                    }
                    Move-Item -LiteralPath $item.Destination -Destination $item.Source -ErrorAction Stop
                }
            }

            Remove-Item -LiteralPath $tombstone -Recurse -Force -ErrorAction SilentlyContinue

            if ($machineMutationStarted)
            {
                Restore-RegistrySnapshots -Snapshots $registrySnapshots
            }

            Remove-ControlPanelShortcut
            if (Test-Path -LiteralPath $installRoot -PathType Container)
            {
                if ($shortcutExistedBefore)
                {
                    Write-StartMenuShortcut -Root $installRoot
                }
                if ($desktopShortcutExistedBefore)
                {
                    Write-DesktopShortcut -Root $installRoot
                }
            }

            if ((Get-UserStateFingerprint) -ne $userStateBefore)
            {
                throw 'HKCU InlineEQ user state changed during uninstall rollback.'
            }

            Write-InstallerLog 'PHASE4_UNINSTALL_ROLLBACK=PASS'
        }
        catch
        {
            $script:ExitCode = 70
            Write-InstallerLog ('UNINSTALL_ROLLBACK_FAILED message=' + $_.Exception.Message)
            throw "Uninstall failed and rollback was incomplete. Original failure: $($original.Exception.Message). Rollback failure: $($_.Exception.Message)"
        }

        if ($script:ExitCode -eq 1)
        {
            $script:ExitCode = 80
        }
        throw $original
    }
}
