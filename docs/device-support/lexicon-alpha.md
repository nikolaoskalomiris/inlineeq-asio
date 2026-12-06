# Lexicon Alpha USB device dossier

Status: characterization closed; usable with documented Voicemeeter panel caveat  
Opened: 2026-12-06  
Purpose: preserve the complete Alpha investigation so future contributors can
continue without repeating package inspection or owner tests.

## Current conclusion

**Confirmed:** the Lexicon Alpha works as ordinary Windows playback/capture on
current Windows without the legacy Lexicon package. Its audio interface
MI_00 binds to the Microsoft USB-audio stack.

**Confirmed:** the original 64-bit AlphaAsio.dll from Lexicon driver package
2.7 can be registered by itself and used as a functional ASIO backend. The
original vendor control panel is embedded in that DLL and opens successfully
when the driver is instantiated standalone.

**Confirmed:** Voicemeeter -> InlineEQ ASIO -> Alpha ASIO has successfully run
at both 44.1 kHz and 48 kHz, including a 48 kHz / 64-sample host buffer.

**Confirmed:** opening the Alpha vendor control panel through InlineEQ while
the backend is live inside Voicemeeter has crashed Voicemeeter twice. Do not
repeat that live-panel test casually. The crash mechanism is not yet proven.

The preferred practical direction remains a minimal local x64 ASIO
registration helper, not a replacement Lexicon control panel or a custom
kernel driver.

### Closure decision - 2026-12-06

The Alpha investigation is closed as a device-support characterization task.

Accepted practical state:

- normal Windows class-compliant audio works;
- minimal x64 Alpha ASIO registration works;
- 44.1/48 kHz ASIO streaming works;
- 48 kHz / 64-sample host operation through InlineEQ works;
- DT770 EQ through InlineEQ works;
- the Alpha vendor panel works correctly in Cubase 14;
- the Alpha vendor panel crashes Voicemeeter on close/Cancel even without
  InlineEQ, so that panel path is documented as a Voicemeeter/legacy-driver
  compatibility caveat rather than an InlineEQ defect.

No further Alpha-specific development is currently justified. The device can
remain in service as-is. Reopen this dossier only if a concrete Alpha use case,
new runtime evidence, or a regression in InlineEQ requires it.

### Buffering lesson for future devices

Do not generalize the Alpha's two independent controls into a universal ASIO
rule.

For Alpha, owner evidence proves:

~~~text
host createBuffers() block size
    !=
Alpha Audio Buffering / getLatencies() driver-side latency setting
~~~

Other ASIO drivers may expose a vendor "Buffer Size" control that directly
selects the ASIO block size accepted/reported to the host, while still others
may add separate USB safety buffers, streaming buffers, latency modes, or
firmware/DSP queues.

Future device characterization must therefore identify each layer empirically:

1. ASIO createBuffers() block size;
2. getBufferSize() constraints/preferred value;
3. getLatencies() input/output values;
4. vendor-panel controls and whether they alter 1, 2, 3, or an additional
   internal transport queue;
5. host-side resampling or virtual-I/O buffering.

The reusable lesson is "multiple latency/buffering layers may exist", not
"host buffer and vendor buffer are always different".

## Hardware / clean Windows baseline

Device hardware identity observed on the owner Windows machine:

~~~text
USB\VID_1210&PID_000A
~~~

Composite parent:

~~~text
Service:       usbccgp
INF:           usb.inf
Provider:      Microsoft
Driver version: 10.0.26100.9818
~~~

### MI_00 - audio function

**Confirmed owner runtime evidence:**

~~~text
USB\VID_1210&PID_000A&MI_00
Class:         MEDIA
Service:       usbaudio
INF:           wdma_usb.inf
INF section:   USBAudio
Provider:      Microsoft
Driver version: 10.0.26100.9974
Signed:        Microsoft Windows
GenericDriverInstalled: True
~~~

Ordinary Windows playback/capture works before any Lexicon driver package is
installed.

The MI_00 bus relations expose both render and capture MMDevice children. One
friendly endpoint observed directly was:

~~~text
Lexicon Alpha In/Out (USB Audio Device)
~~~

### MI_04 - auxiliary function

**Confirmed:** the composite device also exposes:

~~~text
USB\VID_1210&PID_000A&MI_04
Compatible class: FE / subclass 01 / protocol 00
~~~

On the clean Windows baseline it is present but unbound and reports an error
state.

**Strongly supported:** this is the auxiliary firmware/DFU path targeted by the
Lexicon package's LexiDFU1.inf. It is not required for the already-working
Windows audio endpoint or for the minimal ASIO result established below.

## Official Lexicon package static analysis

Source package supplied by the owner:

~~~text
AlphaDriverInstaller.exe
bytes: 15084648
SHA256: A849DBED929AC40F58ADE53D98F8E49B131C87A667953853F1AFDD7531F3B227
~~~

The executable is an old signed PE wrapper with an appended 7-Zip SFX payload.
It was extracted and inspected statically; it was not executed for the minimal
ASIO test.

Relevant payload includes:

- x64 and x86 AlphaAsio.dll;
- LexiUsb2.inf for the audio interface;
- LexiDFU1.inf and catalog for MI_04;
- legacy WDF/WinUSB co-installers;
- installer/bootstrapper resources;
- manuals/help;
- a legacy 32-bit ceusbaud.sys resource that is not referenced by the active
  LexiUsb2.inf path observed during inspection.

LexiUsb2.inf ultimately references Microsoft's USBAUDIO.sys for the audio
service. No proprietary Lexicon audio kernel driver is required by the
minimal path proven on the owner machine.

### x64 Alpha ASIO binary

~~~text
AlphaAsio.dll
Architecture:   x64
Bytes:          297984
FileVersion:    2.1.0.0
ProductVersion: 2.7.0.0
SHA256:         1D2309656EF5FC9BCD0F6DA6B32C580846E9FB88DE6AED9C7D389190865387A1
~~~

### x86 Alpha ASIO binary

~~~text
AlphaAsio.dll
Architecture:   x86
Bytes:          286208
FileVersion:    2.1.0.0
ProductVersion: 2.7.0.0
SHA256:         26FDEB1F3EE5A1144A6D6AA3248373B3622A2B66202DB96FF00BCEED85B0FBF7
~~~

The x86 binary has not been functionally qualified in this investigation.

## Alpha ASIO architecture

Static inspection of the x64 DLL found Kernel Streaming/WDM-oriented code and
symbols, including CKsAudFilter / CKsFilter, KSPROPERTY_PIN operations,
DeviceIoControl and SetupDi enumeration.

**Confirmed:** the DLL does not import WinUSB.dll.

**Strongly supported:** normal Alpha ASIO streaming is a user-mode ASIO layer
over the Windows audio/KS path for MI_00, not a direct WinUSB audio transport.

Conceptual path established by the current evidence:

~~~text
ASIO host
  -> AlphaAsio.dll
  -> Windows Kernel Streaming / Microsoft USB audio
  -> Lexicon Alpha MI_00
~~~

## Minimal x64 registration

The owner copied the verified x64 DLL to:

~~~text
C:\Program Files\Lexicon Alpha ASIO Test\AlphaAsio.dll
~~~

It was registered with the 64-bit System32 regsvr32. Registration returned
exit code 0.

ASIO identity:

~~~text
HKLM\SOFTWARE\ASIO\Alpha ASIO driver

CLSID       = {A451181F-E554-4F50-A06B-DBA04B4222BD}
Description = Alpha ASIO
~~~

COM identity:

~~~text
HKLM\SOFTWARE\Classes\CLSID\{A451181F-E554-4F50-A06B-DBA04B4222BD}
(default) = Alpha ASIO

...\InprocServer32
(default)       = c:\program files\lexicon alpha asio test\alphaasio.dll
ThreadingModel  = Apartment
~~~

The DLL exports normal self-registration entry points including
DllRegisterServer and DllUnregisterServer.

**Confirmed:** the legacy Lexicon installer, MI_04 DFU driver and old
co-installers were not required to obtain this working x64 ASIO registration.

### Future helper packaging

The intended local-machine convenience package, if retained, is conceptually:

~~~text
Lexicon Alpha ASIO\
  AlphaAsio.dll
  Register-Alpha-ASIO.cmd
  Unregister-Alpha-ASIO.cmd
  Register-Alpha-ASIO.ps1
  Unregister-Alpha-ASIO.ps1
~~~

The PowerShell layer should verify the exact DLL SHA256 and CLSID before
changing registration.

**Important:** technical sufficiency does not grant redistribution rights.
Do not commit or publish Lexicon's DLL until its redistribution terms are
explicitly reviewed.

## ASIO capability probe

The current InlineEQ read-only sample-rate capability probe was run directly
against Alpha ASIO.

Observed:

~~~text
BACKEND_DRIVER_NAME=Alpha ASIO
CURRENT_SAMPLE_RATE=44100.000000

BUFFER_MIN=64
BUFFER_MAX=2048
BUFFER_PREFERRED=512
BUFFER_GRANULARITY=-1

INPUT_CHANNELS=2
OUTPUT_CHANNELS=2

RATE_44100_SUPPORTED=1
RATE_48000_SUPPORTED=1

RATE_88200_SUPPORTED=0
RATE_96000_SUPPORTED=0
RATE_176400_SUPPORTED=0
RATE_192000_SUPPORTED=0
~~~

Probe result:

~~~text
SAMPLE_RATE_CAPABILITY_PROBE=PASS
BUFFER_SIZE_CAPABILITY_PROBE=PASS
~~~

**Confirmed:** 44.1 and 48 kHz are the supported rates exposed by the ASIO
driver in this test. The ASIO buffer constraint is 64..2048 with power-of-two
granularity and a reported preferred size of 512.

Do not equate BUFFER_PREFERRED with the vendor panel's Audio Buffering slider.
The owner later proved they are distinct settings.

## Original Lexicon control panel

The control panel is embedded inside AlphaAsio.dll and is reached through the
standard ASIO controlPanel() method.

Standalone initialization through InlineEqBackendPanelLauncher.exe succeeded.

Observed UI:

- Audio Buffering slider;
- Low Latency to High Stability labels;
- latency value in milliseconds;
- Sample Rate static/status text;
- Build Info: 2.7.0;
- OK and Cancel.

At 44.1 kHz the six slider positions are:

~~~text
5.6 ms
10.0 ms
18.7 ms
36.1 ms
70.9 ms
140.6 ms
~~~

The driver stores configuration per host executable:

~~~text
HKCU\Software\Lexicon\Alpha ASIO driver\<host-exe-name>
~~~

Observed values:

~~~text
SampleRate
SampleWordSize
Latency
~~~

The latency mapping was explicitly established:

~~~text
5.6 ms   -> Latency 0
10.0 ms  -> Latency 1
18.7 ms  -> Latency 2
36.1 ms  -> Latency 3
70.9 ms  -> Latency 4
140.6 ms -> Latency 5
~~~

Example standalone-launcher profile after selecting 5.6 ms:

~~~text
HKCU\Software\Lexicon\Alpha ASIO driver\InlineEqBackendPanelLauncher.exe

SampleRate     = 44100
SampleWordSize = 3
Latency        = 0
~~~

Do not interpret SampleWordSize=3 as a byte count without additional evidence;
it is an internal driver enum in this context.

## Host-selected sample rate and ASIO buffer are separate from Alpha latency

The owner configured Voicemeeter Potato x64 to request:

~~~text
Preferred sample rate: 48000
ASIO SR:               use preferred sample rate
ASIO buffer:           64 samples
~~~

Voicemeeter accepted the configuration through InlineEQ ASIO -> Alpha ASIO.

The Alpha per-host profile then contained:

~~~text
HKCU\Software\Lexicon\Alpha ASIO driver\voicemeeter8x64.exe

SampleRate     = 48000
SampleWordSize = 3
Latency        = 3
~~~

**Confirmed:** the host ASIO block size can be 64 samples while the Alpha
driver's own latency preference remains Latency=3 / 36.1 ms. These are separate
controls and must not be conflated.


### Alpha latency semantics from getLatencies()

The InlineEQ runtime log gives a direct interpretation of the vendor slider.

At 44.1 kHz with the Alpha preference at Latency=3 / 36.1 ms:

~~~text
getLatencies:
inLatency  = 1591 samples
outLatency = 1591 samples

1591 / 44100 * 1000 = 36.08 ms
~~~

This matches the panel's displayed 36.1 ms to rounding precision.

At 48 kHz with the same per-host Latency=3 preference:

~~~text
getLatencies:
inLatency  = 1596 samples
outLatency = 1596 samples

1596 / 48000 * 1000 = 33.25 ms
~~~

The 1596-sample latency remained in place while Voicemeeter used a 64-sample
ASIO host buffer.

**Confirmed:** the Alpha Audio Buffering slider controls/reports a driver-side
latency quantity reflected by ASIO getLatencies(). It does not directly set the
ASIO host buffer passed to createBuffers().

**Strongly supported:** the panel's millisecond display is rate-dependent. The
same Latency index should display a shorter millisecond value at 48 kHz than at
44.1 kHz. The exact 48 kHz panel text has not yet been observed because live
panel operation is currently unsafe.

## InlineEQ live hardware-panel behavior

Relevant production source:

- ../../production/phase5-release-universal-v0.39/src/BackendPanelClient.cpp
- ../../production/phase5-release-universal-v0.39/src/BackendPanelControl.h
- ../../production/phase5-release-universal-v0.39/src/YamahaA1InlineEQProxy.cpp

When a live InlineEQ backend exists, the Control Panel requests the vendor panel
through the live backend dispatcher in the ASIO host process.

The proxy's live handler calls:

~~~text
backend_->controlPanel()
~~~

without first explicitly stopping or disposing the active backend stream.

The proxy also forwards backend asioMessage callbacks to the host when host
callbacks are available.

This is important for the Alpha crash investigation because an old vendor panel
may emit reset/reconfiguration notifications while controlPanel() is still on
the stack.

## Live-panel crash evidence - 2026-12-06

Immutable evidence record: [2026-12-06-lexicon-alpha-live-panel-crash.md](../evidence/2026-12-06-lexicon-alpha-live-panel-crash.md)

### Owner observation

With Voicemeeter Potato x64 using A1 = InlineEQ ASIO and Alpha ASIO selected as
the InlineEQ backend:

1. the owner opened the InlineEQ Hardware Panel;
2. audio stopped momentarily;
3. changing Alpha Audio Buffering from 36.1 ms to 5.6 ms caused the displayed
   number to become malformed (approximately "$.5 ms");
4. Voicemeeter and the Alpha panel crashed;
5. after restarting Voicemeeter, opening the Hardware Panel again and pressing
   Cancel without changing a value crashed Voicemeeter again.

The second crash weakens the theory that 5.6 ms itself is invalid. The failure
surface is the live control-panel lifecycle.

### Windows Application Error

Two Application Error events were captured:

~~~text
2026-12-06 09:50:20
Faulting application: voicemeeter8x64.exe 3.1.2.2
Faulting module:      unknown
Exception code:       0xc0000005
Fault offset:         0x0000000000000000

2026-12-06 09:57:36
Faulting application: voicemeeter8x64.exe 3.1.2.2
Faulting module:      unknown
Exception code:       0xc0000005
Fault offset:         0x0000000000000000
~~~

Because the faulting module is unknown, this does not establish whether the bad
instruction originates in AlphaAsio.dll, InlineEQ, or Voicemeeter.

### InlineEQ log boundary

The log records:

~~~text
backend panel live request begin sequence=1 ... streamActive=1
~~~

but there is no corresponding:

~~~text
backend panel live request end ...
~~~

before the current stream is stopped, buffers are disposed and the proxy object
is destroyed.

That is strong evidence that the host/backend lifecycle changed while the live
controlPanel() request was still unresolved.

### Steady-state stream evidence around the investigation

The same log proves successful steady-state streaming independently of the
panel crash.

At 48 kHz / 64 samples:

~~~text
EQ prepared ... sampleRate=48000.000000 bufferSize=64
createBuffers ... rc=0 ... inLatency=1596 outLatency=1596
start rc=0
~~~

One captured interval processed 140013 callbacks with:

~~~text
avgUs=103.608
maxUs=363.600
deadlineUs=1333.333
misses=0
~~~

A prior 48 kHz / 64 interval also had zero deadline misses.

Therefore do not classify the Alpha as unable to stream at 48 kHz / 64 merely
because the live control panel crashes.

Several teardown sequences later record stop rc=-997 followed by successful
disposeBuffers. Standard ASIO error enumeration assigns -997 to
ASE_InvalidMode (hardware in a bad mode or used in a bad mode). This is
consistent with teardown/reconfiguration timing but does not identify which
component caused the bad lifecycle state.

## Current test matrix

| Path | Result |
| --- | --- |
| Windows class-compliant playback/capture, no Lexicon package | PASS |
| Register only verified x64 AlphaAsio.dll | PASS |
| Standalone Alpha controlPanel() | PASS |
| ASIO capability probe | PASS |
| 44.1 kHz / 512 through Voicemeeter -> InlineEQ -> Alpha | PASS |
| 48 kHz / 512 through Voicemeeter -> InlineEQ -> Alpha | PASS |
| 48 kHz / 64 through Voicemeeter -> InlineEQ -> Alpha | PASS |
| InlineEQ Hardware Panel while Voicemeeter/Alpha stream active | CRASH observed twice |
| Voicemeeter direct -> Alpha ASIO live vendor panel, without InlineEQ | CRASH on Cancel |
| Cubase 14 -> Alpha ASIO live vendor panel | PASS |
| x86 Alpha ASIO | NOT YET TESTED |
| MI_04 / DFU installation | NOT REQUIRED / NOT TESTED |

## Cubase 14 direct-host discriminator - PASS

The owner tested Alpha ASIO directly in Cubase 14 with the vendor panel opened
through Cubase.

Observed:

- Alpha control panel opened normally;
- Audio Buffering slider changes worked;
- Cubase-reported input/output latency changed correctly with the slider;
- the reported millisecond timing matched the Lexicon panel slider values;
- OK completed normally;
- Cancel completed normally;
- no crash occurred.

**Confirmed:** AlphaAsio.dll controlPanel() is not generally broken under an
active ASIO host.

**Confirmed:** the vendor Audio Buffering slider represents the latency exposed
to the ASIO host; Cubase's reported input/output latency tracks the panel values.

**Strongly supported:** the crash is specific to the Voicemeeter <-> legacy
AlphaAsio.dll control-panel interaction rather than a general Alpha driver
failure or an InlineEQ failure.

This does not prove which side violates or mishandles the lifecycle contract.
The practical compatibility boundary is now:

~~~text
Voicemeeter Potato 3.1.2.2 <-> AlphaAsio.dll 2.7 controlPanel()
~~~

Cubase 14 provides the control condition showing that the same Alpha ASIO DLL
and panel can operate correctly in another active ASIO host.

## Relationship to the pre-existing InlineEQ stream-stop issue

The owner has previously observed occasional ASIO stream loss with the Yamaha
UR22mkII path as well. That investigation was left Unknown after extensive
testing, with evidence pointing toward a host/lifecycle boundary rather than a
proven InlineEQ DSP fault.

Do not automatically merge that general intermittent stream-loss issue with the
Alpha live-panel crash. They may share a lifecycle mechanism, but that remains
unproven.

## Current frontier

### Confirmed

- Clean Windows audio works through Microsoft usbaudio on MI_00.
- MI_04 is present but unbound in the clean baseline.
- The verified x64 AlphaAsio.dll can be registered and used without the legacy
  Lexicon installer.
- Original Alpha control panel works standalone.
- Alpha ASIO reports 2 input / 2 output channels.
- Alpha ASIO advertises 44.1 and 48 kHz.
- Buffer capability reports min 64, max 2048, preferred 512, granularity -1.
- Alpha latency slider values map sequentially to registry indices 0..5.
- Alpha settings are persisted per host executable.
- Voicemeeter/InlineEQ/Alpha has streamed at 48 kHz / 64 samples.
- Host ASIO block size and Alpha internal Latency preference are separate.
- Live Hardware Panel through the active Voicemeeter/InlineEQ graph has crashed
  Voicemeeter twice.
- Voicemeeter direct -> Alpha ASIO, with InlineEQ removed from the graph, also
  crashes when the Alpha vendor panel is opened through Voicemeeter and Cancel
  is pressed.
- The Windows crash records are 0xc0000005 access violations with unknown
  faulting module and null fault offset.
- The failing InlineEQ log contains live panel request begin with streamActive=1
  and no matching request-end before teardown.

### Strongly supported

- MI_04 is the auxiliary Lexicon DFU path and is not required for normal ASIO
  streaming.
- The live-panel failure is a lifecycle/re-entrancy compatibility problem
  rather than an invalid 5.6 ms setting.
- InlineEQ is not required for the Alpha control-panel crash; the failure
  reproduces in direct Voicemeeter -> Alpha ASIO operation.
- Because Cubase 14 opens, changes and closes the same Alpha panel correctly,
  the failure is specific to the Voicemeeter <-> AlphaAsio.dll interaction,
  not a general Alpha control-panel defect.
- Calling the legacy Alpha control panel while an active host graph is allowed
  to reconfigure/reset is the relevant failure boundary.

### Hypothesis

AlphaAsio.dll may emit an ASIO reset/buffer/configuration notification during
panel change or close. InlineEQ forwards backend asioMessage callbacks to
Voicemeeter. Voicemeeter may then tear down or recreate the proxy/backend while
Alpha controlPanel() is still executing, producing a stale/null call path.

This is plausible but not proven. The current Windows crash event does not name
the faulting module.

### Unknown

- Which component executes the faulting instruction in the Voicemeeter crash.
- Which exact ASIO notification or lifecycle transition differs between Cubase
  and Voicemeeter during Alpha control-panel close/reconfiguration.
- Whether the general intermittent Voicemeeter/InlineEQ stream-stop issue and
  the Alpha panel crash share a root cause.
- Whether x86 Alpha ASIO is useful/needed for any supported workflow.
- Whether Lexicon permits redistribution of AlphaAsio.dll outside its original
  installer.

## Post-reboot aligned-rate baseline - 2026-12-06

The owner rebooted and deliberately removed the previous UR22mkII-era virtual
I/O rate mismatch before continuing Alpha tests.

Current Windows / Voicemeeter setup:

- Voicemeeter Preferred Main SampleRate: 48 kHz;
- Alpha ASIO A1 accepted 48 kHz / 64 samples directly;
- the Windows Lexicon Alpha playback endpoint was disabled in Windows audio
  settings so ordinary Windows applications cannot bypass Voicemeeter through
  that endpoint;
- Voicemeeter Input is the Windows default playback endpoint;
- Voicemeeter AUX and VAIO3 remain application-specific routes;
- the Voicemeeter virtual Windows endpoints used for this test were changed
  from the previous 96 kHz UR22mkII-era configuration to 48 kHz.

**Confirmed owner runtime evidence:** after switching A1 back to InlineEQ ASIO
with Alpha ASIO as backend, DT770 EQ processing works and the InlineEQ control
panel works while a YouTube radio stream is playing. The vendor Hardware Panel
was deliberately not opened.

**Strongly supported:** disabling the Lexicon endpoint in Windows Sound settings
did not disable the physical Alpha ASIO path. Alpha ASIO remains functional,
so the change is scoped to the Windows/MMDevice endpoint rather than removing
the underlying device from the ASIO/KS path.

### Voicemeeter native Alpha control-panel path

The current Voicemeeter Potato 3.1.2.2 user manual documents that when an ASIO
device is selected as output A1, its ASIO control panel can be opened from
System Settings / Options by clicking the A1 main device name.

Therefore the next direct-host discriminator does not require a custom helper:

~~~text
Voicemeeter A1 = Alpha ASIO
-> System Settings / Options
-> click the OUT A1 ASIO device name
-> Alpha controlPanel()
~~~

This is preferable to launching a second Alpha COM/ASIO instance from an
external helper because it exercises Voicemeeter's own active-A1 control-panel
path.

The Voicemeeter Remote API documentation exposes A1 ASIO device selection,
preferred sample rate and ASIO buffer parameters, but no documented remote
parameter for opening the A1 vendor control panel was identified in the current
API documentation review.

## Next bounded tests

Do not repeat the crashing live-panel path until evidence collection is ready.

The second-host discriminator is complete: Cubase 14 is stable while
Voicemeeter crashes.

No InlineEQ code change is justified for this specific crash because InlineEQ
is not part of the minimum reproducer.

Further work is optional and should only be done if root-cause attribution is
valuable. The highest-value next evidence would be:

1. capture the ASIO message/reset sequence around Alpha controlPanel() in
   Cubase versus Voicemeeter, or
2. obtain a crash dump/call stack for the Voicemeeter failure.

For practical use, treat the Alpha vendor panel as unsafe only when Alpha ASIO
is hosted by Voicemeeter. Configure Alpha latency from a host where the panel
is known to work, or change the per-host Voicemeeter registry profile while
Voicemeeter is closed after separately validating that workflow.

## Practical deployment direction

For the owner's own x64 Windows installations, the current evidence favors:

~~~text
Microsoft inbox USB audio driver
+ verified original x64 AlphaAsio.dll
+ bounded register/unregister helpers
~~~

Do not install MI_04/DFU, old WDF/WinUSB co-installers, ceusbaud.sys or the full
legacy installer unless a future test establishes a concrete requirement.
