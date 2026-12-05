function Read-ReleaseManifest {
    param([Parameter(Mandatory=$true)][string]$Root)

    $manifestPath = Join-Path $Root 'InlineEqReleaseManifest.json'
    if (-not (Test-Path -LiteralPath $manifestPath -PathType Leaf))
    {
        Throw-InstallerFailure -Code 50 -Message "Release manifest is missing: $manifestPath"
    }

    try
    {
        return (Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json)
    }
    catch
    {
        Throw-InstallerFailure -Code 50 -Message ('Release manifest is invalid JSON: ' + $_.Exception.Message)
    }
}

function Assert-ManifestContract {
    param(
        [Parameter(Mandatory=$true)]$Manifest,
        [Parameter(Mandatory=$true)][string]$ExpectedVersion
    )

    if ([int]$Manifest.schema -ne 1 -or
        [string]$Manifest.productName -ne $canonicalName -or
        [string]$Manifest.productVersion -ne $ExpectedVersion -or
        [string]$Manifest.architecture -ne 'x64' -or
        [string]$Manifest.canonicalAsioName -ne $canonicalName -or
        -not [string]::Equals([string]$Manifest.proxyClsid, $targetClsid, [System.StringComparison]::OrdinalIgnoreCase))
    {
        Throw-InstallerFailure -Code 50 -Message 'Release manifest identity does not match the requested InlineEQ release.'
    }

    if ([string]$Manifest.releaseRuntime.version -ne 'v0.39' -or
        [string]$Manifest.releaseRuntime.sourceBuildCommit -ne '87973f4b975cc03bb9bda67118e4128e04d6c94e' -or
        -not [string]::Equals(
            [string]$Manifest.releaseRuntime.acceptedSourceSha256,
            '123C7D5AED33BC51C5A497AD3A108D28E0FF5D6FF236AD56947696E6AF0362F0',
            [System.StringComparison]::OrdinalIgnoreCase))
    {
        Throw-InstallerFailure -Code 50 -Message 'Release manifest does not identify the accepted v0.39 runtime.'
    }

    if ([string]$Manifest.installer.technology -ne 'NSIS' -or
        [string]$Manifest.installer.requiredVersion -ne '3.13')
    {
        Throw-InstallerFailure -Code 50 -Message 'Release manifest does not require the reviewed NSIS 3.13 installer toolchain.'
    }
}

function Assert-ManifestPayload {
    param(
        [Parameter(Mandatory=$true)][string]$Root,
        [Parameter(Mandatory=$true)]$Manifest,
        [switch]$AllowGeneratedUninstaller
    )

    $allowed = New-Object 'System.Collections.Generic.HashSet[string]' -ArgumentList ([System.StringComparer]::OrdinalIgnoreCase)
    [void]$allowed.Add('InlineEqReleaseManifest.json')

    foreach ($entry in @($Manifest.files))
    {
        $relative = ([string]$entry.path).Replace('/', '\')
        if ([string]::IsNullOrWhiteSpace($relative))
        {
            Throw-InstallerFailure -Code 50 -Message 'Release manifest contains an empty file path.'
        }

        $path = Resolve-ContainedPath -Root $Root -RelativePath $relative
        if (-not (Test-Path -LiteralPath $path -PathType Leaf))
        {
            Throw-InstallerFailure -Code 50 -Message "Manifest-owned payload file is missing: $relative"
        }

        $file = Get-Item -LiteralPath $path
        if ([Int64]$file.Length -ne [Int64]$entry.bytes)
        {
            Throw-InstallerFailure -Code 50 -Message "Payload byte count mismatch: $relative"
        }

        $hash = (Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash
        if (-not [string]::Equals($hash, [string]$entry.sha256, [System.StringComparison]::OrdinalIgnoreCase))
        {
            Throw-InstallerFailure -Code 50 -Message "Payload SHA256 mismatch: $relative"
        }

        if ($expectedPinnedPayload.ContainsKey($relative))
        {
            $expected = $expectedPinnedPayload[$relative]
            if ($file.Length -ne [Int64]$expected[0] -or
                -not [string]::Equals($hash, [string]$expected[1], [System.StringComparison]::OrdinalIgnoreCase))
            {
                Throw-InstallerFailure -Code 50 -Message "Payload differs from accepted v0.39 identity: $relative"
            }
        }

        if (-not $allowed.Add($relative))
        {
            Throw-InstallerFailure -Code 50 -Message "Release manifest contains a duplicate path: $relative"
        }
    }

    foreach ($relative in $expectedPinnedPayload.Keys)
    {
        if (-not $allowed.Contains($relative))
        {
            Throw-InstallerFailure -Code 50 -Message "Release manifest omits required accepted v0.39 payload: $relative"
        }
    }

    if ($AllowGeneratedUninstaller)
    {
        [void]$allowed.Add('uninstall.exe')
        $uninstaller = Join-Path $Root 'uninstall.exe'
        if (-not (Test-Path -LiteralPath $uninstaller -PathType Leaf) -or (Get-Item -LiteralPath $uninstaller).Length -le 0)
        {
            Throw-InstallerFailure -Code 50 -Message 'Generated NSIS uninstaller is missing from the staged payload.'
        }
    }

    $rootFull = Normalize-FullPath $Root
    foreach ($file in @(Get-ChildItem -LiteralPath $rootFull -Recurse -File -Force))
    {
        $relative = $file.FullName.Substring($rootFull.Length).TrimStart('\')
        if (-not $allowed.Contains($relative))
        {
            Throw-InstallerFailure -Code 50 -Message "Unexpected file exists in installer-owned payload: $relative"
        }
    }
}

function ConvertTo-SemVer {
    param([Parameter(Mandatory=$true)][string]$Value)

    $match = [regex]::Match($Value, '^(\d+)\.(\d+)\.(\d+)(?:-([0-9A-Za-z.-]+))?(?:\+[0-9A-Za-z.-]+)?$')
    if (-not $match.Success)
    {
        throw "Invalid semantic version: $Value"
    }

    return [pscustomobject]@{
        Major = [Int64]$match.Groups[1].Value
        Minor = [Int64]$match.Groups[2].Value
        Patch = [Int64]$match.Groups[3].Value
        Pre = [string]$match.Groups[4].Value
    }
}

function Compare-SemVer {
    param(
        [Parameter(Mandatory=$true)][string]$Left,
        [Parameter(Mandatory=$true)][string]$Right
    )

    $a = ConvertTo-SemVer -Value $Left
    $b = ConvertTo-SemVer -Value $Right

    foreach ($field in @('Major', 'Minor', 'Patch'))
    {
        if ($a.$field -lt $b.$field) { return -1 }
        if ($a.$field -gt $b.$field) { return 1 }
    }

    if ([string]::IsNullOrEmpty($a.Pre) -and [string]::IsNullOrEmpty($b.Pre)) { return 0 }
    if ([string]::IsNullOrEmpty($a.Pre)) { return 1 }
    if ([string]::IsNullOrEmpty($b.Pre)) { return -1 }

    $aParts = @($a.Pre.Split('.'))
    $bParts = @($b.Pre.Split('.'))
    $count = [Math]::Max($aParts.Count, $bParts.Count)

    for ($i = 0; $i -lt $count; ++$i)
    {
        if ($i -ge $aParts.Count) { return -1 }
        if ($i -ge $bParts.Count) { return 1 }

        $ai = $aParts[$i]
        $bi = $bParts[$i]
        $aNumeric = $ai -match '^\d+$'
        $bNumeric = $bi -match '^\d+$'

        if ($aNumeric -and $bNumeric)
        {
            # SemVer numeric identifiers are compared numerically, but using
            # decimal-string length avoids a System.Numerics dependency and
            # remains exact for arbitrarily large identifiers on PowerShell 5.1.
            $aiNormalized = $ai.TrimStart('0')
            $biNormalized = $bi.TrimStart('0')
            if ($aiNormalized.Length -eq 0) { $aiNormalized = '0' }
            if ($biNormalized.Length -eq 0) { $biNormalized = '0' }

            if ($aiNormalized.Length -lt $biNormalized.Length) { return -1 }
            if ($aiNormalized.Length -gt $biNormalized.Length) { return 1 }

            $numericComparison = [string]::CompareOrdinal($aiNormalized, $biNormalized)
            if ($numericComparison -lt 0) { return -1 }
            if ($numericComparison -gt 0) { return 1 }
        }
        elseif ($aNumeric -and -not $bNumeric)
        {
            return -1
        }
        elseif (-not $aNumeric -and $bNumeric)
        {
            return 1
        }
        else
        {
            $comparison = [string]::CompareOrdinal($ai, $bi)
            if ($comparison -lt 0) { return -1 }
            if ($comparison -gt 0) { return 1 }
        }
    }

    return 0
}

function Get-InstalledVersion {
    param([Parameter(Mandatory=$true)][string]$Root)

    $manifestVersion = ''
    $manifestPath = Join-Path $Root 'InlineEqReleaseManifest.json'
    if (Test-Path -LiteralPath $manifestPath -PathType Leaf)
    {
        try
        {
            $manifest = Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json
            $manifestVersion = [string]$manifest.productVersion
        }
        catch
        {
            Write-InstallerLog ('Existing release manifest could not be parsed: ' + $_.Exception.Message)
        }
    }

    $arpVersion = ''
    $lm = Open-LocalMachineBase -View ([Microsoft.Win32.RegistryView]::Registry64)
    try
    {
        $key = $lm.OpenSubKey($uninstallKeyPath, $false)
        if ($null -ne $key)
        {
            try
            {
                $arpVersion = [string]$key.GetValue('DisplayVersion', '')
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

    if (-not [string]::IsNullOrWhiteSpace($manifestVersion) -and
        -not [string]::IsNullOrWhiteSpace($arpVersion) -and
        $manifestVersion -ne $arpVersion)
    {
        Throw-InstallerFailure -Code 40 -Message "Installed release version is inconsistent between manifest ($manifestVersion) and uninstall metadata ($arpVersion)."
    }

    if (-not [string]::IsNullOrWhiteSpace($manifestVersion))
    {
        return $manifestVersion
    }

    if (-not [string]::IsNullOrWhiteSpace($arpVersion))
    {
        return $arpVersion
    }

    Throw-InstallerFailure -Code 40 -Message 'Installed release version cannot be determined safely.'
}
