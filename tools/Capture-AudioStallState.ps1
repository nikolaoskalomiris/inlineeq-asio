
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

    $probeType = "InlineEqAudioV2.EndpointProbe" -as [type]

    if ($null -eq $probeType) {
        $source = @'
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;

namespace InlineEqAudioV2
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

        private static string GetId(IMMDevice device)
        {
            string id;
            int hr = device.GetId(out id);
            Marshal.ThrowExceptionForHR(hr);
            return id;
        }

        private static string GetFriendlyName(IMMDevice device)
        {
            IPropertyStore store = null;
            PROPVARIANT value = new PROPVARIANT();

            try
            {
                int hr = device.OpenPropertyStore(STGM_READ, out store);
                Marshal.ThrowExceptionForHR(hr);

                PROPERTYKEY key = PKEY_Device_FriendlyName;
                hr = store.GetValue(ref key, out value);
                Marshal.ThrowExceptionForHR(hr);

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
                PropVariantClear(ref value);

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

                return GetId(device);
            }
            finally
            {
                if (device != null)
                {
                    Marshal.FinalReleaseComObject(device);
                }
            }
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

                Marshal.ThrowExceptionForHR(hr);

                uint count;
                hr = collection.GetCount(out count);
                Marshal.ThrowExceptionForHR(hr);

                for (uint index = 0; index < count; ++index)
                {
                    IMMDevice device = null;

                    try
                    {
                        hr = collection.Item(index, out device);
                        Marshal.ThrowExceptionForHR(hr);

                        uint state;
                        hr = device.GetState(out state);
                        Marshal.ThrowExceptionForHR(hr);

                        string id = GetId(device);
                        string name = GetFriendlyName(device);

                        records.Add(
                            new EndpointRecord
                            {
                                Flow = flowName,
                                FriendlyName = name,
                                Id = id,
                                StateValue = state,
                                State = StateName(state),
                                DefaultConsole = String.Equals(id, consoleId, StringComparison.OrdinalIgnoreCase),
                                DefaultMultimedia = String.Equals(id, multimediaId, StringComparison.OrdinalIgnoreCase),
                                DefaultCommunications = String.Equals(id, communicationsId, StringComparison.OrdinalIgnoreCase)
                            });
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

    $endpointRecords = @([InlineEqAudioV2.EndpointProbe]::Capture())

    $relevantEndpoints = @(
        $endpointRecords |
        Where-Object {
            $_.FriendlyName -match 'Voicemeeter|VB-Audio|Yamaha|Steinberg|UR22'
        } |
        Sort-Object Flow,FriendlyName,Id
    )

    $relevantEndpoints |
        Select-Object Flow,State,StateValue,FriendlyName,DefaultConsole,DefaultMultimedia,DefaultCommunications,Id |
        Format-Table -AutoSize

    $endpointRecords |
        Select-Object Flow,State,StateValue,FriendlyName,DefaultConsole,DefaultMultimedia,DefaultCommunications,Id |
        Sort-Object Flow,FriendlyName,Id |
        Export-Csv -LiteralPath $endpointCsvPath -NoTypeInformation -Encoding UTF8

    $relevantEndpoints |
        Select-Object Flow,State,StateValue,FriendlyName,DefaultConsole,DefaultMultimedia,DefaultCommunications,Id |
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
        & $statusExe status 2>&1 |
            Tee-Object -FilePath $inlineEqStatusPath

        "INLINEEQ_STATUS_EXIT_CODE=$LASTEXITCODE"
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
