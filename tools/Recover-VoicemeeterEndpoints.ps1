<#
.SYNOPSIS
    Refreshes the VB-Audio Voicemeeter software-device endpoint PnP state.
    Does NOT by itself clear the endpoint stall.

.DESCRIPTION
    Observed failure: with Voicemeeter's audio engine running, the VB-Audio
    software-device endpoints stop advancing. Application playback blocks, the
    Windows and Voicemeeter meters freeze, and no audio is heard - while the
    ASIO side keeps clocking normally.

    Neither restarting Voicemeeter, restarting its audio engine, restarting
    audiodg.exe, nor restarting Audiosrv / AudioEndpointBuilder clears it.

    This script disables and re-enables each of the six VB-Audio software-device
    endpoints individually. It is fully reversible and it reliably refreshes the
    endpoint PnP state.

    IMPORTANT - what it does not do: the owner confirmed that cycling the
    endpoints does NOT restore audio during the stall. A complete recovery
    requires unloading and reloading the VB-Audio kernel driver, and the parent
    device refuses every non-reboot route:

      pnputil /disable-device "ROOT\MEDIA\0000"
        -> "Device is pending system reboot to complete a previous operation."
      Disable-PnpDevice -InstanceId 'ROOT\MEDIA\0000'
        -> Generic failure
      Stop-Service VBVoicemeeterVAIOMME
        -> "Cannot stop VBVoicemeeterVAIOMME service on computer '.'"

    The child endpoints accept disable/enable, but they are children of that
    parent, so cycling them does not reload the parent miniport.

    In practice a reboot is currently the only complete recovery. See
    docs/voicemeeter-endpoint-stall-investigation-v1.md.

.NOTES
    Read-only apart from the endpoint disable/enable cycle. No registry writes,
    no service restarts, no driver reload, no Voicemeeter configuration change.

    Requires Windows PowerShell 5.1 or later. Administrative rights are needed
    for pnputil device operations.
#>

[CmdletBinding()]
param(
    # Close Voicemeeter before cycling, then optionally reopen it.
    [switch]$RestartVoicemeeter,

    # Report state only; change nothing.
    [switch]$CheckOnly,

    # Suppress per-endpoint progress lines.
    [switch]$Quiet,

    # Additionally copy the installed VB-Audio kernel driver into an output
    # directory and report its exact identity. Used for third-party evidence
    # recording per the repository's third-party binary policy: keep the
    # identity and the derived findings, do not commit the binary itself.
    [switch]$CopyDriver,

    # Destination directory for -CopyDriver.
    [string]$DriverOutputDirectory = 'C:\dev\vbdriver'
)

Set-StrictMode -Version 2.0
$ErrorActionPreference = 'Continue'

$VoicemeeterExecutable = 'C:\Program Files (x86)\VB\Voicemeeter\voicemeeter8x64.exe'

function Write-Section {
    param([Parameter(Mandatory=$true)][string]$Text)
    Write-Host ''
    Write-Host ('== ' + $Text + ' ==') -ForegroundColor Cyan
}

# NOTE: these queries are inlined at each use site rather than wrapped in
# helper functions. PowerShell unrolls a single-element array returned from a
# function, which silently turns a 6-element endpoint list into a 1-element
# list containing an array. Wrapping the call site in @(...) is the reliable
# form under Set-StrictMode.

function Get-PropertyValue {
    param($InputObject, [string]$Name, [string]$Fallback = '?')
    if ($null -eq $InputObject) { return $Fallback }
    $prop = $InputObject.PSObject.Properties[$Name]
    if ($null -eq $prop -or $null -eq $prop.Value) { return $Fallback }
    return [string]$prop.Value
}

function Show-State {
    param([Parameter(Mandatory=$true)][string]$Label)

    Write-Host ('-- ' + $Label + ' --') -ForegroundColor DarkGray

    $vm = @(Get-Process voicemeeter8x64 -ErrorAction SilentlyContinue)
    Write-Host ('   Voicemeeter processes : ' + $vm.Count)
    foreach ($p in $vm) { Write-Host ('     pid ' + $p.Id) }

    $parent = @(Get-PnpDevice | Where-Object { $_.InstanceId -eq 'ROOT\MEDIA\0000' } | Select-Object -First 1)
    if ($parent.Count -gt 0) {
        Write-Host ('   VB-Audio parent       : status=' +
                    (Get-PropertyValue $parent[0] 'Status') +
                    ' problem=' + (Get-PropertyValue $parent[0] 'ProblemCode' 'none'))
    } else {
        Write-Host '   VB-Audio parent       : NOT FOUND'
    }

    $svc = Get-CimInstance Win32_SystemDriver -ErrorAction SilentlyContinue |
           Where-Object { $_.Name -eq 'VBVoicemeeterVAIOMME' }
    if ($svc) { Write-Host ('   VB-Audio driver       : state=' + $svc.State) }

    $endpointsForDisplay = @(Get-PnpDevice -ErrorAction SilentlyContinue | Where-Object {
        $_.InstanceId -like 'SWD\MMDEVAPI\*' -and
        $_.FriendlyName -match 'Voicemeeter'
    } | Sort-Object FriendlyName)
    foreach ($e in $endpointsForDisplay) {
        $st = Get-PropertyValue $e 'Status'
        if ($st.Length -gt 10) { $st = $st.Substring(0, 10) }
        Write-Host ('   endpoint             : ' + $st.PadRight(10) + ' ' +
                    (Get-PropertyValue $e 'FriendlyName'))
    }
}

function Stop-VoicemeeterGracefully {
    $procs = @(Get-Process voicemeeter8x64 -ErrorAction SilentlyContinue)
    if ($procs.Count -eq 0) { return $true }

    foreach ($p in $procs) {
        try { $p.CloseMainWindow() | Out-Null } catch { }
    }

    $deadline = (Get-Date).AddSeconds(20)
    while ((Get-Date) -lt $deadline) {
        if (@(Get-Process voicemeeter8x64 -ErrorAction SilentlyContinue).Count -eq 0) { return $true }
        Start-Sleep -Milliseconds 500
    }

    foreach ($p in @(Get-Process voicemeeter8x64 -ErrorAction SilentlyContinue)) {
        try { Stop-Process -Id $p.Id -Force -ErrorAction SilentlyContinue } catch { }
    }
    Start-Sleep -Seconds 3
    return (@(Get-Process voicemeeter8x64 -ErrorAction SilentlyContinue).Count -eq 0)
}

function Copy-VbAudioDriver {
    param(
        [Parameter(Mandatory=$true)][string]$DestinationDirectory
    )

    Write-Section 'Copying the VB-Audio kernel driver for inspection'

    # Locate the driver from the installed PnP device rather than hard-coding a
    # DriverStore folder hash, which changes when the driver is reinstalled.
    $parent = @(Get-PnpDevice -ErrorAction SilentlyContinue |
        Where-Object { $_.InstanceId -eq 'ROOT\MEDIA\0000' } |
        Select-Object -First 1)

    $infPath = $null
    $driverVersion = $null
    if ($parent.Count -gt 0) {
        $infProp = Get-PnpDeviceProperty -InstanceId $parent[0].InstanceId `
            -KeyName 'DEVPKEY_Device_DriverInfPath' -ErrorAction SilentlyContinue
        if ($infProp) { $infPath = [string]($infProp.Data | Select-Object -First 1) }

        $verProp = Get-PnpDeviceProperty -InstanceId $parent[0].InstanceId `
            -KeyName 'DEVPKEY_Device_DriverVersion' -ErrorAction SilentlyContinue
        if ($verProp) { $driverVersion = [string]($verProp.Data | Select-Object -First 1) }
    }

    if ($infPath) { Write-Host ('   driver inf    : ' + $infPath) }
    if ($driverVersion) { Write-Host ('   driver version: ' + $driverVersion) }

    # Find the actual .sys under the DriverStore by inf name, then fall back to
    # a name search so the tool still works if the property query returns nothing.
    $candidate = $null
    if ($infPath) {
        $infBase = [System.IO.Path]::GetFileNameWithoutExtension($infPath)
        $candidate = @(Get-ChildItem 'C:\WINDOWS\system32\DriverStore\FileRepository' `
            -Directory -Filter ($infBase + '*') -ErrorAction SilentlyContinue |
            ForEach-Object {
                Get-ChildItem $_.FullName -Filter '*.sys' -ErrorAction SilentlyContinue
            } |
            Where-Object { $_.Name -match 'voicemeeter' } |
            Sort-Object LastWriteTime -Descending |
            Select-Object -First 1)
    }

    if (-not $candidate -or $candidate.Count -eq 0) {
        $candidate = @(Get-ChildItem 'C:\WINDOWS\system32\DriverStore\FileRepository' `
            -Recurse -Filter 'vbvoicemeeter*.sys' -ErrorAction SilentlyContinue |
            Sort-Object LastWriteTime -Descending |
            Select-Object -First 1)
    }

    if (-not $candidate -or $candidate.Count -eq 0 -or $null -eq $candidate[0]) {
        Write-Host '   DRIVER_COPY=NOT_FOUND' -ForegroundColor Yellow
        Write-Host '   No vbvoicemeeter*.sys found under the DriverStore.'
        return $false
    }

    $source = $candidate[0]

    New-Item -ItemType Directory -Path $DestinationDirectory -Force | Out-Null
    $destination = Join-Path $DestinationDirectory $source.Name

    try {
        Copy-Item -LiteralPath $source.FullName -Destination $destination -Force
    } catch {
        Write-Host ('   DRIVER_COPY=FAILED  ' + $_.Exception.Message) -ForegroundColor Yellow
        return $false
    }

    $copied = Get-Item -LiteralPath $destination
    $versionInfo = [System.Diagnostics.FileVersionInfo]::GetVersionInfo($copied.FullName)

    Write-Host ('   source        : ' + $source.FullName)
    Write-Host ('   destination   : ' + $copied.FullName)
    Write-Host ('   bytes         : ' + $copied.Length)
    Write-Host ('   sha256        : ' + (Get-FileHash -LiteralPath $copied.FullName -Algorithm SHA256).Hash)
    Write-Host ('   fileVersion   : ' + $versionInfo.FileVersion)
    Write-Host ('   productVersion: ' + $versionInfo.ProductVersion)
    Write-Host ('   company       : ' + $versionInfo.CompanyName)
    Write-Host ('   description   : ' + $versionInfo.FileDescription)
    Write-Host '   DRIVER_COPY=PASS' -ForegroundColor Green
    return $true
}

# ---------------------------------------------------------------- entry point

$isAdmin = ([Security.Principal.WindowsPrincipal] `
    [Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole(
    [Security.Principal.WindowsBuiltInRole]::Administrator)

Write-Host 'InlineEQ / Voicemeeter endpoint stall recovery' -ForegroundColor Green
Write-Host ('started ' + (Get-Date -Format 'o'))

if (-not $isAdmin) {
    Write-Host ''
    Write-Host 'WARNING: not running elevated. pnputil device operations may fail.' -ForegroundColor Yellow
    Write-Host 'Re-run this script from an elevated PowerShell if the cycle reports failures.' -ForegroundColor Yellow
}

Write-Section 'Before'
Show-State -Label 'current state'

$endpoints = @(Get-PnpDevice -ErrorAction SilentlyContinue | Where-Object {
    $_.InstanceId -like 'SWD\MMDEVAPI\*' -and
    $_.FriendlyName -match 'Voicemeeter'
} | Sort-Object FriendlyName)
if ($endpoints.Count -eq 0) {
    Write-Host ''
    Write-Host 'No VB-Audio Voicemeeter endpoints found. Is Voicemeeter installed?' -ForegroundColor Red
    exit 2
}

if ($CheckOnly) {
    Write-Host ''
    Write-Host ('-CheckOnly specified. ' + $endpoints.Count + ' endpoints reported, nothing changed.')
    exit 0
}

# ------------------------------------------------------- optional Voicemeeter stop

$voicemeeterWasRunning = @(Get-Process voicemeeter8x64 -ErrorAction SilentlyContinue).Count -gt 0

if ($RestartVoicemeeter -and $voicemeeterWasRunning) {
    Write-Section 'Closing Voicemeeter'
    if (Stop-VoicemeeterGracefully) {
        Write-Host '   Voicemeeter closed.'
    } else {
        Write-Host '   Voicemeeter did not close cleanly.' -ForegroundColor Yellow
    }
}

# ------------------------------------------------------------- the endpoint cycle

Write-Section ('Cycling ' + $endpoints.Count + ' VB-Audio endpoints')

$cycled = 0
$failed = @()

foreach ($endpoint in $endpoints) {
    if (-not $Quiet) { Write-Host ('   ' + $endpoint.FriendlyName) }

    $disableOutput = & pnputil /disable-device "$($endpoint.InstanceId)" 2>&1
    $disableOk = (($disableOutput | Out-String) -match 'successfully')

    Start-Sleep -Milliseconds 700

    $enableOutput = & pnputil /enable-device "$($endpoint.InstanceId)" 2>&1
    $enableOk = (($enableOutput | Out-String) -match 'successfully')

    if ($disableOk -and $enableOk) {
        $cycled++
        if (-not $Quiet) { Write-Host '     disabled + enabled' -ForegroundColor DarkGreen }
    } else {
        $failed += $endpoint.FriendlyName
        if (-not $Quiet) { Write-Host '     CYCLE FAILED' -ForegroundColor Yellow }
        if (-not $Quiet) {
            ($disableOutput | Out-String).Trim() -split "`r?`n" |
                Where-Object { $_.Trim() } | ForEach-Object { Write-Host ('       ' + $_.Trim()) }
        }
    }

    Start-Sleep -Milliseconds 700
}

Write-Host ''
Write-Host ('   endpoints cycled : ' + $cycled + ' / ' + $endpoints.Count)
if ($failed.Count -gt 0) {
    Write-Host ('   failed           : ' + ($failed -join ', ')) -ForegroundColor Yellow
}

# --------------------------------------------------- optional Voicemeeter restart

if ($RestartVoicemeeter -and (Test-Path -LiteralPath $VoicemeeterExecutable)) {
    Write-Section 'Reopening Voicemeeter'
    Start-Process -FilePath $VoicemeeterExecutable
    Start-Sleep -Seconds 12
    $reopened = @(Get-Process voicemeeter8x64 -ErrorAction SilentlyContinue)
    Write-Host ('   Voicemeeter processes : ' + $reopened.Count)
    foreach ($p in $reopened) { Write-Host ('     pid ' + $p.Id) }
}

# ------------------------------------------------------------------------ report

Write-Section 'After'
Show-State -Label 'current state'

if ($CopyDriver) {
    Copy-VbAudioDriver -DestinationDirectory $DriverOutputDirectory | Out-Null
}

Write-Host ''
if ($cycled -eq $endpoints.Count) {
    Write-Host ('RECOVERY_CYCLE=PASS  (' + $cycled + '/' + $endpoints.Count + ' endpoints)') -ForegroundColor Green
    Write-Host ''
    Write-Host 'Now verify by ear / by the Windows meters. If audio is still absent,' -NoNewline
    Write-Host ' the wedge is deeper than the software-device endpoints and a reboot is required.'
    exit 0
} else {
    Write-Host ('RECOVERY_CYCLE=PARTIAL  (' + $cycled + '/' + $endpoints.Count + ')') -ForegroundColor Yellow
    exit 1
}