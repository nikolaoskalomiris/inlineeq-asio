# Prototype validation evidence - 2026-12-03

## Evidence labels

### Confirmed - 64-sample Yamaha path without Remote output insert

With Voicemeeter Potato A1 using Yamaha Steinberg USB ASIO at 96 kHz / Low Latency, playback was clean at 64 samples when the Mixomo `VoicemeeterClient.exe` output-insert client was stopped.

### Confirmed - Remote output-insert boundary causes artifacts at 64

A custom minimal output-insert probe registered the same `VBVMR_AUDIOCALLBACK_OUT` callback but performed only pass-through copying. It reported:

```text
sampleRate=96000
blockSize=64
```

Playback was not clean while that callback was active and became clean again as soon as the probe stopped.

This isolated the failure away from EqAPO native filters and Float64 DSP.

### Confirmed - transparent ASIO proxy remains clean at 64

`Yamaha A1 Inline EQ Proxy v0.2` opened the Yamaha backend first at 256, then after a live control-panel change reopened at 64:

```text
backend opened ... sr=96000 ... min=64 max=64 pref=64 gran=0 ... in=2 out=2
createBuffers ... bufferSize=64
createBuffers -> rc=0 ... inLatency=224 outLatency=224
start rc=0
```

Playback remained clean.

### Confirmed - v0.4 DT770 EQ A/B

`Yamaha A1 Inline EQ Proxy v0.4` initialized at:

```text
sr=96000
min=max=pref=64
gran=0
bufferSize=64
input/output latency=224/224
sampleType=18 (ASIOSTInt32LSB)
output entries=2,3
```

The control utility reported `DT770 inline EQ: ON/OFF`, and the user confirmed an audible EQ change during live A/B switching while the 64-sample stream remained clean.

## Validated binary identities

### v0.4 ASIO proxy DLL

```text
YamahaA1InlineEQProxy.dll
SHA256 9B921A3849624C8CC6DE0232F8A80E391DEAE8C5BFA3469B08DC4FC4AC21D18E
```

### v0.4 control utility

```text
YamahaInlineEQControl.exe
SHA256 4816212139E4152E652A804190763C509D61BBD42E53052CB67A2BD82225B0EE
```

### v0.4 source package originally supplied

```text
Yamaha_A1_InlineEQ_Proxy_v0_4.zip
SHA256 7AD1BB830FDCA1059680BF42349B44189A6BFCC620B0F5C0B4EC8B260349A89A
```

The repository prototype snapshot incorporates two script-only corrections discovered after that package was built: the control-EXE reporting path in `build.ps1` and v0.4 log cleanup in `register-proxy.ps1`. These do not alter the validated audio/DSP source used for the pinned binaries.

## DT770 profile in the proven prototype

```text
Preamp: -5.8 dB
Filter 1:  PK  47 Hz     -9.9 dB  Q 0.29
Filter 2:  LSC 105 Hz    +5.5 dB  Q 0.71
Filter 3:  PK  207 Hz    +7.0 dB  Q 1.50
Filter 4:  PK  970 Hz    -0.7 dB  Q 2.00
Filter 5:  PK  2600 Hz   -2.6 dB  Q 1.70
Filter 6:  HSC 3000 Hz   +1.0 dB  Q 0.35
Filter 7:  PK  3650 Hz   +5.0 dB  Q 1.50
Filter 8:  PK  6000 Hz   -4.5 dB  Q 1.40
Filter 9:  PK  10000 Hz  -6.0 dB  Q 1.70
Filter 10: HSC 10000 Hz  -4.0 dB  Q 0.71
```

The combined filter response was calculated to peak at about +5.44 dB before preamp. The -5.8 dB preamp therefore preserves approximately 0.36 dB digital headroom at the final Int32 conversion boundary.

## Current restrictions

The prototype is hard-gated to the tested state:

- 96 kHz;
- Yamaha backend;
- output channels L/R;
- `ASIOSTInt32LSB`;
- fixed DT770 profile.

Do not silently remove these guards during genericization. Replace each guard only when the corresponding generic behavior has a validation test.


## Phase 1 backend-config v0.1 build evidence

### Confirmed - local build succeeded

Repository implementation:
`production/phase1-backend-config-v0.1/`

Build command used the established local ASIO SDK subset:

```text
C:\Users\SoR\Downloads\UR22_ASIO_Native_StreamTrace_v1_src\sdk
```

Generated binary identities:

```text
InlineEqAsioProxy.dll
Length 41984 bytes
SHA256 254FAF768E334FB2D749DF2A575F6E92939F215F21CA23AD33757603A4525AEC

YamahaInlineEQControl.exe
Length 12288 bytes
SHA256 CE4091B253A6F86CE61ABC168C51E053ABFA0CF15CC3CC427A97896B45058147
```

Observed build warnings were non-fatal and did not prevent either target from
linking. Runtime/backend-selection behavior remains unvalidated at this point.


### Confirmed - Phase 1 backend configuration identity

The per-user backend selector was exercised successfully:

```text
Key         : Yamaha Steinberg USB ASIO
Description : Yamaha Steinberg USB ASIO
CLSID       : {CB7F9FFD-A33B-48B2-8BC0-437D94F37142}
```

The subsequent preflight independently enumerated the installed ASIO registry
and resolved exactly one matching backend with the identical key, description,
and CLSID.

This confirms the configuration/identity layer only. The new production ASIO
proxy has not yet been registered or used for audio at this evidence point.


### Confirmed - Phase 1 ASIO registration

`register-proxy.ps1` completed successfully after configuration preflight.

New installed entry:

```text
CLSID       : {2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}
Description : InlineEQ ASIO Phase1
```

The working frozen `Yamaha A1 Inline EQ Proxy` v0.4 entry was intentionally
left installed as a fallback. No runtime audio claim is made from registration
alone.


### Confirmed - Phase 1 production runtime at 64 samples

After restart, the new production ASIO entry was used as the actual Potato A1:

```text
A1 = InlineEQ ASIO Phase1
Backend = Yamaha Steinberg USB ASIO
Sample rate = 96000 Hz
Buffer = 64 samples
Yamaha mode = Low Latency
VoicemeeterClient.exe = not running
```

The user confirmed:

- the DT770 EQ was audibly active;
- playback remained clean;
- no clicks/pops/artifacts were observed.

This proves that replacing hard-coded Yamaha backend discovery with the
externally configured ASIO CLSID/name did not regress the validated 64-sample
realtime path.

Phase 1 step 1 is therefore closed.
