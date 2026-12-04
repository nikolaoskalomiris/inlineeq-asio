
param(
    [string]$Label = "snapshot",
    [string]$OutputDirectory = ""
)

Set-StrictMode -Version 2.0
$ErrorActionPreference = "Stop"

if ([string]::IsNullOrWhiteSpace($OutputDirectory)) {
    $stamp = Get-Date -Format "yyyyMMdd_HHmmss"
    $safeLabel = ($Label -replace '[^A-Za-z0-9_.-]', '_')
    $OutputDirectory = Join-Path $env:TEMP ("InlineEQ_AudioState_" + $safeLabel + "_" + $stamp)
}

New-Item -ItemType Directory -Path $OutputDirectory -Force | Out-Null

$transcriptPath = Join-Path $OutputDirectory "capture-transcript.txt"
$endpointCsvPath = Join-Path $OutputDirectory "mmdevice-endpoints-all.csv"
$relevantEndpointCsvPath = Join-Path $OutputDirectory "mmdevice-endpoints-relevant.csv"
$driverCsvPath = Join-Path $OutputDirectory "signed-audio-drivers.csv"
$pnpCsvPath = Join-Path $OutputDirectory "pnp-audio-endpoints.csv"
$pnpMediaCsvPath = Join-Path $OutputDirectory "pnp-media-devices.csv"
$systemEventCsvPath = Join-Path $OutputDirectory "recent-system-audio-pnp-events.csv"
$inlineEqStatusPath = Join-Path $OutputDirectory "inlineeq-runtime-status.txt"

Start-Transcript -Path $transcriptPath -Force | Out-Null

try {
    "=== INLINEEQ AUDIO STATE CAPTURE ==="
    "LABEL=$Label"
    "TIMESTAMP_LOCAL=$((Get-Date).ToString('o'))"
    "OUTPUT_DIRECTORY=$OutputDirectory"
    "POWERSHELL_VERSION=$($PSVersionTable.PSVersion)"
    "IS_64BIT_PROCESS=$([Environment]::Is64BitProcess)"

    if (-not [Environment]::Is64BitProcess) {
        throw "This capture must run in 64-bit Windows PowerShell."
    }

    $probeType = "InlineEqAudioV3.EndpointProbe" -as [type]

    if ($null -eq $probeType) {
        $source = @'
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;

namespace InlineEqAudioV3
{
    internal enum EDataFlow
    {
        eRender = 0,
        eCapture = 1,
        eAll = 2,
        EDataFlow_enum_count = 3
    }

    internal enum ERole
    {
        eConsole = 0,
        eMultimedia = 1,
        eCommunications = 2,
        ERole_enum_count = 3
    }

    [StructLayout(LayoutKind.Sequential)]
    internal struct PROPERTYKEY
    {
        public Guid fmtid;
        public uint pid;
    }

    [StructLayout(LayoutKind.Explicit)]
    internal struct PROPVARIANT
    {
        [FieldOffset(0)]
        public ushort vt;

        [FieldOffset(8)]
        public IntPtr pointerValue;
    }

    [ComImport]
    [Guid("A95664D2-9614-4F35-A746-DE8DB63617E6")]
    [InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
    internal interface IMMDeviceEnumerator
    {
        [PreserveSig]
        int EnumAudioEndpoints(
            EDataFlow dataFlow,
            uint dwStateMask,
            out IMMDeviceCollection devices);

        [PreserveSig]
        int GetDefaultAudioEndpoint(
            EDataFlow dataFlow,
            ERole role,
            out IMMDevice endpoint);

        [PreserveSig]
        int GetDevice(
            [MarshalAs(UnmanagedType.LPWStr)] string id,
            out IMMDevice device);

        [PreserveSig]
        int RegisterEndpointNotificationCallback(IntPtr client);

        [PreserveSig]
        int UnregisterEndpointNotificationCallback(IntPtr client);
    }

    [ComImport]
    [Guid("0BD7A1BE-7A1A-44DB-8397-CC5392387B5E")]
    [InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
    internal interface IMMDeviceCollection
    {
        [PreserveSig]
        int GetCount(out uint count);

        [PreserveSig]
        int Item(uint index, out IMMDevice device);
    }

    [ComImport]
    [Guid("D666063F-1587-4E43-81F1-B948E807363F")]
    [InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
    internal interface IMMDevice
    {
        [PreserveSig]
        int Activate(
            ref Guid iid,
            uint clsCtx,
            IntPtr activationParams,
            [MarshalAs(UnmanagedType.IUnknown)] out object interfacePointer);

        [PreserveSig]
        int OpenPropertyStore(
            uint stgmAccess,
            out IPropertyStore properties);

        [PreserveSig]
        int GetId(
            [MarshalAs(UnmanagedType.LPWStr)] out string id);

        [PreserveSig]
        int GetState(out uint state);
    }

    [ComImport]
    [Guid("886D8EEB-8CF2-4446-8D02-CDBA1DBDCF99")]
    [InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
    internal interface IPropertyStore
    {
        [PreserveSig]
        int GetCount(out uint count);

        [PreserveSig]
        int GetAt(uint index, out PROPERTYKEY key);

        [PreserveSig]
        int GetValue(ref PROPERTYKEY key, out PROPVARIANT value);

        [PreserveSig]
        int SetValue(ref PROPERTYKEY key, ref PROPVARIANT value);

        [PreserveSig]
        int Commit();
    }

    public sealed class EndpointRecord
    {
        public string Flow { get; set; }
        public string FriendlyName { get; set; }
        public string Id { get; set; }
        public uint StateValue { get; set; }
        public string State { get; set; }
        public bool DefaultConsole { get; set; }
        public bool DefaultMultimedia { get; set; }
        public bool DefaultCommunications { get; set; }
        public string CaptureError { get; set; }
    }

    public static class EndpointProbe
    {
        private const uint DEVICE_STATEMASK_ALL = 0x0000000F;
        private const uint STGM_READ = 0x00000000;

        private static readonly Guid CLSID_MMDeviceEnumerator =
            new Guid("BCDE0395-E52F-467C-8E3D-C4579291692E");

        private static readonly PROPERTYKEY PKEY_Device_FriendlyName =
            new PROPERTYKEY
            {
                fmtid = new Guid("A45C254E-DF1C-4EFD-8020-67D146A850E0"),
                pid = 14
            };

        [DllImport("ole32.dll")]
        private static extern int PropVariantClear(ref PROPVARIANT value);

        private static IMMDeviceEnumerator CreateEnumerator()
        {
            Type type = Type.GetTypeFromCLSID(CLSID_MMDeviceEnumerator, true);
            return (IMMDeviceEnumerator)Activator.CreateInstance(type);
        }

        private static string FormatHr(int hr)
        {
            return "0x" + unchecked((uint)hr).ToString("X8");
        }

        private static string StateName(uint state)
        {
            switch (state)
            {
                case 0x00000001:
                    return "ACTIVE";
                case 0x00000002:
                    return "DISABLED";
                case 0x00000004:
                    return "NOTPRESENT";
                case 0x00000008:
                    return "UNPLUGGED";
                default:
                    return "0x" + state.ToString("X8");
            }
        }

        private static void AddError(List<string> errors, string operation, int hr)
        {
            errors.Add(operation + "=" + FormatHr(hr));
        }

        private static string GetIdSafe(IMMDevice device, List<string> errors)
        {
            string id = "";
            int hr = device.GetId(out id);

            if (hr < 0)
            {
                AddError(errors, "GetId", hr);
                return "";
            }

            return id ?? "";
        }

        private static string GetFriendlyNameSafe(IMMDevice device, List<string> errors)
        {
            IPropertyStore store = null;
            PROPVARIANT value = new PROPVARIANT();
            bool valueInitialized = false;

            try
            {
                int hr = device.OpenPropertyStore(STGM_READ, out store);

                if (hr < 0 || store == null)
                {
                    AddError(errors, "OpenPropertyStore", hr);
                    return "";
                }

                PROPERTYKEY key = PKEY_Device_FriendlyName;
                hr = store.GetValue(ref key, out value);

                if (hr < 0)
                {
                    AddError(errors, "GetFriendlyName", hr);
                    return "";
                }

                valueInitialized = true;

                if (value.vt == 31 && value.pointerValue != IntPtr.Zero)
                {
                    return Marshal.PtrToStringUni(value.pointerValue);
                }

                if (value.vt == 8 && value.pointerValue != IntPtr.Zero)
                {
                    return Marshal.PtrToStringBSTR(value.pointerValue);
                }

                return "";
            }
            finally
            {
                if (valueInitialized)
                {
                    PropVariantClear(ref value);
                }

                if (store != null)
                {
                    Marshal.FinalReleaseComObject(store);
                }
            }
        }

        private static string GetDefaultId(
            IMMDeviceEnumerator enumerator,
            EDataFlow flow,
            ERole role)
        {
            IMMDevice device = null;

            try
            {
                int hr = enumerator.GetDefaultAudioEndpoint(flow, role, out device);

                if (hr < 0 || device == null)
                {
                    return "";
                }

                List<string> errors = new List<string>();
                return GetIdSafe(device, errors);
            }
            finally
            {
                if (device != null)
                {
                    Marshal.FinalReleaseComObject(device);
                }
            }
        }

        private static EndpointRecord ErrorRecord(
            string flowName,
            string friendlyName,
            string error)
        {
            return new EndpointRecord
            {
                Flow = flowName,
                FriendlyName = friendlyName,
                Id = "",
                StateValue = 0,
                State = "ERROR",
                DefaultConsole = false,
                DefaultMultimedia = false,
                DefaultCommunications = false,
                CaptureError = error
            };
        }

        private static void CaptureFlow(
            IMMDeviceEnumerator enumerator,
            EDataFlow flow,
            string flowName,
            List<EndpointRecord> records)
        {
            string consoleId = GetDefaultId(enumerator, flow, ERole.eConsole);
            string multimediaId = GetDefaultId(enumerator, flow, ERole.eMultimedia);
            string communicationsId = GetDefaultId(enumerator, flow, ERole.eCommunications);

            IMMDeviceCollection collection = null;

            try
            {
                int hr = enumerator.EnumAudioEndpoints(
                    flow,
                    DEVICE_STATEMASK_ALL,
                    out collection);

                if (hr < 0 || collection == null)
                {
                    records.Add(
                        ErrorRecord(
                            flowName,
                            "<EnumAudioEndpoints failed>",
                            "EnumAudioEndpoints=" + FormatHr(hr)));
                    return;
                }

                uint count = 0;
                hr = collection.GetCount(out count);

                if (hr < 0)
                {
                    records.Add(
                        ErrorRecord(
                            flowName,
                            "<GetCount failed>",
                            "GetCount=" + FormatHr(hr)));
                    return;
                }

                for (uint index = 0; index < count; ++index)
                {
                    IMMDevice device = null;

                    try
                    {
                        hr = collection.Item(index, out device);

                        if (hr < 0 || device == null)
                        {
                            records.Add(
                                ErrorRecord(
                                    flowName,
                                    "<Item " + index.ToString() + " failed>",
                                    "Item=" + FormatHr(hr)));
                            continue;
                        }

                        List<string> errors = new List<string>();

                        string id = GetIdSafe(device, errors);

                        uint stateValue = 0;
                        int stateHr = device.GetState(out stateValue);
                        string state = StateName(stateValue);

                        if (stateHr < 0)
                        {
                            AddError(errors, "GetState", stateHr);
                            state = "ERROR";
                            stateValue = 0;
                        }

                        string name = GetFriendlyNameSafe(device, errors);

                        if (String.IsNullOrEmpty(name))
                        {
                            name = "<unavailable>";
                        }

                        records.Add(
                            new EndpointRecord
                            {
                                Flow = flowName,
                                FriendlyName = name,
                                Id = id,
                                StateValue = stateValue,
                                State = state,
                                DefaultConsole =
                                    !String.IsNullOrEmpty(id) &&
                                    String.Equals(id, consoleId, StringComparison.OrdinalIgnoreCase),
                                DefaultMultimedia =
                                    !String.IsNullOrEmpty(id) &&
                                    String.Equals(id, multimediaId, StringComparison.OrdinalIgnoreCase),
                                DefaultCommunications =
                                    !String.IsNullOrEmpty(id) &&
                                    String.Equals(id, communicationsId, StringComparison.OrdinalIgnoreCase),
                                CaptureError = String.Join(";", errors.ToArray())
                            });
                    }
                    catch (COMException ex)
                    {
                        records.Add(
                            ErrorRecord(
                                flowName,
                                "<COM exception at item " + index.ToString() + ">",
                                "COMException=" + FormatHr(ex.ErrorCode)));
                    }
                    finally
                    {
                        if (device != null)
                        {
                            Marshal.FinalReleaseComObject(device);
                        }
                    }
                }
            }
            catch (COMException ex)
            {
                records.Add(
                    ErrorRecord(
                        flowName,
                        "<flow COM exception>",
                        "COMException=" + FormatHr(ex.ErrorCode)));
            }
            finally
            {
                if (collection != null)
                {
                    Marshal.FinalReleaseComObject(collection);
                }
            }
        }

        public static EndpointRecord[] Capture()
        {
            IMMDeviceEnumerator enumerator = null;

            try
            {
                enumerator = CreateEnumerator();
                List<EndpointRecord> records = new List<EndpointRecord>();

                CaptureFlow(enumerator, EDataFlow.eRender, "Render", records);
                CaptureFlow(enumerator, EDataFlow.eCapture, "Capture", records);

                return records.ToArray();
            }
            finally
            {
                if (enumerator != null)
                {
                    Marshal.FinalReleaseComObject(enumerator);
                }
            }
        }
    }
}
'@

        Add-Type -TypeDefinition $source -Language CSharp
    }

    Write-Output ""
    "=== PROCESS IDENTITY ==="

    $audioDg = @(Get-Process audiodg -ErrorAction SilentlyContinue)
    $voicemeeter = @(Get-Process voicemeeter8x64 -ErrorAction SilentlyContinue)

    $audioDg |
        Select-Object ProcessName,Id,StartTime,CPU,WorkingSet64 |
        Format-Table -AutoSize

    $voicemeeter |
        Select-Object ProcessName,Id,StartTime,CPU,WorkingSet64,Path |
        Format-List

    Write-Output ""
    "=== INLINEEQ MODULES IN POTATO ==="

    $inlineEqModules = @()
    $inlineEqModuleCaptureErrors = @()

    foreach ($process in $voicemeeter) {
        try {
            $inlineEqModules += @(
                $process.Modules |
                Where-Object {
                    $_.ModuleName -like 'InlineEq*'
                } |
                Select-Object @{
                    Name = 'ProcessId'
                    Expression = { $process.Id }
                },ModuleName,FileName
            )
        }
        catch {
            $inlineEqModuleCaptureErrors += $_.Exception.Message
        }
    }

    "INLINEEQ_MODULE_COUNT=$($inlineEqModules.Count)"

    $inlineEqModules |
        Format-Table -AutoSize

    "INLINEEQ_MODULE_CAPTURE_ERROR_COUNT=$($inlineEqModuleCaptureErrors.Count)"

    $inlineEqModuleCaptureErrors |
        ForEach-Object {
            "INLINEEQ_MODULE_CAPTURE_ERROR=$_"
        }

    Write-Output ""
    "=== WINDOWS AUDIO SERVICES ==="

    Get-Service Audiosrv,AudioEndpointBuilder |
        Select-Object Name,Status,StartType |
        Format-Table -AutoSize

    Write-Output ""
    "=== VOICEMEETER EXECUTABLE VERSION ==="

    foreach ($process in $voicemeeter) {
        if ($process.Path) {
            (Get-Item -LiteralPath $process.Path).VersionInfo |
                Select-Object FileName,FileVersion,ProductVersion,CompanyName |
                Format-List
        }
    }

    Write-Output ""
    "=== SIGNED AUDIO DRIVERS ==="

    $drivers = @(
        Get-CimInstance Win32_PnPSignedDriver |
        Where-Object {
            $_.DeviceName -match 'Voicemeeter|VB-Audio|Yamaha|Steinberg|UR22'
        } |
        Sort-Object DeviceName
    )

    $drivers |
        Select-Object DeviceName,Manufacturer,DriverVersion,DriverDate,InfName,DeviceID |
        Format-List

    $drivers |
        Select-Object DeviceName,Manufacturer,DriverVersion,DriverDate,InfName,DeviceID |
        Export-Csv -LiteralPath $driverCsvPath -NoTypeInformation -Encoding UTF8

    Write-Output ""
    "=== PNP MEDIA DEVICES ==="

    $pnpMedia = @(
        Get-PnpDevice -Class Media -ErrorAction SilentlyContinue |
        Where-Object {
            $_.FriendlyName -match 'Voicemeeter|VB-Audio|Yamaha|Steinberg|UR22'
        } |
        Sort-Object FriendlyName,InstanceId
    )

    $pnpMedia |
        Select-Object Status,Class,FriendlyName,InstanceId |
        Format-Table -AutoSize

    $pnpMedia |
        Select-Object Status,Class,FriendlyName,InstanceId |
        Export-Csv -LiteralPath $pnpMediaCsvPath -NoTypeInformation -Encoding UTF8

    Write-Output ""
    "=== PNP AUDIO ENDPOINT VIEW ==="

    $pnpEndpoints = @(
        Get-PnpDevice -Class AudioEndpoint -ErrorAction SilentlyContinue |
        Where-Object {
            $_.FriendlyName -match 'Voicemeeter|VB-Audio|Yamaha|Steinberg|UR22'
        } |
        Sort-Object FriendlyName,InstanceId
    )

    $pnpEndpoints |
        Select-Object Status,FriendlyName,InstanceId |
        Format-Table -AutoSize

    $pnpEndpoints |
        Select-Object Status,FriendlyName,InstanceId |
        Export-Csv -LiteralPath $pnpCsvPath -NoTypeInformation -Encoding UTF8

    Write-Output ""
    "=== DIRECT MMDEVICE ENDPOINT STATE ==="

    $endpointRecords = @([InlineEqAudioV3.EndpointProbe]::Capture())

    $relevantEndpoints = @(
        $endpointRecords |
        Where-Object {
            $_.FriendlyName -match 'Voicemeeter|VB-Audio|Yamaha|Steinberg|UR22'
        } |
        Sort-Object Flow,FriendlyName,Id
    )

    $relevantEndpoints |
        Select-Object Flow,State,StateValue,FriendlyName,DefaultConsole,DefaultMultimedia,DefaultCommunications,Id,CaptureError |
        Format-Table -AutoSize

    $endpointErrors = @(
        $endpointRecords |
        Where-Object {
            -not [string]::IsNullOrWhiteSpace($_.CaptureError)
        }
    )

    "MMDEVICE_CAPTURE_ERROR_COUNT=$($endpointErrors.Count)"

    $endpointErrors |
        Select-Object Flow,FriendlyName,Id,State,CaptureError |
        Format-List

    $endpointRecords |
        Select-Object Flow,State,StateValue,FriendlyName,DefaultConsole,DefaultMultimedia,DefaultCommunications,Id,CaptureError |
        Sort-Object Flow,FriendlyName,Id |
        Export-Csv -LiteralPath $endpointCsvPath -NoTypeInformation -Encoding UTF8

    $relevantEndpoints |
        Select-Object Flow,State,StateValue,FriendlyName,DefaultConsole,DefaultMultimedia,DefaultCommunications,Id,CaptureError |
        Export-Csv -LiteralPath $relevantEndpointCsvPath -NoTypeInformation -Encoding UTF8

    Write-Output ""
    "=== DEFAULT RENDER ENDPOINTS ==="

    $endpointRecords |
        Where-Object {
            $_.Flow -eq "Render" -and
            ($_.DefaultConsole -or $_.DefaultMultimedia -or $_.DefaultCommunications)
        } |
        Select-Object State,FriendlyName,DefaultConsole,DefaultMultimedia,DefaultCommunications,Id |
        Format-List

    Write-Output ""
    "=== INLINEEQ RUNTIME STATUS ==="

    $repo = Split-Path -Parent $PSScriptRoot
    $statusExe = Join-Path $repo "production\phase3-control-services-v0.12\build-x64\Release\InlineEqRuntimeStatus.exe"

    $statusClientPresent = Test-Path -LiteralPath $statusExe
    "INLINEEQ_STATUS_CLIENT_PRESENT=$statusClientPresent"

    if ($statusClientPresent) {
        $inlineEqStatusErrorPath = Join-Path $OutputDirectory "inlineeq-runtime-status.err.txt"

        $statusProcess = Start-Process `
            -FilePath $statusExe `
            -ArgumentList @("status") `
            -Wait `
            -PassThru `
            -NoNewWindow `
            -RedirectStandardOutput $inlineEqStatusPath `
            -RedirectStandardError $inlineEqStatusErrorPath

        "INLINEEQ_STATUS_EXIT_CODE=$($statusProcess.ExitCode)"

        if (Test-Path -LiteralPath $inlineEqStatusPath) {
            Get-Content -LiteralPath $inlineEqStatusPath
        }

        if (Test-Path -LiteralPath $inlineEqStatusErrorPath) {
            Get-Content -LiteralPath $inlineEqStatusErrorPath
        }
    }

    Write-Output ""
    "=== RECENT SYSTEM AUDIO / PNP EVENTS (LAST 90 MINUTES) ==="

    $eventStart = (Get-Date).AddMinutes(-90)

    $recentSystemEvents = @(
        Get-WinEvent -FilterHashtable @{
            LogName = 'System'
            StartTime = $eventStart
        } -ErrorAction SilentlyContinue |
        Where-Object {
            $_.ProviderName -match 'Audio|Kernel-PnP|UserPnp|DriverFrameworks|USB|Service Control Manager' -or
            $_.Message -match 'audio|Voicemeeter|VB-Audio|Yamaha|Steinberg|UR22'
        } |
        Sort-Object TimeCreated
    )

    $recentSystemEvents |
        Select-Object TimeCreated,Id,LevelDisplayName,ProviderName,Message |
        Format-List

    $recentSystemEvents |
        Select-Object TimeCreated,Id,LevelDisplayName,ProviderName,Message |
        Export-Csv -LiteralPath $systemEventCsvPath -NoTypeInformation -Encoding UTF8

    Write-Output ""
    "=== OUTPUT FILES ==="
    "TRANSCRIPT=$transcriptPath"
    "MMDEVICE_ENDPOINTS_ALL=$endpointCsvPath"
    "MMDEVICE_ENDPOINTS_RELEVANT=$relevantEndpointCsvPath"
    "SIGNED_AUDIO_DRIVERS=$driverCsvPath"
    "PNP_MEDIA_DEVICES=$pnpMediaCsvPath"
    "PNP_AUDIO_ENDPOINTS=$pnpCsvPath"
    "RECENT_SYSTEM_EVENTS=$systemEventCsvPath"

    if ($statusClientPresent) {
        "INLINEEQ_RUNTIME_STATUS=$inlineEqStatusPath"
    }

    "CAPTURE_COMPLETE=PASS"
}
finally {
    try {
        Stop-Transcript | Out-Null
    }
    catch {
    }
}
