param(
    [string]$ExpectedDll = (Join-Path (Split-Path -Parent $PSScriptRoot) 'production\phase3-listen-bypass-v0.33\build-x64\Release\InlineEqAsioProxy.dll'),
    [switch]$ExpectAbsent
)

Set-StrictMode -Version 2.0
$ErrorActionPreference = 'Stop'

$canonicalName = 'InlineEQ ASIO'
$legacyName = 'InlineEQ ASIO Phase1'
$targetClsid = '{2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}'

$expectedFull = ''

if (-not $ExpectAbsent) {
    if (-not (Test-Path -LiteralPath $ExpectedDll)) {
        throw "Expected canonical DLL not found: $ExpectedDll"
    }

    $expectedFull = [System.IO.Path]::GetFullPath($ExpectedDll)
}
$staleCount = 0

function Test-RegistryView {
    param(
        [string]$ViewName,
        [Microsoft.Win32.RegistryView]$View,
        [bool]$ExpectCanonical
    )

    "=== REGISTRY VIEW $ViewName ==="

    $lm = [Microsoft.Win32.RegistryKey]::OpenBaseKey(
        [Microsoft.Win32.RegistryHive]::LocalMachine,
        $View)

    $cr = [Microsoft.Win32.RegistryKey]::OpenBaseKey(
        [Microsoft.Win32.RegistryHive]::ClassesRoot,
        $View)

    try {
        $asio = $lm.OpenSubKey('SOFTWARE\ASIO', $false)
        $matches = @()

        if ($null -ne $asio) {
            try {
                foreach ($name in $asio.GetSubKeyNames()) {
                    $key = $asio.OpenSubKey($name, $false)

                    if ($null -eq $key) {
                        continue
                    }

                    try {
                        $description = [string]$key.GetValue('Description', '')
                        $clsid = [string]$key.GetValue('CLSID', '')

                        $isInlineEq = $name -like 'InlineEQ*'
                        $isDescriptionInlineEq = $description -like 'InlineEQ*'
                        $isTargetClsid = [string]::Equals(
                            $clsid,
                            $targetClsid,
                            [System.StringComparison]::OrdinalIgnoreCase)

                        if ($isInlineEq -or $isDescriptionInlineEq -or $isTargetClsid) {
                            $matches += [pscustomobject]@{
                                Name = $name
                                Description = $description
                                CLSID = $clsid
                            }
                        }
                    }
                    finally {
                        $key.Dispose()
                    }
                }
            }
            finally {
                $asio.Dispose()
            }
        }

        "ASIO_INLINEEQ_MATCH_COUNT=$($matches.Count)"

        foreach ($match in $matches) {
            "ASIO_KEY=$($match.Name)"
            "ASIO_DESCRIPTION=$($match.Description)"
            "ASIO_CLSID=$($match.CLSID)"
        }

        $classKey = $cr.OpenSubKey("CLSID\$targetClsid", $false)
        $classPresent = $null -ne $classKey
        $classDescription = ''
        $inprocPath = ''
        $threadingModel = ''

        if ($classPresent) {
            try {
                $classDescription = [string]$classKey.GetValue('', '')
                $inproc = $classKey.OpenSubKey('InprocServer32', $false)

                if ($null -ne $inproc) {
                    try {
                        $inprocPath = [string]$inproc.GetValue('', '')
                        $threadingModel = [string]$inproc.GetValue('ThreadingModel', '')
                    }
                    finally {
                        $inproc.Dispose()
                    }
                }
            }
            finally {
                $classKey.Dispose()
            }
        }

        "CLSID_PRESENT=$classPresent"
        "CLSID_DESCRIPTION=$classDescription"
        "INPROC_SERVER32=$inprocPath"
        "THREADING_MODEL=$threadingModel"

        if ($ExpectCanonical) {
            if ($matches.Count -ne 1) {
                $script:staleCount++
                "STALE_REASON=$ViewName expected exactly one InlineEQ ASIO entry"
            }

            if ($matches.Count -eq 1) {
                $match = $matches[0]

                if ($match.Name -ne $canonicalName) {
                    $script:staleCount++
                    "STALE_REASON=$ViewName ASIO key name is not canonical"
                }

                if ($match.Description -ne $canonicalName) {
                    $script:staleCount++
                    "STALE_REASON=$ViewName ASIO description is not canonical"
                }

                if (-not [string]::Equals(
                        $match.CLSID,
                        $targetClsid,
                        [System.StringComparison]::OrdinalIgnoreCase)) {
                    $script:staleCount++
                    "STALE_REASON=$ViewName ASIO CLSID does not match canonical CLSID"
                }
            }

            if (-not $classPresent) {
                $script:staleCount++
                "STALE_REASON=$ViewName canonical CLSID class is missing"
            }

            if ($classPresent) {
                if ($classDescription -ne $canonicalName) {
                    $script:staleCount++
                    "STALE_REASON=$ViewName CLSID description is not canonical"
                }

                if ([string]::IsNullOrWhiteSpace($inprocPath)) {
                    $script:staleCount++
                    "STALE_REASON=$ViewName InprocServer32 path is empty"
                }

                if (-not [string]::IsNullOrWhiteSpace($inprocPath)) {
                    $inprocFull = [System.IO.Path]::GetFullPath($inprocPath)

                    if (-not [string]::Equals(
                            $inprocFull,
                            $expectedFull,
                            [System.StringComparison]::OrdinalIgnoreCase)) {
                        $script:staleCount++
                        "STALE_REASON=$ViewName InprocServer32 points to stale DLL: $inprocFull"
                    }
                }

                if ($threadingModel -ne 'Apartment') {
                    $script:staleCount++
                    "STALE_REASON=$ViewName ThreadingModel is not Apartment"
                }
            }
        }

        if (-not $ExpectCanonical) {
            if ($matches.Count -ne 0) {
                $script:staleCount += $matches.Count
                "STALE_REASON=$ViewName contains InlineEQ ASIO registration(s)"
            }

            if ($classPresent) {
                $script:staleCount++
                "STALE_REASON=$ViewName contains the InlineEQ CLSID class"
            }
        }

        $legacy = $lm.OpenSubKey("SOFTWARE\ASIO\$legacyName", $false)
        $legacyPresent = $null -ne $legacy

        if ($legacyPresent) {
            $legacy.Dispose()
            $script:staleCount++
            "STALE_REASON=$ViewName legacy Phase1 ASIO key is present"
        }

        "LEGACY_PHASE1_KEY_PRESENT=$legacyPresent"
    }
    finally {
        $lm.Dispose()
        $cr.Dispose()
    }
}

if ($ExpectAbsent) {
    'REGISTRATION_AUDIT_EXPECTATION=ABSENT'
    Test-RegistryView -ViewName 'Registry64' -View ([Microsoft.Win32.RegistryView]::Registry64) -ExpectCanonical $false
    Test-RegistryView -ViewName 'Registry32' -View ([Microsoft.Win32.RegistryView]::Registry32) -ExpectCanonical $false
}
else {
    'REGISTRATION_AUDIT_EXPECTATION=CANONICAL'
    Test-RegistryView -ViewName 'Registry64' -View ([Microsoft.Win32.RegistryView]::Registry64) -ExpectCanonical $true
    Test-RegistryView -ViewName 'Registry32' -View ([Microsoft.Win32.RegistryView]::Registry32) -ExpectCanonical $false
}

"STALE_REGISTRATION_COUNT=$staleCount"

if ($staleCount -eq 0) {
    'INLINEEQ_REGISTRATION_AUDIT=PASS'
    exit 0
}

'INLINEEQ_REGISTRATION_AUDIT=STALE'
exit 2
