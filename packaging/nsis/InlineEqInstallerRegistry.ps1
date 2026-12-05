function Open-LocalMachineBase {
    param([Parameter(Mandatory=$true)][Microsoft.Win32.RegistryView]$View)

    return [Microsoft.Win32.RegistryKey]::OpenBaseKey(
        [Microsoft.Win32.RegistryHive]::LocalMachine,
        $View)
}

function Open-CurrentUserBase {
    param([Parameter(Mandatory=$true)][Microsoft.Win32.RegistryView]$View)

    return [Microsoft.Win32.RegistryKey]::OpenBaseKey(
        [Microsoft.Win32.RegistryHive]::CurrentUser,
        $View)
}

function Get-RegistryNode {
    param([Parameter(Mandatory=$true)][Microsoft.Win32.RegistryKey]$Key)

    $values = @()
    foreach ($name in @($Key.GetValueNames() | Sort-Object))
    {
        $values += [pscustomobject]@{
            Name = [string]$name
            Kind = $Key.GetValueKind($name)
            Data = $Key.GetValue(
                $name,
                $null,
                [Microsoft.Win32.RegistryValueOptions]::DoNotExpandEnvironmentNames)
        }
    }

    $children = @()
    foreach ($name in @($Key.GetSubKeyNames() | Sort-Object))
    {
        $child = $Key.OpenSubKey($name, $false)
        if ($null -eq $child)
        {
            continue
        }

        try
        {
            $children += [pscustomobject]@{
                Name = [string]$name
                Node = Get-RegistryNode -Key $child
            }
        }
        finally
        {
            $child.Dispose()
        }
    }

    return [pscustomobject]@{
        Values = $values
        Children = $children
    }
}

function Get-RegistryTreeSnapshot {
    param(
        [Parameter(Mandatory=$true)][Microsoft.Win32.RegistryKey]$Base,
        [Parameter(Mandatory=$true)][string]$Path
    )

    $key = $Base.OpenSubKey($Path, $false)
    if ($null -eq $key)
    {
        return [pscustomobject]@{
            Exists = $false
            Node = $null
        }
    }

    try
    {
        return [pscustomobject]@{
            Exists = $true
            Node = Get-RegistryNode -Key $key
        }
    }
    finally
    {
        $key.Dispose()
    }
}

function Remove-RegistryTreeIfPresent {
    param(
        [Parameter(Mandatory=$true)][Microsoft.Win32.RegistryKey]$Base,
        [Parameter(Mandatory=$true)][string]$Path
    )

    $probe = $Base.OpenSubKey($Path, $false)
    if ($null -eq $probe)
    {
        return
    }

    $probe.Dispose()
    $Base.DeleteSubKeyTree($Path)
}

function Restore-RegistryNode {
    param(
        [Parameter(Mandatory=$true)][Microsoft.Win32.RegistryKey]$Key,
        [Parameter(Mandatory=$true)]$Node
    )

    foreach ($value in @($Node.Values))
    {
        $Key.SetValue($value.Name, $value.Data, $value.Kind)
    }

    foreach ($child in @($Node.Children))
    {
        $childKey = $Key.CreateSubKey($child.Name)
        if ($null -eq $childKey)
        {
            throw "Could not restore registry subkey: $($child.Name)"
        }

        try
        {
            Restore-RegistryNode -Key $childKey -Node $child.Node
        }
        finally
        {
            $childKey.Dispose()
        }
    }
}

function Restore-RegistryTreeSnapshot {
    param(
        [Parameter(Mandatory=$true)][Microsoft.Win32.RegistryKey]$Base,
        [Parameter(Mandatory=$true)][string]$Path,
        [Parameter(Mandatory=$true)]$Snapshot
    )

    Remove-RegistryTreeIfPresent -Base $Base -Path $Path

    if (-not $Snapshot.Exists)
    {
        return
    }

    $key = $Base.CreateSubKey($Path)
    if ($null -eq $key)
    {
        throw "Could not restore registry key: $Path"
    }

    try
    {
        Restore-RegistryNode -Key $key -Node $Snapshot.Node
    }
    finally
    {
        $key.Dispose()
    }
}

function Get-UserStateFingerprint {
    $snapshots = [ordered]@{}

    foreach ($viewName in @('Registry64', 'Registry32'))
    {
        $view =
            if ($viewName -eq 'Registry64')
            {
                [Microsoft.Win32.RegistryView]::Registry64
            }
            else
            {
                [Microsoft.Win32.RegistryView]::Registry32
            }

        $cu = Open-CurrentUserBase -View $view
        try
        {
            $snapshots[$viewName] =
                Get-RegistryTreeSnapshot -Base $cu -Path 'Software\InlineEQ ASIO'
        }
        finally
        {
            $cu.Dispose()
        }
    }

    $localAppData = [System.Environment]::GetFolderPath(
        [System.Environment+SpecialFolder]::LocalApplicationData)
    if ([string]::IsNullOrWhiteSpace($localAppData))
    {
        throw 'Current-user LocalApplicationData path is unavailable.'
    }

    $currentPresetPath = Join-Path $localAppData 'InlineEQ\CurrentPreset.json'
    $currentPreset =
        if (Test-Path -LiteralPath $currentPresetPath -PathType Leaf)
        {
            $file = Get-Item -LiteralPath $currentPresetPath
            [pscustomobject]@{
                Exists = $true
                Bytes = [Int64]$file.Length
                Sha256 = (Get-FileHash -LiteralPath $currentPresetPath -Algorithm SHA256).Hash
            }
        }
        else
        {
            [pscustomobject]@{
                Exists = $false
                Bytes = [Int64]0
                Sha256 = ''
            }
        }

    $fingerprint = [ordered]@{
        Registry = $snapshots
        CurrentPreset = $currentPreset
    }

    return ($fingerprint | ConvertTo-Json -Depth 32 -Compress)
}

function Acquire-BackendTransactionMutex {
    try
    {
        $mutex = New-Object -TypeName System.Threading.Mutex -ArgumentList @($false, $backendMutexName)
        $owned = $false

        try
        {
            $owned = $mutex.WaitOne(0)
        }
        catch [System.Threading.AbandonedMutexException]
        {
            $owned = $true
        }

        if (-not $owned)
        {
            $mutex.Dispose()
            Throw-InstallerFailure -Code 30 -Message 'InlineEQ backend is active. Close ASIO hosts and the hardware panel before continuing.'
        }

        $script:TransactionMutex = $mutex
        $script:TransactionMutexOwned = $true
        Write-InstallerLog 'ACTIVE_RUNTIME_GUARD=ACQUIRED'
    }
    catch
    {
        if ($script:ExitCode -eq 1)
        {
            Throw-InstallerFailure -Code 30 -Message ('Could not acquire InlineEQ backend ownership guard: ' + $_.Exception.Message)
        }
        throw
    }
}

function Release-BackendTransactionMutex {
    if ($null -eq $script:TransactionMutex)
    {
        return
    }

    try
    {
        if ($script:TransactionMutexOwned)
        {
            $script:TransactionMutex.ReleaseMutex()
        }
    }
    finally
    {
        $script:TransactionMutex.Dispose()
        $script:TransactionMutex = $null
        $script:TransactionMutexOwned = $false
    }
}

function Assert-InstallerExecutablesClosed {
    param([Parameter(Mandatory=$true)][string]$Root)

    $targets = @(
        (Normalize-FullPath (Join-Path $Root 'InlineEqControlPanel.exe')),
        (Normalize-FullPath (Join-Path $Root 'InlineEqBackendPanelLauncher.exe'))
    )

    foreach ($process in @(Get-Process -ErrorAction SilentlyContinue))
    {
        $path = $null
        try
        {
            $path = $process.Path
        }
        catch
        {
            continue
        }

        if ([string]::IsNullOrWhiteSpace($path))
        {
            continue
        }

        $normalized = Normalize-FullPath $path
        foreach ($target in $targets)
        {
            if ([string]::Equals($normalized, $target, [System.StringComparison]::OrdinalIgnoreCase))
            {
                Throw-InstallerFailure -Code 31 -Message "Installer-owned executable is running: $target"
            }
        }
    }
}

function Acquire-RegisteredProxyFileGuard {
    param([string]$DllPath)

    if ([string]::IsNullOrWhiteSpace($DllPath))
    {
        return
    }

    $target = Normalize-FullPath $DllPath
    if (-not (Test-Path -LiteralPath $target -PathType Leaf))
    {
        Throw-InstallerFailure -Code 30 -Message "Registered development proxy is missing before migration guard acquisition: $target"
    }

    try
    {
        $script:RegisteredProxyFileGuard = [System.IO.File]::Open(
            $target,
            [System.IO.FileMode]::Open,
            [System.IO.FileAccess]::Read,
            [System.IO.FileShare]::None)
        Write-InstallerLog ('REGISTERED_PROXY_FILE_GUARD=ACQUIRED path=' + $target)
    }
    catch
    {
        Throw-InstallerFailure -Code 30 -Message ('Could not exclusively guard the registered development proxy before migration: ' + $target + '. ' + $_.Exception.Message)
    }
}

function Release-RegisteredProxyFileGuard {
    if ($null -eq $script:RegisteredProxyFileGuard)
    {
        return
    }

    try
    {
        $script:RegisteredProxyFileGuard.Dispose()
    }
    finally
    {
        $script:RegisteredProxyFileGuard = $null
    }
}

function Assert-RegisteredProxyModuleNotLoaded {
    param([string]$DllPath)

    if ([string]::IsNullOrWhiteSpace($DllPath))
    {
        return
    }

    $target = Normalize-FullPath $DllPath
    $inaccessibleProcessCount = 0

    foreach ($process in @(Get-Process -ErrorAction SilentlyContinue))
    {
        $modules = $null
        try
        {
            $modules = @($process.Modules)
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

            if (Test-PathEqual -Left $modulePath -Right $target)
            {
                Throw-InstallerFailure -Code 30 -Message ("Registered InlineEQ proxy is loaded by process {0} (PID {1}): {2}" -f $process.ProcessName, $process.Id, $target)
            }
        }
    }

    Write-InstallerLog ("REGISTERED_PROXY_MODULE_SCAN=PASS inaccessibleProcessCount={0} target={1}" -f $inaccessibleProcessCount, $target)
}
