# Optional Voicemeeter-free audio path - design options

Date: 2026-12-05
Status: research design only; no runtime change authorized

## Product distinction

InlineEQ ASIO itself does not require Voicemeeter.

For an application that already supports ASIO, the direct path is:

~~~text
ASIO application
  -> InlineEQ ASIO
  -> selected hardware ASIO backend
  -> audio interface
~~~

This path should be documented and tested as the first Voicemeeter-free mode.

Voicemeeter is currently needed for the validated **ordinary Windows/browser
audio** path because Chrome and most desktop applications render through the
Windows audio engine rather than opening an ASIO driver.

~~~text
Windows/browser audio
  -> Voicemeeter
  -> InlineEQ ASIO
  -> selected hardware ASIO backend
~~~

Do not remove this working route.

## Goal

Explore a second system-audio route that:

- keeps the existing ASIO proxy and DSP semantics;
- uses the original hardware ASIO driver as the output backend;
- does not require Voicemeeter;
- preferably remains entirely user-mode;
- does not require a signed kernel driver;
- remains compatible with an unsigned public InlineEQ application.

## Windows user-mode capture capabilities

Microsoft documents two relevant WASAPI mechanisms.

### Endpoint loopback

WASAPI loopback capture can capture the system mix being played through a
specific render endpoint.

Reference:
https://learn.microsoft.com/windows/win32/coreaudio/loopback-recording

This capture mode is shared-mode and tied to a render endpoint.

### Process loopback

Windows 10 build 20348 and later supports process-loopback activation using
`ActivateAudioInterfaceAsync` and
`VIRTUAL_AUDIO_DEVICE_PROCESS_LOOPBACK`.

It can include a selected process tree or exclude a selected process tree. The
Microsoft sample explicitly documents an exclusion mode that captures all
system audio except the specified process tree, and the capture is not tied to
one physical endpoint.

References:

- https://learn.microsoft.com/windows/win32/api/mmdeviceapi/nf-mmdeviceapi-activateaudiointerfaceasync
- https://learn.microsoft.com/windows/win32/api/audioclientactivationparams/ne-audioclientactivationparams-process_loopback_mode
- https://learn.microsoft.com/samples/microsoft/windows-classic-samples/applicationloopbackaudio-sample/

This makes a user-mode `InlineEQ Desktop Host` technically worth prototyping.

## Important unresolved routing problem

Loopback capture does **not** by itself prevent the original Windows render
stream from also reaching its selected output device.

Therefore a process-loopback-to-ASIO prototype must not be described as a
transparent system-output replacement until it proves a routing model with no
duplicate dry path.

Questions to resolve experimentally:

- Can all desired Windows sessions be captured while their original render is
  prevented from reaching the hardware?
- Can that be done using documented user-mode APIs only?
- Does endpoint/session volume or mute alter the captured signal in a way that
  breaks the approach?
- Can the capture and hardware-ASIO clocks remain stable without an
  asynchronous drift buffer?
- What minimum buffering is required at realistic 44.1/48/96/192 kHz rates?
- Can the design preserve the current project's zero-extra-FIFO latency goal,
  or does a desktop-host mode need an explicitly different latency contract?

Do not reuse the existing in-process ASIO callback-completion bridge for a
cross-API clock domain unless the timing model is proven.

## Virtual audio endpoint option

A custom virtual Windows playback endpoint would provide clean system routing,
but normal public x64 Windows kernel-driver deployment requires signed driver
packages / kernel-mode signing.

Microsoft driver-signing reference:
https://learn.microsoft.com/windows-hardware/drivers/install/driver-signing

That conflicts with the owner's current requirement that InlineEQ remain a
public unsigned application. A custom kernel virtual-audio driver is therefore
**not** the preferred near-term path.

An Audio Processing Object (APO) also moves the product into Windows audio
driver/component packaging rather than preserving the current simple unsigned
user-mode distribution.

## Recommended sequence

### Phase A - document direct ASIO mode

Confirm at least one non-Voicemeeter ASIO host can load `InlineEQ ASIO`
directly and exercise the hardware backend.

This is the lowest-risk no-Voicemeeter capability and requires no new audio
transport.

### Phase B - isolated desktop-host prototype

Build a separate experimental executable, not a modification of the accepted
v0.39 proxy:

~~~text
InlineEqDesktopHost.exe
~~~

Prototype:

~~~text
Windows process-loopback capture
  -> explicit format/rate conversion boundary if required
  -> existing InlineEQ DSP core or shared filter library
  -> hardware ASIO host/output
~~~

The experiment must be isolated from canonical ASIO registration.

### Phase C - decide product viability

Only promote desktop-host mode if it demonstrates:

- no duplicate dry output;
- bounded and measured latency;
- stable long-duration clock behavior;
- clean sample-rate changes;
- clean shutdown/restart;
- safe exclusive ownership of the hardware ASIO backend;
- no mandatory kernel driver;
- acceptable behavior with browsers and common desktop applications.

If these conditions cannot be met without a virtual audio endpoint or
asynchronous buffering, retain Voicemeeter as the supported system-audio bridge
and keep direct ASIO mode as the no-Voicemeeter option for ASIO applications.

## Non-goals

Do not:

- remove Voicemeeter compatibility;
- patch Yamaha/Steinberg drivers;
- ship an unsigned kernel driver;
- silently install a third-party virtual cable;
- claim system-wide replacement based only on successful loopback capture.
