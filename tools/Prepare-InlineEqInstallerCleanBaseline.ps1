[CmdletBinding()]
param(
    [switch]$PristineUserState
)

Set-StrictMode -Version 2.0
$ErrorActionPreference = 'Stop'

if ($env:OS -ne 'Windows_NT' -or -not [Environment]::Is64BitOperatingSystem -or -not [Environment]::Is64BitProcess)
{
    throw 'Clean-baseline preparation requires 64-bit Windows PowerShell.'
}

$identity = [Security.Principal.WindowsIdentity]::GetCurrent()
$principal = New-Object -TypeName Security.Principal.WindowsPrincipal -ArgumentList $identity
if (-not $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator))
{
    throw 'Clean-baseline preparation requires an elevated Administrator PowerShell.'
}

$repoRoot = Split-Path -Parent $PSScriptRoot
$auditScript = Join-Path $repoRoot 'tools\Audit-InlineEqRegistration.ps1'
$powershellExe = Join-Path $env:SystemRoot 'System32\WindowsPowerShell\v1.0\powershell.exe'
$regExe = Join-Path $env:SystemRoot 'System32\reg.exe'

$canonicalName = 'InlineEQ ASIO'
$targetClsid = '{2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}'
$expectedV039 = '123C7D5AED33BC51C5A497AD3A108D28E0FF5D6FF236AD56947696E6AF0362F0'
$mutexName = 'Local\InlineEQBackendInstanceOwner_v1'

$asioPath = 'SOFTWARE\ASIO\InlineEQ ASIO'
$legacyPath = 'SOFTWARE\ASIO\InlineEQ ASIO Phase1'
$classPath = 'SOFTWARE\Classes\CLSID\{2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}'
$inprocPath = $classPath + '\InprocServer32'
$arpPath = 'SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\InlineEQ ASIO'
$userPath = 'Software\InlineEQ ASIO'

$installRoot = Join-Path $env:ProgramFiles 'InlineEQ ASIO'
$shortcut = Join-Path ([Environment]::GetFolderPath([Environment+SpecialFolder]::CommonPrograms)) 'InlineEQ ASIO\InlineEQ Control Panel.lnk'
$localState = Join-Path $env:LOCALAPPDATA 'InlineEQ'
$backupDir = Join-Path (Join-Path $repoRoot '.tools\installer-test-state') ('clean-baseline-' + (Get-Date -Format 'yyyyMMdd-HHmmss'))

function Open-Lm([Microsoft.Win32.RegistryView]$View)
{
    return [Microsoft.Win32.RegistryKey]::OpenBaseKey([Microsoft.Win32.RegistryHive]::LocalMachine, $View)
}

function Open-Cu([Microsoft.Win32.RegistryView]$View)
{
    return [Microsoft.Win32.RegistryKey]::OpenBaseKey([Microsoft.Win32.RegistryHive]::CurrentUser, $View)
}

function Test-Key([Microsoft.Win32.RegistryKey]$Base, [string]$Path)
{
    $key = $Base.OpenSubKey($Path, $false)
    if ($null -eq $key) { return $false }
    $key.Dispose()
    return $true
}

function Remove-Key([Microsoft.Win32.RegistryKey]$Base, [string]$Path)
{
    $key = $Base.OpenSubKey($Path, $false)
    if ($null -eq $key) { return }
    $key.Dispose()
    $Base.DeleteSubKeyTree($Path, $false)
}

function Export-Key([string]$KeyPath, [string]$FileName)
{
    & $regExe export $KeyPath (Join-Path $backupDir $FileName) /y | Out-Null
    if ($LASTEXITCODE -ne 0) { throw "Registry backup failed: $KeyPath" }
}

function Import-Key([string]$FileName)
{
    $path = Join-Path $backupDir $FileName
    if (-not (Test-Path -LiteralPath $path -PathType Leaf)) { return }
    & $regExe import $path /reg:64 | Out-Null
    if ($LASTEXITCODE -ne 0) { throw "Registry rollback import failed: $path" }
}

$lm64 = $null
$lm32 = $null
$cu64 = $null
$cu32 = $null
$mutex = $null
$mutexOwned = $false
$fileGuard = $null
$mutationStarted = $false

try
{
    $lm64 = Open-Lm ([Microsoft.Win32.RegistryView]::Registry64)
    $lm32 = Open-Lm ([Microsoft.Win32.RegistryView]::Registry32)

    $asio = $lm64.OpenSubKey($asioPath, $false)
    if ($null -eq $asio) { throw 'Expected manual v0.39 ASIO registration is missing.' }
    try
    {
        $description = [string]$asio.GetValue('Description', '')
        $clsid = [string]$asio.GetValue('CLSID', '')
    }
    finally { $asio.Dispose() }

    if ($description -ne $canonicalName -or -not [string]::Equals($clsid, $targetClsid, [System.StringComparison]::OrdinalIgnoreCase))
    {
        throw 'Manual ASIO registration is not the reviewed canonical InlineEQ identity.'
    }

    $class = $lm64.OpenSubKey($classPath, $false)
    if ($null -eq $class) { throw 'Expected manual v0.39 COM class is missing.' }
    try { $classDescription = [string]$class.GetValue('', '') }
    finally { $class.Dispose() }
    if ($classDescription -ne $canonicalName) { throw 'Manual COM class description is not canonical.' }

    $inproc = $lm64.OpenSubKey($inprocPath, $false)
    if ($null -eq $inproc) { throw 'Expected manual v0.39 InprocServer32 is missing.' }
    try
    {
        $dll = [string]$inproc.GetValue('', '')
        $threading = [string]$inproc.GetValue('ThreadingModel', '')
    }
    finally { $inproc.Dispose() }

    if ($threading -ne 'Apartment' -or [string]::IsNullOrWhiteSpace($dll) -or -not (Test-Path -LiteralPath $dll -PathType Leaf))
    {
        throw 'Manual v0.39 InprocServer32 state is not canonical.'
    }

    $dll = [IO.Path]::GetFullPath($dll)
    $dllHash = (Get-FileHash -LiteralPath $dll -Algorithm SHA256).Hash
    if (-not [string]::Equals($dllHash, $expectedV039, [System.StringComparison]::OrdinalIgnoreCase))
    {
        throw "Registered proxy is not accepted v0.39: $dllHash"
    }

    foreach ($path in @($legacyPath, $arpPath))
    {
        if (Test-Key $lm64 $path) { throw "Unexpected HKLM64 InlineEQ state exists: $path" }
    }
    foreach ($path in @($asioPath, $legacyPath, $classPath, $arpPath))
    {
        if (Test-Key $lm32 $path) { throw "Unexpected Registry32 InlineEQ state exists: $path" }
    }

    if (Test-Path -LiteralPath $installRoot) { throw "Program Files install root already exists: $installRoot" }
    if (Test-Path -LiteralPath $shortcut) { throw "Start Menu shortcut already exists: $shortcut" }

    $residue = @(Get-ChildItem (Split-Path $installRoot -Parent) -Filter 'InlineEQ ASIO.__*' -Force -ErrorAction SilentlyContinue)
    if ($residue.Count -ne 0) { throw 'InlineEQ installer transaction residue exists before cleanup.' }

    $audit = @(& $powershellExe -NoLogo -NoProfile -NonInteractive -ExecutionPolicy Bypass -File $auditScript -ExpectedDll $dll 2>&1)
    $auditExit = $LASTEXITCODE
    $audit | ForEach-Object { [string]$_ }
    if ($auditExit -ne 0) { throw "Pre-clean canonical audit failed: $auditExit" }

    $mutex = New-Object -TypeName System.Threading.Mutex -ArgumentList @($false, $mutexName)
    try { $mutexOwned = $mutex.WaitOne(0) }
    catch [System.Threading.AbandonedMutexException] { $mutexOwned = $true }
    if (-not $mutexOwned)
    {
        throw 'InlineEQ backend is active. Close Voicemeeter/ASIO hosts and the hardware panel first.'
    }
    'CLEAN_BASELINE_BACKEND_GUARD=ACQUIRED'

    foreach ($process in @(Get-Process -ErrorAction SilentlyContinue))
    {
        $modules = $null
        try { $modules = @($process.Modules) }
        catch { continue }
        foreach ($module in $modules)
        {
            $modulePath = ''
            try { $modulePath = [string]$module.FileName }
            catch { continue }
            if (-not [string]::IsNullOrWhiteSpace($modulePath) -and [string]::Equals([IO.Path]::GetFullPath($modulePath), $dll, [System.StringComparison]::OrdinalIgnoreCase))
            {
                throw ("Registered InlineEQ proxy is loaded by {0} PID {1}." -f $process.ProcessName, $process.Id)
            }
        }
    }
    'CLEAN_BASELINE_PROXY_MODULE_SCAN=PASS'

    try { $fileGuard = [IO.File]::Open($dll, [IO.FileMode]::Open, [IO.FileAccess]::Read, [IO.FileShare]::None) }
    catch { throw ('Could not exclusively guard accepted v0.39 proxy: ' + $_.Exception.Message) }
    'CLEAN_BASELINE_PROXY_FILE_GUARD=ACQUIRED'

    New-Item -ItemType Directory -Path $backupDir -Force | Out-Null
    Export-Key 'HKLM\SOFTWARE\ASIO\InlineEQ ASIO' 'HKLM64-ASIO-InlineEQ-ASIO.reg'
    Export-Key 'HKLM\SOFTWARE\Classes\CLSID\{2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}' 'HKLM64-CLSID-InlineEQ-ASIO.reg'

    $cu64 = Open-Cu ([Microsoft.Win32.RegistryView]::Registry64)
    $cu32 = Open-Cu ([Microsoft.Win32.RegistryView]::Registry32)
    $userPresent = Test-Key $cu64 $userPath
    $localPresent = Test-Path -LiteralPath $localState -PathType Container
    if ($PristineUserState)
    {
        if ($userPresent) { Export-Key 'HKCU\Software\InlineEQ ASIO' 'HKCU-InlineEQ-ASIO.reg' }
        if ($localPresent) { Copy-Item -LiteralPath $localState -Destination (Join-Path $backupDir 'LocalAppData-InlineEQ') -Recurse -Force }
    }

    [ordered]@{
        schema = 1
        createdUtc = [DateTime]::UtcNow.ToString('yyyy-MM-ddTHH:mm:ss.fffZ', [Globalization.CultureInfo]::InvariantCulture)
        registeredProxy = $dll
        registeredProxySha256 = $dllHash
        pristineUserStateRequested = [bool]$PristineUserState
        hkcuInlineEqPresentBefore = $userPresent
        localAppDataInlineEqPresentBefore = $localPresent
    } | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath (Join-Path $backupDir 'baseline-backup.json') -Encoding UTF8

    $mutationStarted = $true
    Remove-Key $lm64 $asioPath
    Remove-Key $lm64 $legacyPath
    Remove-Key $lm64 $classPath
    Remove-Key $lm64 $arpPath

    if ($PristineUserState)
    {
        Remove-Key $cu64 $userPath
        Remove-Key $cu32 $userPath
        if ($localPresent) { Remove-Item -LiteralPath $localState -Recurse -Force }
        'CLEAN_BASELINE_USER_STATE=REMOVED_AND_BACKED_UP'
    }
    else
    {
        'CLEAN_BASELINE_USER_STATE=PRESERVED'
    }

    $absent = @(& $powershellExe -NoLogo -NoProfile -NonInteractive -ExecutionPolicy Bypass -File $auditScript -ExpectAbsent 2>&1)
    $absentExit = $LASTEXITCODE
    $absent | ForEach-Object { [string]$_ }
    if ($absentExit -ne 0) { throw "Post-clean absent audit failed: $absentExit" }

    if ((Test-Path -LiteralPath $installRoot) -or (Test-Path -LiteralPath $shortcut))
    {
        throw 'Installer-owned file/shortcut state appeared during clean-baseline preparation.'
    }
    if (@(Get-ChildItem (Split-Path $installRoot -Parent) -Filter 'InlineEQ ASIO.__*' -Force -ErrorAction SilentlyContinue).Count -ne 0)
    {
        throw 'InlineEQ installer transaction residue exists after clean-baseline preparation.'
    }

    "CLEAN_BASELINE_BACKUP_DIRECTORY=$backupDir"
    "CLEAN_BASELINE_REGISTERED_PROXY_SHA256=$dllHash"
    'CLEAN_BASELINE_REGISTRATION_AUDIT=PASS'
    'CLEAN_BASELINE=PASS'
}
catch
{
    $originalFailure = $_

    if ($mutationStarted -and (Test-Path -LiteralPath $backupDir -PathType Container))
    {
        try
        {
            Import-Key 'HKLM64-ASIO-InlineEQ-ASIO.reg'
            Import-Key 'HKLM64-CLSID-InlineEQ-ASIO.reg'

            if ($PristineUserState)
            {
                Import-Key 'HKCU-InlineEQ-ASIO.reg'
                $localBackup = Join-Path $backupDir 'LocalAppData-InlineEQ'
                if (Test-Path -LiteralPath $localBackup -PathType Container)
                {
                    if (Test-Path -LiteralPath $localState) { Remove-Item -LiteralPath $localState -Recurse -Force }
                    Copy-Item -LiteralPath $localBackup -Destination $localState -Recurse -Force
                }
            }

            'CLEAN_BASELINE_ROLLBACK=PASS'
        }
        catch
        {
            throw ("Clean-baseline preparation failed and rollback also failed. Original: {0} Rollback: {1}" -f $originalFailure.Exception.Message, $_.Exception.Message)
        }
    }

    throw $originalFailure
}
finally
{
    if ($null -ne $fileGuard) { $fileGuard.Dispose() }
    if ($mutexOwned -and $null -ne $mutex) { $mutex.ReleaseMutex() }
    if ($null -ne $mutex) { $mutex.Dispose() }
    foreach ($key in @($cu32, $cu64, $lm32, $lm64))
    {
        if ($null -ne $key) { $key.Dispose() }
    }
}
