function Get-AsioMatches {
    param([Parameter(Mandatory=$true)][Microsoft.Win32.RegistryKey]$Base)

    $matches = @()
    $asio = $Base.OpenSubKey('SOFTWARE\ASIO', $false)
    if ($null -eq $asio)
    {
        return $matches
    }

    try
    {
        foreach ($name in $asio.GetSubKeyNames())
        {
            $key = $asio.OpenSubKey($name, $false)
            if ($null -eq $key)
            {
                continue
            }

            try
            {
                $description = [string]$key.GetValue('Description', '')
                $clsid = [string]$key.GetValue('CLSID', '')
                $inlineByName = $name.StartsWith('InlineEQ', [System.StringComparison]::OrdinalIgnoreCase)
                $inlineByDescription = $description.StartsWith('InlineEQ', [System.StringComparison]::OrdinalIgnoreCase)
                $inlineByClsid = [string]::Equals($clsid, $targetClsid, [System.StringComparison]::OrdinalIgnoreCase)

                if ($inlineByName -or $inlineByDescription -or $inlineByClsid)
                {
                    $matches += [pscustomobject]@{
                        Name = [string]$name
                        Description = $description
                        CLSID = $clsid
                    }
                }
            }
            finally
            {
                $key.Dispose()
            }
        }
    }
    finally
    {
        $asio.Dispose()
    }

    return $matches
}

function Get-ThirdPartyAsioBackends {
    $backends = @()
    $lm = Open-LocalMachineBase -View ([Microsoft.Win32.RegistryView]::Registry64)

    try
    {
        $asio = $lm.OpenSubKey('SOFTWARE\ASIO', $false)
        if ($null -eq $asio)
        {
            return $backends
        }

        try
        {
            foreach ($name in $asio.GetSubKeyNames())
            {
                $key = $asio.OpenSubKey($name, $false)
                if ($null -eq $key)
                {
                    continue
                }

                try
                {
                    $description = [string]$key.GetValue('Description', '')
                    $clsid = [string]$key.GetValue('CLSID', '')
                    $isInlineEq =
                        $name.StartsWith('InlineEQ', [System.StringComparison]::OrdinalIgnoreCase) -or
                        $description.StartsWith('InlineEQ', [System.StringComparison]::OrdinalIgnoreCase) -or
                        [string]::Equals($clsid, $targetClsid, [System.StringComparison]::OrdinalIgnoreCase)

                    if ($isInlineEq)
                    {
                        continue
                    }

                    $guid = [Guid]::Empty
                    if ([string]::IsNullOrWhiteSpace($clsid) -or
                        -not [Guid]::TryParse($clsid, [ref]$guid))
                    {
                        continue
                    }

                    $backendInproc = $lm.OpenSubKey(('SOFTWARE\Classes\CLSID\' + $clsid + '\InprocServer32'), $false)
                    if ($null -eq $backendInproc)
                    {
                        continue
                    }

                    try
                    {
                        $backendPath = [string]$backendInproc.GetValue('', '')
                        if ([string]::IsNullOrWhiteSpace($backendPath))
                        {
                            continue
                        }

                        $expandedPath = [Environment]::ExpandEnvironmentVariables($backendPath.Trim('"'))
                        if (-not [System.IO.Path]::IsPathRooted($expandedPath))
                        {
                            continue
                        }

                        $backends += [pscustomobject]@{
                            Name = [string]$name
                            Description = $description
                            CLSID = $clsid
                            InprocServer32 = (Normalize-FullPath $expandedPath)
                        }
                    }
                    finally
                    {
                        $backendInproc.Dispose()
                    }
                }
                finally
                {
                    $key.Dispose()
                }
            }
        }
        finally
        {
            $asio.Dispose()
        }
    }
    finally
    {
        $lm.Dispose()
    }

    return $backends
}

function Assert-ThirdPartyAsioBackendsNotLoaded {
    $backends = @(Get-ThirdPartyAsioBackends)
    if ($backends.Count -eq 0)
    {
        Write-InstallerLog 'THIRD_PARTY_ASIO_ACTIVE_MODULE_SCAN=PASS backendCount=0 inaccessibleProcessCount=0'
        return
    }

    # Keep these collections as native PowerShell arrays. Windows PowerShell
    # 5.1 can throw "Argument types do not match" when an array-expression
    # wraps a Generic.List[object] fetched from a hashtable.
    $paths = @{}
    foreach ($backend in $backends)
    {
        $key = $backend.InprocServer32.ToUpperInvariant()
        if (-not $paths.ContainsKey($key))
        {
            $paths[$key] = @()
        }
        $paths[$key] += $backend
    }

    $active = @()
    $inaccessibleProcessCount = 0

    foreach ($process in (Get-Process -ErrorAction SilentlyContinue))
    {
        $modules = $null
        try
        {
            $modules = $process.Modules
        }
        catch
        {
            ++$inaccessibleProcessCount
            continue
        }

        foreach ($module in $modules)
        {
            $modulePath = ''
            try
            {
                $modulePath = [string]$module.FileName
            }
            catch
            {
                continue
            }

            if ([string]::IsNullOrWhiteSpace($modulePath))
            {
                continue
            }

            $normalized = ''
            try
            {
                $normalized = (Normalize-FullPath $modulePath).ToUpperInvariant()
            }
            catch
            {
                continue
            }

            if (-not $paths.ContainsKey($normalized))
            {
                continue
            }

            foreach ($backend in $paths[$normalized])
            {
                $active += [pscustomobject]@{
                    ProcessName = [string]$process.ProcessName
                    ProcessId = [int]$process.Id
                    BackendName = [string]$backend.Name
                    BackendDescription = [string]$backend.Description
                    BackendPath = [string]$backend.InprocServer32
                }
            }
        }
    }

    if ($active.Count -ne 0)
    {
        foreach ($entry in $active)
        {
            Write-InstallerLog ("THIRD_PARTY_ASIO_ACTIVE_MODULE process={0} pid={1} backend={2} description={3} path={4}" -f $entry.ProcessName, $entry.ProcessId, $entry.BackendName, $entry.BackendDescription, $entry.BackendPath)
        }

        $first = $active[0]
        Throw-InstallerFailure -Code 30 -Message ("A registered ASIO backend is currently loaded by {0} (PID {1}): {2}. Close Voicemeeter, DAWs, media players and any application using ASIO, then run setup again." -f $first.ProcessName, $first.ProcessId, $first.BackendName)
    }

    Write-InstallerLog ("THIRD_PARTY_ASIO_ACTIVE_MODULE_SCAN=PASS backendCount={0} inaccessibleProcessCount={1}" -f $backends.Count, $inaccessibleProcessCount)
}
function Write-BackendDetectionEvidence {
    $lm = Open-LocalMachineBase -View ([Microsoft.Win32.RegistryView]::Registry64)
    $backendCount = 0
    $corruptCount = 0

    try
    {
        $asio = $lm.OpenSubKey('SOFTWARE\ASIO', $false)
        if ($null -ne $asio)
        {
            try
            {
                foreach ($name in $asio.GetSubKeyNames())
                {
                    $key = $asio.OpenSubKey($name, $false)
                    if ($null -eq $key)
                    {
                        continue
                    }

                    try
                    {
                        $description = [string]$key.GetValue('Description', '')
                        $clsid = [string]$key.GetValue('CLSID', '')
                        $isInlineEq =
                            $name.StartsWith('InlineEQ', [System.StringComparison]::OrdinalIgnoreCase) -or
                            $description.StartsWith('InlineEQ', [System.StringComparison]::OrdinalIgnoreCase) -or
                            [string]::Equals($clsid, $targetClsid, [System.StringComparison]::OrdinalIgnoreCase)

                        if ($isInlineEq)
                        {
                            continue
                        }

                        $guid = [Guid]::Empty
                        if ([string]::IsNullOrWhiteSpace($clsid) -or
                            -not [Guid]::TryParse($clsid, [ref]$guid))
                        {
                            ++$corruptCount
                            Write-InstallerLog ("ASIO_BACKEND_REGISTRATION_WARNING key={0} description={1} clsid={2} reason=invalid-clsid" -f $name, $description, $clsid)
                            continue
                        }

                        $backendInproc = $lm.OpenSubKey(('SOFTWARE\Classes\CLSID\' + $clsid + '\InprocServer32'), $false)
                        if ($null -eq $backendInproc)
                        {
                            ++$corruptCount
                            Write-InstallerLog ("ASIO_BACKEND_REGISTRATION_WARNING key={0} description={1} clsid={2} reason=missing-inproc" -f $name, $description, $clsid)
                            continue
                        }

                        try
                        {
                            $backendPath = [string]$backendInproc.GetValue('', '')
                            if ([string]::IsNullOrWhiteSpace($backendPath))
                            {
                                ++$corruptCount
                                Write-InstallerLog ("ASIO_BACKEND_REGISTRATION_WARNING key={0} description={1} clsid={2} reason=empty-inproc" -f $name, $description, $clsid)
                                continue
                            }
                        }
                        finally
                        {
                            $backendInproc.Dispose()
                        }

                        ++$backendCount
                    }
                    finally
                    {
                        $key.Dispose()
                    }
                }
            }
            finally
            {
                $asio.Dispose()
            }
        }
    }
    finally
    {
        $lm.Dispose()
    }

    Write-InstallerLog ("THIRD_PARTY_ASIO_BACKEND_COUNT={0} CORRUPT_COUNT={1}" -f $backendCount, $corruptCount)
    Write-Output ("PHASE4_ASIO_BACKEND_COUNT={0}" -f $backendCount)
    Write-Output ("PHASE4_ASIO_BACKEND_REGISTRATION_WARNINGS={0}" -f $corruptCount)

    if ($backendCount -eq 0)
    {
        Set-Content -LiteralPath (Join-Path $transactionSourceRoot 'backend-warning.flag') -Value 'NO_ASIO_BACKEND' -Encoding ASCII
        Write-Output 'PHASE4_BACKEND_SELECTION_REQUIRED=YES'
    }
    else
    {
        Write-Output 'PHASE4_ASIO_BACKEND_AVAILABLE=YES'
    }
}

function Get-RegistrationViewState {
    param([Parameter(Mandatory=$true)][Microsoft.Win32.RegistryView]$View)

    $lm = Open-LocalMachineBase -View $View
    try
    {
        $matches = @(Get-AsioMatches -Base $lm)
        $class = $lm.OpenSubKey($classPath, $false)
        $classPresent = $null -ne $class
        $classDescription = ''
        $inprocServer = ''
        $threadingModel = ''

        if ($classPresent)
        {
            try
            {
                $classDescription = [string]$class.GetValue('', '')
                $inproc = $class.OpenSubKey('InprocServer32', $false)
                if ($null -ne $inproc)
                {
                    try
                    {
                        $inprocServer = [string]$inproc.GetValue('', '')
                        $threadingModel = [string]$inproc.GetValue('ThreadingModel', '')
                    }
                    finally
                    {
                        $inproc.Dispose()
                    }
                }
            }
            finally
            {
                $class.Dispose()
            }
        }

        return [pscustomobject]@{
            Matches = $matches
            ClassPresent = $classPresent
            ClassDescription = $classDescription
            InprocServer32 = $inprocServer
            ThreadingModel = $threadingModel
        }
    }
    finally
    {
        $lm.Dispose()
    }
}

function Get-FileSha256IfPresent {
    param([string]$Path)

    if ([string]::IsNullOrWhiteSpace($Path) -or
        -not (Test-Path -LiteralPath $Path -PathType Leaf))
    {
        return ''
    }

    return (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash.ToUpperInvariant()
}

function Write-RegistrationEvidence {
    param(
        [Parameter(Mandatory=$true)][string]$ViewName,
        [Parameter(Mandatory=$true)]$State
    )

    Write-InstallerLog ("REGISTRATION_VIEW={0} MATCH_COUNT={1} CLASS_PRESENT={2} INPROC={3} THREADING={4}" -f `
        $ViewName,
        @($State.Matches).Count,
        $State.ClassPresent,
        $State.InprocServer32,
        $State.ThreadingModel)

    foreach ($match in @($State.Matches))
    {
        Write-InstallerLog ("ASIO_MATCH view={0} name={1} description={2} clsid={3}" -f `
            $ViewName, $match.Name, $match.Description, $match.CLSID)
    }

    if (-not [string]::IsNullOrWhiteSpace($State.InprocServer32))
    {
        $hash = Get-FileSha256IfPresent -Path $State.InprocServer32
        Write-InstallerLog ("INPROC_HASH view={0} sha256={1}" -f $ViewName, $hash)
    }
}

function Get-UninstallMetadataState {
    $lm = Open-LocalMachineBase -View ([Microsoft.Win32.RegistryView]::Registry64)
    try
    {
        $key = $lm.OpenSubKey($uninstallKeyPath, $false)
        if ($null -eq $key)
        {
            return [pscustomobject]@{
                Exists = $false
                DisplayName = ''
                DisplayVersion = ''
                Publisher = ''
                InstallLocation = ''
                DisplayIcon = ''
                UninstallString = ''
                QuietUninstallString = ''
            }
        }

        try
        {
            return [pscustomobject]@{
                Exists = $true
                DisplayName = [string]$key.GetValue('DisplayName', '')
                DisplayVersion = [string]$key.GetValue('DisplayVersion', '')
                Publisher = [string]$key.GetValue('Publisher', '')
                InstallLocation = [string]$key.GetValue('InstallLocation', '')
                DisplayIcon = [string]$key.GetValue('DisplayIcon', '')
                UninstallString = [string]$key.GetValue('UninstallString', '')
                QuietUninstallString = [string]$key.GetValue('QuietUninstallString', '')
            }
        }
        finally
        {
            $key.Dispose()
        }
    }
    finally
    {
        $lm.Dispose()
    }
}

function Test-InstalledReleaseUninstallMetadata {
    param(
        [Parameter(Mandatory=$true)]$State,
        [Parameter(Mandatory=$true)][string]$InstallRoot
    )

    if (-not $State.Exists -or
        $State.DisplayName -ne $canonicalName -or
        [string]::IsNullOrWhiteSpace($State.DisplayVersion) -or
        [string]::IsNullOrWhiteSpace($State.Publisher) -or
        [string]::IsNullOrWhiteSpace($State.InstallLocation))
    {
        return $false
    }

    if (-not (Test-PathEqual -Left $State.InstallLocation -Right $InstallRoot))
    {
        return $false
    }

    $expectedUninstaller = Join-Path $InstallRoot 'uninstall.exe'
    $expectedControlPanel = Join-Path $InstallRoot 'InlineEqControlPanel.exe'
    $uninstallCommand = '"' + $expectedUninstaller + '"'
    $quietCommand = $uninstallCommand + ' /S'

    return (
        [string]::Equals($State.DisplayIcon, $expectedControlPanel, [System.StringComparison]::OrdinalIgnoreCase) -and
        [string]::Equals($State.UninstallString, $uninstallCommand, [System.StringComparison]::OrdinalIgnoreCase) -and
        [string]::Equals($State.QuietUninstallString, $quietCommand, [System.StringComparison]::OrdinalIgnoreCase))
}

function Get-RegistrationClassification {
    param([Parameter(Mandatory=$true)][string]$InstallRoot)

    $state64 = Get-RegistrationViewState -View ([Microsoft.Win32.RegistryView]::Registry64)
    $state32 = Get-RegistrationViewState -View ([Microsoft.Win32.RegistryView]::Registry32)
    $arp = Get-UninstallMetadataState
    Write-RegistrationEvidence -ViewName 'Registry64' -State $state64
    Write-RegistrationEvidence -ViewName 'Registry32' -State $state32
    Write-InstallerLog ("ARP_PRESENT={0} ARP_VERSION={1} ARP_INSTALL_LOCATION={2}" -f $arp.Exists, $arp.DisplayVersion, $arp.InstallLocation)

    if (@($state32.Matches).Count -ne 0 -or $state32.ClassPresent)
    {
        return [pscustomobject]@{ Classification = 'Ambiguous'; Reason = 'InlineEQ registration exists in Registry32.'; State64 = $state64; State32 = $state32 }
    }

    $arpOwned =
        Test-InstalledReleaseUninstallMetadata -State $arp -InstallRoot $InstallRoot

    if ($arp.Exists -and -not $arpOwned)
    {
        return [pscustomobject]@{
            Classification = 'Ambiguous'
            Reason = 'InlineEQ uninstall metadata exists but does not coherently own the fixed Program Files release.'
            State64 = $state64
            State32 = $state32
            Arp = $arp
        }
    }

    if ($arpOwned)
    {
        $installedProxy = Join-Path $InstallRoot 'InlineEqAsioProxy.dll'

        if (@($state64.Matches).Count -gt 1)
        {
            return [pscustomobject]@{
                Classification = 'Ambiguous'
                Reason = 'Installed release has duplicate InlineEQ ASIO registrations.'
                State64 = $state64
                State32 = $state32
                Arp = $arp
            }
        }

        if (@($state64.Matches).Count -eq 1)
        {
            $ownedMatch = $state64.Matches[0]
            if ($ownedMatch.Name -ne $canonicalName -or
                -not [string]::Equals($ownedMatch.CLSID, $targetClsid, [System.StringComparison]::OrdinalIgnoreCase))
            {
                return [pscustomobject]@{
                    Classification = 'Ambiguous'
                    Reason = 'Installed release conflicts with a non-canonical InlineEQ ASIO registration.'
                    State64 = $state64
                    State32 = $state32
                    Arp = $arp
                }
            }
        }

        if ($state64.ClassPresent -and
            -not [string]::IsNullOrWhiteSpace($state64.InprocServer32) -and
            -not (Test-PathEqual -Left $state64.InprocServer32 -Right $installedProxy))
        {
            return [pscustomobject]@{
                Classification = 'Ambiguous'
                Reason = 'Installed release CLSID points outside its owned Program Files proxy path.'
                State64 = $state64
                State32 = $state32
                Arp = $arp
            }
        }

        $registrationDrift =
            @($state64.Matches).Count -ne 1 -or
            -not $state64.ClassPresent -or
            $state64.Matches[0].Description -ne $canonicalName -or
            $state64.ClassDescription -ne $canonicalName -or
            [string]::IsNullOrWhiteSpace($state64.InprocServer32) -or
            -not (Test-PathEqual -Left $state64.InprocServer32 -Right $installedProxy) -or
            $state64.ThreadingModel -ne 'Apartment'

        Write-InstallerLog ('INSTALLED_RELEASE_REGISTRATION_DRIFT=' + $registrationDrift)

        return [pscustomobject]@{
            Classification = 'InstalledRelease'
            Reason = ''
            State64 = $state64
            State32 = $state32
            Arp = $arp
            RegistrationDrift = $registrationDrift
        }
    }

    if (@($state64.Matches).Count -eq 0 -and -not $state64.ClassPresent)
    {
        if ($arp.Exists)
        {
            return [pscustomobject]@{ Classification = 'Ambiguous'; Reason = 'InlineEQ uninstall metadata exists without canonical ASIO/COM registration.'; State64 = $state64; State32 = $state32; Arp = $arp }
        }
        return [pscustomobject]@{ Classification = 'Clean'; Reason = ''; State64 = $state64; State32 = $state32; Arp = $arp }
    }

    if (@($state64.Matches).Count -ne 1 -or -not $state64.ClassPresent)
    {
        return [pscustomobject]@{ Classification = 'Ambiguous'; Reason = 'InlineEQ ASIO/COM registration is incomplete or duplicated.'; State64 = $state64; State32 = $state32 }
    }

    $match = $state64.Matches[0]
    if (-not [string]::Equals($match.CLSID, $targetClsid, [System.StringComparison]::OrdinalIgnoreCase))
    {
        return [pscustomobject]@{ Classification = 'Ambiguous'; Reason = 'InlineEQ ASIO entry has an unexpected CLSID.'; State64 = $state64; State32 = $state32 }
    }

    if ($state64.ThreadingModel -ne 'Apartment' -or [string]::IsNullOrWhiteSpace($state64.InprocServer32))
    {
        return [pscustomobject]@{ Classification = 'Ambiguous'; Reason = 'InlineEQ COM registration is incomplete or has a non-Apartment threading model.'; State64 = $state64; State32 = $state32 }
    }

    if ($match.Name -eq $canonicalName)
    {
        if ($match.Description -ne $canonicalName -or $state64.ClassDescription -ne $canonicalName)
        {
            return [pscustomobject]@{ Classification = 'Ambiguous'; Reason = 'Canonical InlineEQ registration has inconsistent descriptions.'; State64 = $state64; State32 = $state32 }
        }

        $installedProxy = Join-Path $InstallRoot 'InlineEqAsioProxy.dll'
        if (Test-PathEqual -Left $state64.InprocServer32 -Right $installedProxy)
        {
            if (-not (Test-InstalledReleaseUninstallMetadata -State $arp -InstallRoot $InstallRoot))
            {
                return [pscustomobject]@{ Classification = 'Ambiguous'; Reason = 'Program Files registration lacks coherent installer-owned uninstall metadata.'; State64 = $state64; State32 = $state32; Arp = $arp }
            }
            return [pscustomobject]@{ Classification = 'InstalledRelease'; Reason = ''; State64 = $state64; State32 = $state32; Arp = $arp }
        }

        if ($arp.Exists)
        {
            return [pscustomobject]@{ Classification = 'Ambiguous'; Reason = 'Manual canonical registration conflicts with existing InlineEQ uninstall metadata.'; State64 = $state64; State32 = $state32; Arp = $arp }
        }

        $hash = Get-FileSha256IfPresent -Path $state64.InprocServer32
        if ($reviewedManualProxyHashes -contains $hash)
        {
            return [pscustomobject]@{ Classification = 'RecognizedManualCanonical'; Reason = ''; State64 = $state64; State32 = $state32; Arp = $arp }
        }

        return [pscustomobject]@{ Classification = 'Ambiguous'; Reason = 'Canonical InlineEQ registration points to an unrecognized development DLL.'; State64 = $state64; State32 = $state32 }
    }

    if ($match.Name -eq $legacyName)
    {
        if ($match.Description -ne $legacyName)
        {
            return [pscustomobject]@{ Classification = 'Ambiguous'; Reason = 'Legacy InlineEQ ASIO entry has an inconsistent description.'; State64 = $state64; State32 = $state32 }
        }

        if ($arp.Exists)
        {
            return [pscustomobject]@{ Classification = 'Ambiguous'; Reason = 'Legacy registration conflicts with existing InlineEQ uninstall metadata.'; State64 = $state64; State32 = $state32; Arp = $arp }
        }

        $hash = Get-FileSha256IfPresent -Path $state64.InprocServer32
        if (($reviewedLegacyProxyHashes -contains $hash) -or ($reviewedManualProxyHashes -contains $hash))
        {
            return [pscustomobject]@{ Classification = 'RecognizedLegacy'; Reason = ''; State64 = $state64; State32 = $state32 }
        }

        return [pscustomobject]@{ Classification = 'Ambiguous'; Reason = 'Legacy InlineEQ registration points to an unrecognized DLL.'; State64 = $state64; State32 = $state32 }
    }

    return [pscustomobject]@{ Classification = 'Ambiguous'; Reason = ('Unexpected InlineEQ ASIO key: ' + $match.Name); State64 = $state64; State32 = $state32 }
}
