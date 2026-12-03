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


## Phase 1 preset-file v0.2 build evidence

### Confirmed - local build and external-preset semantic gate

Repository implementation:
`production/phase1-preset-file-v0.2/`

The snapshot built successfully on the established Windows/MSVC/CMake toolchain
using the local ASIO SDK subset at:

```text
C:\Users\SoR\Downloads\UR22_ASIO_Native_StreamTrace_v1_src\sdk
```

The build script's artifact order is DLL, control EXE, preset probe EXE, then
the copied preset. The resulting identities were:

```text
InlineEqAsioProxy.dll
Length 84480 bytes
SHA256 FE7F9A794D2AD25EB8EC1C0437FAEE4528CEC92F0DE001017228388F6BF8ED26

YamahaInlineEQControl.exe
Length 12288 bytes
SHA256 224FBAD4A1555926D308B9A7C18AA11B2E8AF72F760EB7DFD1D825CC6B2B2F16

InlineEqPresetProbe.exe
Length 57344 bytes
SHA256 822C04D5B3637C48000FA5A7A5F973D18169815EEAEEAB38BF519E8D2ED1629F

presets\DT770-Oratory1990.json
Length 991 bytes
SHA256 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0
```

The external preset probe parsed:

```text
schema=1
name=DT770 Pro Limited Edition - Oratory1990
preampDb=-5.800000
channels=0,1
filters=10
sourceFnv1a64=7A3D83EE12CE8281
filter[0]=PK,47.000000,-9.900000,0.290000
filter[1]=LSC,105.000000,5.500000,0.710000
filter[2]=PK,207.000000,7.000000,1.500000
filter[3]=PK,970.000000,-0.700000,2.000000
filter[4]=PK,2600.000000,-2.600000,1.700000
filter[5]=HSC,3000.000000,1.000000,0.350000
filter[6]=PK,3650.000000,5.000000,1.500000
filter[7]=PK,6000.000000,-4.500000,1.400000
filter[8]=PK,10000.000000,-6.000000,1.700000
filter[9]=HSC,10000.000000,-4.000000,0.710000
REFERENCE_MATCH=PASS
```

This confirms that the external file parsed to the frozen DT770 reference
semantics before any registration/runtime test.

### Confirmed - Windows line-ending identity of the copied preset

The canonical GitHub file content at commit
`20884d3bc140d9f3ea412a3e26c66d485b6a3de7` is 972 bytes with LF line
endings. Its 19 line endings become 991 bytes under a CRLF working-tree
checkout. FNV-1a64 over that CRLF form is exactly
`7A3D83EE12CE8281`, matching the build-time probe. The local size/FNV
difference is therefore fully explained by line-ending normalization.

### Strongly supported - realtime callback architecture preserved

A source-text comparison between
`production/phase1-backend-config-v0.1/src/YamahaA1InlineEQProxy.cpp` and
`production/phase1-preset-file-v0.2/src/YamahaA1InlineEQProxy.cpp` shows the
following callback-path regions are identical:

- `processOutputBuffer()`;
- `outputReady()`;
- the `forwardBufferSwitch()` / `forwardBufferSwitchTimeInfo()` callback
  forwarding region.

The v0.2 changes place preset file I/O and JSON parsing in `IASIO::init()`.
Coefficient preparation remains in `createBuffers()`. No runtime-audio claim
is made from this source comparison; 96 kHz / 64-sample validation is still
required.


### Confirmed - Phase 1 v0.2 pre-registration rollback identity

Immediately before registering v0.2, `preflight.ps1` resolved the configured
backend as Yamaha Steinberg USB ASIO with CLSID
`{CB7F9FFD-A33B-48B2-8BC0-437D94F37142}`.

The shared Phase-1 proxy CLSID
`{2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}` was still registered to:

```text
C:\Users\SoR\Downloads\inlineeq-asio\production\phase1-backend-config-v0.1\build-x64\Release\InlineEqAsioProxy.dll
```

with:

```text
ThreadingModel: Apartment
Length: 41984 bytes
SHA256: 254FAF768E334FB2D749DF2A575F6E92939F215F21CA23AD33757603A4525AEC
```

The ASIO entry remained:

```text
Description : InlineEQ ASIO Phase1
CLSID       : {2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}
```

The DLL hash exactly matches the previously recorded v0.1 build identity.
This establishes an explicit rollback target before the v0.2 registration
retargets the same COM CLSID.


### Confirmed - Phase 1 preset-file v0.2 registered artifact identity

After `register-proxy.ps1` completed successfully, the shared Phase-1 ASIO
entry remained:

```text
Description : InlineEQ ASIO Phase1
CLSID       : {2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}
```

The COM `InprocServer32` value for that CLSID was retargeted from the
validated v0.1 DLL to:

```text
C:\Users\SoR\Downloads\inlineeq-asio\production\phase1-preset-file-v0.2\build-x64\Release\InlineEqAsioProxy.dll
```

with:

```text
ThreadingModel: Apartment
Length: 84480 bytes
SHA256: FE7F9A794D2AD25EB8EC1C0437FAEE4528CEC92F0DE001017228388F6BF8ED26
```

The runtime preset resolved beside that DLL at:

```text
C:\Users\SoR\Downloads\inlineeq-asio\production\phase1-preset-file-v0.2\build-x64\Release\presets\DT770-Oratory1990.json
```

with:

```text
Length: 991 bytes
SHA256: 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0
```

Both hashes exactly match the previously recorded v0.2 build outputs.
Registration therefore points to the intended DLL and intended external preset.
No runtime-audio claim is made from registration alone.


### Confirmed - Phase 1 preset-file v0.2 runtime initialization and A/B

The registered v0.2 proxy was launched after explicitly stopping
`VoicemeeterClient.exe`.

Its runtime log recorded the external preset identity:

```text
preset loaded schema=1 name=DT770 Pro Limited Edition - Oratory1990
preampDb=-5.800000 filters=10
sourceFnv1a64=7A3D83EE12CE8281
```

and the backend operating state:

```text
backend opened key=Yamaha Steinberg USB ASIO
sr=96000.000000
min=64 max=64 pref=64 gran=0
in=2 out=2
```

Buffer/EQ preparation recorded:

```text
createBuffers ... numChannels=4 bufferSize=64
EQ prepared ... sampleRate=96000 bufferSize=64
preampDb=-5.800000 filters=10
outputEntries=2,3
sampleType=18
sourceFnv1a64=7A3D83EE12CE8281
createBuffers -> rc=0 ... inLatency=224 outLatency=224
start rc=0
```

The owner then ran:

```text
YamahaInlineEQControl.exe status -> ON
YamahaInlineEQControl.exe off    -> OFF
YamahaInlineEQControl.exe on     -> ON
```

and confirmed that the DT770 correction was audibly correct.

This closes the Phase 1 step-2 functional gate: the production DLL is using
the external validated preset at the same 96 kHz / 64-sample Yamaha operating
state. Callback-duration headroom is not claimed here; that remains a separate
Phase 1 telemetry task.


## Phase 1 parameter-banks v0.3 build evidence

### Confirmed - local build and preset semantic gate

Repository implementation:
`production/phase1-parameter-banks-v0.3/`

The snapshot built successfully at repository commit
`b70ef390386c43bd984419af33e6e64506ce9712` using the established local
ASIO SDK subset:

```text
C:\Users\SoR\Downloads\UR22_ASIO_Native_StreamTrace_v1_src\sdk
```

The build produced:

```text
InlineEqAsioProxy.dll
Length 86016 bytes
SHA256 29B987D87374947A8C944B7FE11667F182D2DD857D5F83DD21CA47C95EAE2FDB

YamahaInlineEQControl.exe
Length 12288 bytes
SHA256 F46E731755AFC20DAB0CEF4F77FD453EED9E783C9200FF57FDE80B8BCA1DE371

InlineEqPresetProbe.exe
Length 57344 bytes
SHA256 E32CD8C5B801522FDBDE59AA70D4F18D9C015EDC34F37FD36FF533EA7EA07548

presets\DT770-Oratory1990.json
Length 991 bytes
SHA256 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0
```

The external preset semantic gate parsed the same frozen profile and reported:

```text
sourceFnv1a64=7A3D83EE12CE8281
REFERENCE_MATCH=PASS
```

This confirms build-time preset semantics and artifact identity only. It does
not yet prove the parameter-bank publication path under a live ASIO callback.

### Strongly supported - intended realtime publication boundary

Source inspection of v0.3 confirms:

- callback forwarding outside `processOutputBuffer()` remains text-identical
  to v0.2;
- `processOutputBuffer()` contains no logging, allocation, filesystem access,
  registry access, mutex acquisition, waits, or coefficient calculation;
- the callback acquire-loads one active parameter-bank index, pins that bank
  with a lock-free atomic reader count, validates the index, uses that immutable
  bank for the complete block, then releases the reader count;
- legacy callback reads of mutable `eqCoeffs_` and `preampLinear_` are gone.

Live runtime validation is still required before Phase 1 step 3 can close.


### Confirmed - Phase 1 parameter-banks v0.3 registered artifact identity

After `register-proxy.ps1` completed successfully, the shared Phase-1 ASIO
entry remained:

```text
Description : InlineEQ ASIO Phase1
CLSID       : {2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}
```

The COM `InprocServer32` value was retargeted to:

```text
C:\Users\SoR\Downloads\inlineeq-asio\production\phase1-parameter-banks-v0.3\build-x64\Release\InlineEqAsioProxy.dll
```

with:

```text
ThreadingModel: Apartment
Length: 86016 bytes
SHA256: 29B987D87374947A8C944B7FE11667F182D2DD857D5F83DD21CA47C95EAE2FDB
```

The adjacent runtime preset resolved to:

```text
C:\Users\SoR\Downloads\inlineeq-asio\production\phase1-parameter-banks-v0.3\build-x64\Release\presets\DT770-Oratory1990.json
```

with:

```text
Length: 991 bytes
SHA256: 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0
```

Both hashes exactly match the previously recorded v0.3 build outputs.
Registration therefore points to the intended parameter-bank DLL and intended
external preset. No live-audio or callback-publication claim is made from
registration alone.


### Confirmed - Phase 1 parameter-banks v0.3 runtime publication

The registered v0.3 proxy was exercised after a clean restart with
`VoicemeeterClient.exe` explicitly stopped and verified absent.

The log recorded:

```text
preset loaded schema=1 name=DT770 Pro Limited Edition - Oratory1990
preampDb=-5.800000 filters=10
sourceFnv1a64=7A3D83EE12CE8281

backend opened key=Yamaha Steinberg USB ASIO
sr=96000.000000
min=64 max=64 pref=64 gran=0
in=2 out=2

createBuffers ... numChannels=4 bufferSize=64

EQ prepared ... sampleRate=96000 bufferSize=64
preampDb=-5.800000 filters=10 outputEntries=2,3 sampleType=18
sourceFnv1a64=7A3D83EE12CE8281 bank=1 generation=1

createBuffers -> rc=0 ... inLatency=224 outLatency=224
start rc=0
```

The owner confirmed clean playback, audibly correct DT770 EQ, and artifact-free
`status -> off -> on` A/B operation.

This confirms the v0.3 prepared-bank path is active in the validated
96 kHz / 64-sample Yamaha topology and closes Phase 1 step 3. No callback
duration/headroom claim is made here; that is the separate Phase 1 step-4
telemetry gate.


## Phase 1 callback-telemetry v0.4 build evidence

### Confirmed - local build and preset semantic gate

Repository implementation:
`production/phase1-callback-telemetry-v0.4/`

The snapshot built successfully at repository commit
`d52eac79cb51fcfd57d47184abf552a7a6ffa750` using the established local
ASIO SDK subset:

```text
C:\Users\SoR\Downloads\UR22_ASIO_Native_StreamTrace_v1_src\sdk
```

The build produced:

```text
InlineEqAsioProxy.dll
Length 90112 bytes
SHA256 69B4BF97DC0D5CD16D08212D43D9C3069119FF9E830B656A97B1A30B6AD718B1

YamahaInlineEQControl.exe
Length 12288 bytes
SHA256 EF947EDEE79FFCD2A22F7D99E96F9B0827D3F6D88850DAE23C79D2A5ED7C56EB

InlineEqPresetProbe.exe
Length 57344 bytes
SHA256 0707B17DD45B6884D05B3616E2F05C522F23E57207F6177248B1A9C02031EE2E

presets\DT770-Oratory1990.json
Length 991 bytes
SHA256 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0
```

The external preset semantic gate parsed the same frozen profile and reported:

```text
sourceFnv1a64=7A3D83EE12CE8281
REFERENCE_MATCH=PASS
```

This confirms build-time preset semantics and artifact identity only. It does
not yet prove callback timing behavior or runtime headroom.

Observed compiler/linker warnings remained in the same known non-fatal classes
as earlier Phase-1 snapshots.


### Confirmed - Phase 1 callback-telemetry v0.4 registered artifact identity

After `register-proxy.ps1` completed successfully, the shared Phase-1 ASIO
entry remained:

```text
Description : InlineEQ ASIO Phase1
CLSID       : {2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}
```

The COM `InprocServer32` value was retargeted to:

```text
C:\Users\SoR\Downloads\inlineeq-asio\production\phase1-callback-telemetry-v0.4\build-x64\Release\InlineEqAsioProxy.dll
```

with:

```text
ThreadingModel: Apartment
Length: 90112 bytes
SHA256: 69B4BF97DC0D5CD16D08212D43D9C3069119FF9E830B656A97B1A30B6AD718B1
```

The adjacent runtime preset resolved to:

```text
C:\Users\SoR\Downloads\inlineeq-asio\production\phase1-callback-telemetry-v0.4\build-x64\Release\presets\DT770-Oratory1990.json
```

with:

```text
Length: 991 bytes
SHA256: 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0
```

Both hashes exactly match the previously recorded v0.4 build outputs.
Registration therefore points to the intended telemetry DLL and intended
external preset. No timing/headroom claim is made from registration alone.


### Confirmed - Phase 1 callback-telemetry v0.4 runtime timing

The registered v0.4 proxy ran with the expected external preset and reference
backend state:

```text
sourceFnv1a64=7A3D83EE12CE8281
sr=96000.000000
min=64 max=64 pref=64 gran=0
bufferSize=64
sampleType=18
bank=1 generation=1
inLatency=224 outLatency=224
```

Telemetry configuration reported:

```text
qpcFrequency=10000000
deadlineTicks=6667
deadlineUs=666.667
```

After a normal stream stop, the non-realtime aggregate summary reported:

```text
callback telemetry count=107896
avgUs=114.151
maxUs=240.900
deadlineUs=666.667
misses=0
maxLoadPct=36.14
```

This is direct runtime evidence that the measured complete proxy callback
(host callback + InlineEQ DSP + deferred outputReady path) remained below the
64-sample deadline for all 107,896 measured callbacks. The maximum measured
duration was 240.900 microseconds, or 36.14% of the 666.667-microsecond block
period.

This closes Phase 1 step 4. It does not by itself establish the separate
subjective clean-playback claim or objective transfer-function equivalence
required by the final Phase 1 revalidation gate.


### Strongly supported - production v0.4 transfer function matches frozen prototype

Source comparison between the frozen validated prototype and the active
production telemetry snapshot found that, after replacing only the enum type
spelling `EqFilterType` / `InlineEqPreset::FilterType` with a common token,
the complete implementations of:

```text
makeBiquad()
processBiquad()
doubleToInt32()
```

are identical.

The frozen prototype hard-coded preamp/filter values are the same values parsed
from `presets/DT770-Oratory1990.json`, and the v0.4 build gate reported
`REFERENCE_MATCH=PASS`.

Therefore the coefficient equations, IIR recurrence, Int32 saturation boundary,
preamp value and all ten filter parameters are unchanged from the frozen
validated DT770 profile. This is strong source/data evidence for transfer
equivalence. It is not presented as an independent analog/audio capture.


### Confirmed - final Phase 1 Yamaha/UR22mkII acceptance

For the same registered production v0.4 session whose telemetry was recorded
above, the owner confirmed:

```text
Yamaha mode was Low Latency: YES
Playback was clean with no clicks/pops/artifacts: YES
DT770 EQ was audibly correct: YES
A/B OFF->ON was audible and artifact-free: YES
```

Combined with the runtime log, this confirms the final Phase 1 reference state
was Yamaha Steinberg USB ASIO / UR22mkII at 96 kHz, Low Latency, fixed 64
samples, with the external DT770 preset active and artifact-free A/B.

### Phase 1 acceptance summary

**Confirmed**

- exact 96 kHz / 64-sample backend operating state;
- no deliberate FIFO/block delay introduced by the proxy architecture;
- clean playback and artifact-free audible A/B in the final production v0.4
  telemetry session;
- 107,896 measured callbacks with zero deadline misses;
- maximum complete callback duration 240.900 us, 36.14% of the 666.667-us block
  period.

**Strongly supported**

- transfer-function equivalence to the frozen DT770 prototype from identical
  coefficient equations, IIR recurrence and Int32 conversion; exact preamp and
  ten filter tuples; and the independent `REFERENCE_MATCH=PASS` semantic gate.

Phase 1 is closed. Later work must treat the production callback-telemetry v0.4
snapshot as the validated realtime baseline unless a newer snapshot passes the
same acceptance gates.


## Phase 2 preset-schema v0.5 evidence

### Confirmed - schema build/test gate

The Phase 2 schema snapshot built successfully at repository commit
`79af8c0e823c36177ca68c63af0966ba5472c35c`.

The frozen DT770 reference still passed:

```text
REFERENCE_MATCH=PASS
```

A schema-valid preset outside the current runtime subset also parsed:

```text
schema=1
name=Schema A generic
preampDb=-3.000000
channels=2,3
filters=2
```

The complete schema fixture gate then reported:

```text
SCHEMA_V1_TESTS=PASS
```

This confirms that portable schema validity is now broader than the currently
validated runtime capability while unknown schema version/keys and invalid
channel forms remain fail-closed.

Built artifacts:

```text
InlineEqAsioProxy.dll
Length 91648 bytes
SHA256 9C151193E4A9F6397479A1DC6DEBA760510FB24E6F90B73881E353D69B507515

YamahaInlineEQControl.exe
Length 12288 bytes
SHA256 F372B78650C9E7AF130E6C311D422FFD6625F49D74395F9C67047828277B369F

InlineEqPresetProbe.exe
Length 59904 bytes
SHA256 EA5549DCC899D2D16719DD21C4901BA1959A1108E7AF9A7F69E7B1BD9A6B61B8

presets\DT770-Oratory1990.json
Length 991 bytes
SHA256 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0
```

Source audit had already established that the realtime `processOutputBuffer()`
and callback-forwarding regions are text-identical to the validated Phase-1
telemetry v0.4 baseline. A live compatibility check is still required because
the preset loader/storage and runtime capability gate changed.


### Confirmed - Phase 2 preset-schema v0.5 registered artifact identity

The shared InlineEQ ASIO CLSID remained
`{2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}` and was retargeted to:

```text
C:\Users\SoR\Downloads\inlineeq-asio\production\phase2-preset-schema-v0.5\build-x64\Release\InlineEqAsioProxy.dll
```

with:

```text
ThreadingModel: Apartment
Length: 91648 bytes
SHA256: 9C151193E4A9F6397479A1DC6DEBA760510FB24E6F90B73881E353D69B507515
```

The adjacent canonical preset was:

```text
Length: 991 bytes
SHA256: 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0
```

Both identities exactly match the previously recorded v0.5 build artifacts.
This proves registration identity only; live runtime compatibility remains a
separate gate because the preset representation changed from fixed storage to a
variable-length parsed representation.


### Confirmed - Phase 2 preset-schema v0.5 objective runtime compatibility

The v0.5 runtime log confirms:

```text
schema=1
filters=10
sourceFnv1a64=7A3D83EE12CE8281
sr=96000.000000
min=64 max=64 pref=64 gran=0
bufferSize=64
sampleType=18
bank=1 generation=1
inLatency=224 outLatency=224
```

Post-stop telemetry:

```text
count=78818
avgUs=102.057
maxUs=543.900
deadlineUs=666.667
misses=0
maxLoadPct=81.59
```

The parser/storage generalization therefore did not prevent the canonical
DT770 preset from entering the validated runtime subset, and no deadline misses
were observed.

**Unknown:** the reason for the higher v0.5 maximum callback duration
(543.900 us) relative to the Phase-1 reference maximum (240.900 us). The average
duration was lower, and source comparison shows the timed callback and callback
forwarding regions are identical, so this single maximum is not evidence by
itself that the schema change caused a realtime regression.


### Confirmed - Phase 2 step 1 final live acceptance

For the same v0.5 session whose telemetry recorded 78,818 callbacks and zero
deadline misses, the owner confirmed:

```text
Yamaha Low Latency / 96 kHz / 64: YES
Playback clean, no clicks/pops/artifacts: YES
DT770 EQ audibly correct: YES
A/B OFF->ON artifact-free: YES
```

Phase 2 step 1 is therefore closed. The portable schema/version contract is
validated both as an offline parser contract and against the existing
96 kHz / 64-sample Yamaha runtime path.

The observed `maxUs=543.900` remains an **Unknown** single-run timing outlier,
not a demonstrated schema-induced regression: the timed callback source is
unchanged, average callback time was lower than the Phase-1 reference run, no
deadline misses occurred, and playback remained artifact-free.


## Phase 2 Equalizer APO text v0.6 evidence

### Confirmed - offline import/export and round-trip validation

The Phase 2 Equalizer APO interchange snapshot built successfully at
`05cc96e4a63ec8ef29d86093c75daaaab051c45c`.

Validation output:

```text
REFERENCE_MATCH=PASS
SCHEMA_V1_TESTS=PASS
EQAPO_TEXT_TESTS=PASS
eqapo_preampDb=-5.800000
eqapo_filters=10
EQAPO_REFERENCE_MATCH=PASS
EQAPO_ROUNDTRIP=PASS
```

Built artifact identities:

```text
InlineEqAsioProxy.dll
Length 208896 bytes
SHA256 4CF073172C9F051678AE792C72D219E4F838D9D3B48064EB68159EBB492CDC6B

YamahaInlineEQControl.exe
Length 12288 bytes
SHA256 490AF254B535ACAD44B7F5977B2010B8C588987D8C593C757A079C88864EF1B1

InlineEqPresetProbe.exe
Length 60928 bytes
SHA256 4789BBD2EE1AE7994941341FB504A45564B8348D769270F12E93BA13094883A2

InlineEqEqApoProbe.exe
Length 200192 bytes
SHA256 39521190776D4939F43B750ACF691CD3CDCDB7EAA79F9F38E9DFDDE531C40CA1

presets\DT770-Oratory1990.json
Length 991 bytes
SHA256 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0
```

The DT770 Equalizer APO fixture imports to the same preamp and ordered ten
filters as the canonical schema-v1 profile and survives canonical export/import
without transfer-field changes.

No audio-runtime claim is made from v0.6. Its ASIO proxy source is unchanged
from the validated v0.5 baseline and the interchange module is offline-only in
this step.


## Phase 2 output-pair routing v0.7 evidence

### Confirmed - build and offline routing validation

The Phase 2 routing snapshot built successfully at
`90b4ede6c08862a692a104eae507c6c6ef8ec3e6`.

Validation output:

```text
REFERENCE_MATCH=PASS
SCHEMA_V1_TESTS=PASS
EQAPO_TEXT_TESTS=PASS
EQAPO_REFERENCE_MATCH=PASS
EQAPO_ROUNDTRIP=PASS
OUTPUT_PAIR_ROUTING_TESTS=PASS
```

Built artifact identities:

```text
InlineEqAsioProxy.dll
Length 209408 bytes
SHA256 BF040319ACA7A8521D6B217D1E0F28F23D06F7ABE05C132E59AAFA5F4168A059

YamahaInlineEQControl.exe
Length 12288 bytes
SHA256 64A5ADAD11D1F955A7A1A40D79CF1368FE40B4F4A3EC711DB66135C0961C99B6

InlineEqPresetProbe.exe
Length 60928 bytes
SHA256 F816FA2AE1C0CF7639146AAF19F8E3FDAB7BDA3BD86EEBCD7BA0CA80080D0BA5

InlineEqEqApoProbe.exe
Length 200192 bytes
SHA256 8CB0C0031340D73218D25998325B00AEACFCA5090329750CEA04AE74326E7BB0

InlineEqOutputPairProbe.exe
Length 12800 bytes
SHA256 B6DF481E3484029DDCE2F1C6D9D94B799F416978403D71336C5FD84486378200

presets\DT770-Oratory1990.json
Length 991 bytes
SHA256 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0
```

The offline routing probe demonstrates the resolver semantics for arbitrary
requested output-channel numbers without making a hardware claim about any
particular non-[0,1] backend.

Source audit had already established that `processOutputBuffer()` and callback
forwarding are unchanged from the validated v0.5 runtime. The live acceptance
gate therefore remains Yamaha [0,1] non-regression after registration.


### Confirmed - Phase 2 output-routing v0.7 registered artifact identity

The shared InlineEQ ASIO CLSID remained
`{2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}` and now resolves to:

```text
C:\Users\SoR\Downloads\inlineeq-asio\production\phase2-output-routing-v0.7\build-x64\Release\InlineEqAsioProxy.dll
```

with:

```text
ThreadingModel: Apartment
Length: 209408 bytes
SHA256: BF040319ACA7A8521D6B217D1E0F28F23D06F7ABE05C132E59AAFA5F4168A059
```

The adjacent DT770 preset remains:

```text
Length: 991 bytes
SHA256: 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0
```

This proves registration identity only. Live Yamaha [0,1] non-regression remains
a separate acceptance gate for Phase 2 step 3.


### Confirmed - Phase 2 output-routing v0.7 final runtime acceptance

The v0.7 routing runtime reported:

```text
outputChannels=0,1
outputEntries=2,3
sampleRate=96000
bufferSize=64
sampleType=18
sourceFnv1a64=7A3D83EE12CE8281
bank=1 generation=1
inLatency=224
outLatency=224

callback count=42014
avgUs=102.597
maxUs=323.900
deadlineUs=666.667
misses=0
maxLoadPct=48.59
```

The same session was confirmed clean by the owner:

```text
Yamaha Low Latency / 96 kHz / 64: YES
Playback clean, no clicks/pops/artifacts: YES
DT770 EQ audibly correct: YES
A/B OFF->ON artifact-free: YES
```

This closes Phase 2 step 3 for the validated Yamaha [0,1] path.

**Confirmed offline:** arbitrary output-pair resolution semantics, including
[2,3], reversed [3,2], and fail-closed invalid/missing/duplicate cases.

**Unknown:** actual non-[0,1] hardware behavior. No such backend/device path has
yet been validated, so no broader hardware claim is made.


## Phase 2 automatic headroom v0.8 evidence

### Confirmed - build and offline headroom validation

The Phase 2 headroom snapshot built successfully at
`f08fe20240a107c7fdbb4183c6e3fa6738f9b74b`.

Validation output:

```text
REFERENCE_MATCH=PASS
SCHEMA_V1_TESTS=PASS
EQAPO_TEXT_TESTS=PASS
EQAPO_REFERENCE_MATCH=PASS
EQAPO_ROUNDTRIP=PASS
OUTPUT_PAIR_ROUTING_TESTS=PASS
HEADROOM_TESTS=PASS

headroom_filterPeakDb=5.500000
headroom_peakHz=0.000000
headroom_presetPreampDb=-5.800000
headroom_modeledPeakDb=-0.300000
headroom_modeledHeadroomDb=0.300000
headroom_recommendedPreampDb=-5.800000
headroom_recommendedHeadroomDb=0.300000
HEADROOM_REFERENCE_MATCH=PASS
```

Built artifact identities:

```text
InlineEqAsioProxy.dll
Length 218624 bytes
SHA256 52AB80C6D08320B9885586E298E9767F7741EA533B6F96B4E5E72D1872400392

YamahaInlineEQControl.exe
Length 12288 bytes
SHA256 BBB6E84E26FC907B931E76D5A73091495577E06CE52811A1363C4A7BE5854719

InlineEqPresetProbe.exe
Length 60928 bytes
SHA256 B31129DF9CFB65A5DBA36171B8759D141B20C80D0324B68A558A1AC429EF58C7

InlineEqEqApoProbe.exe
Length 200192 bytes
SHA256 A55C8FC5E564D5B18869EF82AEDE17F9B09498FFBF948DD1C53A5F5010FFE52C

InlineEqOutputPairProbe.exe
Length 12800 bytes
SHA256 6206CD3C4972CDF01D5E38DD82658C5220425281560AAC1B699FA0D905D9E637

InlineEqHeadroomProbe.exe
Length 73728 bytes
SHA256 65A109358D3CAFDFBF6994B744C87CC30D0F2769CDE5D540308785AE398BA77B

presets\DT770-Oratory1990.json
Length 991 bytes
SHA256 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0
```

The DT770 cascade deterministically peaks at +5.500000 dB at DC at 96 kHz.
With the preset's existing -5.800000 dB preamp, the modeled steady-state
frequency-response peak is -0.300000 dB, leaving +0.300000 dB modeled
headroom. The automatic recommendation is also -5.800000 dB.

No live-audio claim is made from this build gate. The recommendation remains
advisory; the runtime continues to prepare gain from the preset's explicit
`preampDb`.


### Confirmed - Phase 2 headroom v0.8 registered artifact identity

The shared InlineEQ ASIO CLSID remained
`{2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}` and now resolves to:

```text
C:\Users\SoR\Downloads\inlineeq-asio\production\phase2-headroom-v0.8\build-x64\Release\InlineEqAsioProxy.dll
```

with:

```text
ThreadingModel: Apartment
Length: 218624 bytes
SHA256: 52AB80C6D08320B9885586E298E9767F7741EA533B6F96B4E5E72D1872400392
```

The adjacent DT770 preset remains:

```text
Length: 991 bytes
SHA256: 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0
```

This proves registration identity only. Live Yamaha [0,1] non-regression with
the headroom-analysis log remains a separate acceptance gate for Phase 2 step 4.


### Confirmed - Phase 2 headroom v0.8 final runtime acceptance

The v0.8 runtime reported:

```text
headroom analyzed filterPeakDb=5.500000 peakHz=0.000000
presetPreampDb=-5.800000
modeledPeakDb=-0.300000
modeledHeadroomDb=0.300000
recommendedPreampDb=-5.800000
recommendedHeadroomDb=0.300000

sampleRate=96000
bufferSize=64
outputChannels=0,1
outputEntries=2,3
sampleType=18
sourceFnv1a64=7A3D83EE12CE8281
bank=1 generation=1
inLatency=224
outLatency=224

callback count=47061
avgUs=100.781
maxUs=300.400
deadlineUs=666.667
misses=0
maxLoadPct=45.06
```

The same session was confirmed clean by the owner:

```text
Yamaha Low Latency / 96 kHz / 64: YES
Playback clean, no clicks/pops/artifacts: YES
DT770 EQ audibly correct: YES
A/B OFF->ON artifact-free: YES
```

This closes Phase 2 step 4 for the validated Yamaha [0,1] path. The headroom
recommendation remains advisory; the applied runtime gain continues to come
from the preset's explicit `preampDb`.


## Phase 2 live-preset v0.9 evidence

### Confirmed - build and offline live-preset validation

The Phase 2 live-preset snapshot built successfully at
`120cecf5c5a0f416e6ac9e4432e78c55f4233abd`.

Validation output:

```text
REFERENCE_MATCH=PASS
SCHEMA_V1_TESTS=PASS
EQAPO_TEXT_TESTS=PASS
EQAPO_REFERENCE_MATCH=PASS
EQAPO_ROUNDTRIP=PASS
OUTPUT_PAIR_ROUTING_TESTS=PASS
HEADROOM_TESTS=PASS
HEADROOM_REFERENCE_MATCH=PASS
LIVE_PRESET_VALIDATION_TESTS=PASS
LIVE_PRESET_FIXTURE=PASS
```

Live fixture identity:

```text
name=DT770 Pro Limited Edition - Live preamp -6.0 dB
preampDb=-6.000000
channels=0,1
filters=10
sourceFnv1a64=2B41513ACACD986F
```

Built artifact identities:

```text
InlineEqAsioProxy.dll
Length 227328 bytes
SHA256 759F77125DEB06EF979D9CFF28E6D679769B4B4DFD0A52ACB343C9E5E0601BDF

YamahaInlineEQControl.exe
Length 12288 bytes
SHA256 09A985E590E6C1BED1A8EBA7C135EC4FC49C8437D33A76B66BC81BB7E3BB3D0E

InlineEqPresetProbe.exe
Length 60928 bytes
SHA256 8386264B6CC70BEB065A8FBEABE9A5C4CDE0FB57980E6A43F5ADE7490AFAB883

InlineEqEqApoProbe.exe
Length 200192 bytes
SHA256 9F17DCEB3F39047A0C5FF9026A3B7F024B2393472E1FA17A7BDD74C26DB36C7C

InlineEqOutputPairProbe.exe
Length 12800 bytes
SHA256 F6451C2E687090815B4740E1DB4B624C6D38D84AA55670D09B12AC8275C21326

InlineEqHeadroomProbe.exe
Length 73728 bytes
SHA256 719BEC75D5F5C17B30348F5F26A046A68357575E4F744F90A761F610F3D361C3

InlineEqPresetControl.exe
Length 18432 bytes
SHA256 F78CD3D09D35B6E8BC747507B73FA29E685B8A913A4754115525D058DD7AD86F

InlineEqLivePresetProbe.exe
Length 30720 bytes
SHA256 2AF4045F11EBDA0C6366BEC717AC3B3D6DBE300CBA38D93E792D95544B20EABE

presets\DT770-Oratory1990.json
Length 991 bytes
SHA256 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0

presets\DT770-PreampMinus6.json
Length 877 bytes
SHA256 3A007BA34FBA29AA2C493A88A9C46EA5E5F65CEDE2AC826540273E8D0C1A1180
```

This build gate proves schema/current-stream capability validation and fixture
construction only. It does not yet prove the interprocess control transport,
runtime bank generation switch, IIR-state preservation, or artifact-free live
audio behavior; those remain live acceptance gates.


### Confirmed - Phase 2 live-preset v0.9 registered artifact identity

The shared InlineEQ ASIO CLSID remained
`{2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}` and now resolves to:

```text
C:\Users\SoR\Downloads\inlineeq-asio\production\phase2-live-preset-v0.9\build-x64\Release\InlineEqAsioProxy.dll
```

with:

```text
ThreadingModel: Apartment
Length: 227328 bytes
SHA256: 759F77125DEB06EF979D9CFF28E6D679769B4B4DFD0A52ACB343C9E5E0601BDF
```

Adjacent preset identities:

```text
DT770-Oratory1990.json
Length: 991 bytes
SHA256: 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0

DT770-PreampMinus6.json
Length: 877 bytes
SHA256: 3A007BA34FBA29AA2C493A88A9C46EA5E5F65CEDE2AC826540273E8D0C1A1180
```

This proves registration identity only. Interprocess live-control transport,
generation publication, callback bank observation, IIR-state preservation and
artifact-free live audio remain separate runtime acceptance gates.


### Confirmed - Phase 2 live-preset v0.9 preamp-only runtime publication

Live control transport returned:

```text
before:
generation=1
sourceFnv1a64=7A3D83EE12CE8281
preampDb=-5.800000

after load:
generation=2
sourceFnv1a64=2B41513ACACD986F
preampDb=-6.000000
```

Runtime bank evidence:

```text
generation=1 filterStateSignature=657F9CCA359A36AE
generation=2 filterStateSignature=657F9CCA359A36AE
bankSwitches=1
```

The identical filter-state signature is expected for the preamp-only fixture
and demonstrates that the live generation change did not require a coefficient
state reset.

Callback telemetry:

```text
count=195776
avgUs=100.189
maxUs=322.500
deadlineUs=666.667
misses=0
maxLoadPct=48.38
bankSwitches=1
```

Owner confirmation:

```text
Yamaha Low Latency / 96 kHz / 64: YES
Playback clean before live switch: YES
Live -5.8 -> -6.0 publication artifact-free: YES
Playback remained clean after live switch: YES
```

This confirms the preamp-only live publication path. The filter-coefficient
change / one-time IIR-reset branch remains **Strongly supported by source but
runtime-unvalidated**, so Phase 2 step 5 is not yet closed.


### Confirmed - Phase 2 live-preset v0.9 coefficient-change runtime publication

Fixture validation:

```text
name=DT770 Pro Limited Edition - Live PK970 -0.8 dB
preampDb=-5.800000
channels=0,1
filters=10
sourceFnv1a64=8846A72DD0F87F80
filter[3]=PK,970.000000,-0.800000,2.000000
```

Fresh-session bank transition:

```text
generation=1
sourceFnv1a64=7A3D83EE12CE8281
filterStateSignature=657F9CCA359A36AE

generation=2
sourceFnv1a64=8846A72DD0F87F80
filterStateSignature=1EED2BCAA8BE2129
bankSwitches=1
```

Callback telemetry:

```text
count=104636
avgUs=99.821
maxUs=306.500
deadlineUs=666.667
misses=0
maxLoadPct=45.98
bankSwitches=1
```

Owner confirmation:

```text
Yamaha Low Latency / 96 kHz / 64: YES
Playback clean before coefficient switch: YES
PK970 -0.7 -> -0.8 live publication artifact-free: YES
Playback remained clean after coefficient switch: YES
```

The coefficient-change bank switch and changed signature are directly
confirmed. The one-time IIR reset is **Strongly supported** rather than
directly observed: the exact registered v0.9 source path resets state when a
new generation's filter-state signature differs, but reset execution is not
separately instrumented.


## Phase 2 deterministic bypass v0.10 evidence

### Confirmed - build and offline bypass validation

The Phase 2 deterministic-bypass snapshot built successfully at
`b5f0ea8c0d4979e0214b1a20521925b9652cf173`.

Validation output:

```text
REFERENCE_MATCH=PASS
SCHEMA_V1_TESTS=PASS
EQAPO_TEXT_TESTS=PASS
EQAPO_REFERENCE_MATCH=PASS
EQAPO_ROUNDTRIP=PASS
OUTPUT_PAIR_ROUTING_TESTS=PASS
HEADROOM_TESTS=PASS
HEADROOM_REFERENCE_MATCH=PASS
LIVE_PRESET_VALIDATION_TESTS=PASS
LIVE_PRESET_FIXTURE=PASS
BYPASS_STATE_TESTS=PASS
```

Built artifact identities:

```text
InlineEqAsioProxy.dll
Length 227840 bytes
SHA256 B2DE19D85B144E6AD6C690112944A421DEFF45E3A787EDC3F2F5C13C7200D24F

YamahaInlineEQControl.exe
Length 12288 bytes
SHA256 A8280CAC3617FE07B674D94003AB1F1DD54E92EA9C0322FB15833D271F1D099E

InlineEqPresetProbe.exe
Length 60928 bytes
SHA256 A851B326A265364433AB1139278C8FA466B1068F5554FB20ADF23FF29BAC8634

InlineEqEqApoProbe.exe
Length 200192 bytes
SHA256 49F083BAA2BAC130B5C4EE1A9B08DEB3FC8598232DE314A298D1B210CA9C9DCC

InlineEqOutputPairProbe.exe
Length 12800 bytes
SHA256 CD678270702314AAA395BAFB6FE7CFC8BE13A37D782A537B1290107B9C1FFC82

InlineEqHeadroomProbe.exe
Length 73728 bytes
SHA256 E818CBACA013082ADF8F7D38A809CE7FE22F99A73A91776A60D696EE8D8F332C

InlineEqPresetControl.exe
Length 18432 bytes
SHA256 CFE02BF7595BB70AD6701A5294129849AEE494F942859AC856E3D38D2A5CB38A

InlineEqLivePresetProbe.exe
Length 30720 bytes
SHA256 8F23F10052EE1BEE4FBEA1C5EC7D32BF749682E6865370F2C243154B7A91C15E

InlineEqBypassStateProbe.exe
Length 11264 bytes
SHA256 C2D024707AC32287EC13FD550EF4DCB15F660C79168E538A5428321E67AD0C53

presets\DT770-Oratory1990.json
Length 991 bytes
SHA256 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0

presets\DT770-PreampMinus6.json
Length 877 bytes
SHA256 3A007BA34FBA29AA2C493A88A9C46EA5E5F65CEDE2AC826540273E8D0C1A1180
```

This gate proves the v0.10 code builds with the deterministic bypass state
machine while retaining every previous offline semantic gate. Runtime
requested/applied control semantics, callback transition telemetry and
artifact-free hard bypass remain separate live acceptance gates.


### Confirmed - Phase 2 bypass v0.10 registered artifact identity

The shared InlineEQ ASIO CLSID remained
`{2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}` and now resolves to:

```text
C:\Users\SoR\Downloads\inlineeq-asio\production\phase2-bypass-v0.10\build-x64\Release\InlineEqAsioProxy.dll
```

with:

```text
ThreadingModel: Apartment
Length: 227840 bytes
SHA256: B2DE19D85B144E6AD6C690112944A421DEFF45E3A787EDC3F2F5C13C7200D24F
```

The deterministic-bypass control helper identity is:

```text
YamahaInlineEQControl.exe
Length: 12288 bytes
SHA256: A8280CAC3617FE07B674D94003AB1F1DD54E92EA9C0322FB15833D271F1D099E
```

Adjacent presets remain:

```text
DT770-Oratory1990.json
SHA256: 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0

DT770-PreampMinus6.json
SHA256: 3A007BA34FBA29AA2C493A88A9C46EA5E5F65CEDE2AC826540273E8D0C1A1180
```

This proves registration identity only. Requested/applied bypass behavior,
callback-observed transition counts, state-reset telemetry and artifact-free
hard bypass remain separate runtime acceptance gates.


### Confirmed - Phase 2 bypass v0.10 final runtime acceptance

Requested/callback-applied state sequence:

```text
ON/ON
OFF/ON
OFF/OFF
ON/OFF
ON/ON
```

The transient requested/applied mismatch is the expected block-boundary
handoff, not an error.

Post-stop callback telemetry:

```text
count=84891
avgUs=99.525
maxUs=248.300
deadlineUs=666.667
misses=0
maxLoadPct=37.25
bankSwitches=0
bypassTransitions=2
bypassedBlocks=13762
stateResets=1
```

Owner confirmation:

```text
Yamaha Low Latency / 96 kHz / 64: YES
Playback clean before bypass: YES
ON -> OFF transition artifact-free: YES
Playback clean while bypassed: YES
OFF -> ON transition artifact-free: YES
Playback clean after re-enable: YES
```

This confirms the deterministic hard-bypass runtime contract on the validated
Yamaha [0,1] path: exactly two callback-observed transitions, complete bypass
interval, one re-enable state reset, zero bank switches, zero deadline misses
and artifact-free audio.


## Phase 3 runtime-status v0.11 evidence

### Confirmed - build and offline runtime-status validation

The Phase 3 runtime-status snapshot built successfully at
`e956f6c440bf1bf1310b26e557eb746e59c3636f`.

Validation output:

```text
REFERENCE_MATCH=PASS
SCHEMA_V1_TESTS=PASS
EQAPO_TEXT_TESTS=PASS
EQAPO_REFERENCE_MATCH=PASS
EQAPO_ROUNDTRIP=PASS
OUTPUT_PAIR_ROUTING_TESTS=PASS
HEADROOM_TESTS=PASS
HEADROOM_REFERENCE_MATCH=PASS
LIVE_PRESET_VALIDATION_TESTS=PASS
LIVE_PRESET_FIXTURE=PASS
BYPASS_STATE_TESTS=PASS
RUNTIME_STATUS_MATH_TESTS=PASS
```

Built artifact identities:

```text
InlineEqAsioProxy.dll
Length 231936 bytes
SHA256 A71562180FAA00AAC3DB89B11E85E5C320B1D0E9177493A9A99E5C9B51D1853C

YamahaInlineEQControl.exe
Length 12288 bytes
SHA256 A48AB4AF84B00319B2A78E96721E250BFA8776E6BDC518AA37A79EB4CF8DF503

InlineEqPresetProbe.exe
Length 60928 bytes
SHA256 E526CA6F2CC73543234E42E1301C8AE589ED666C01F6ECC1E541D1AB3A25953D

InlineEqEqApoProbe.exe
Length 200192 bytes
SHA256 B242AFB61E336FE766DE4CE9E282349C101672615D954332384935B31B74EA34

InlineEqOutputPairProbe.exe
Length 12800 bytes
SHA256 E4D54C5DE45482E7AE7096990B2922154C6A79D749CE9579B6D745D62FB44E2F

InlineEqHeadroomProbe.exe
Length 73728 bytes
SHA256 7F3BF24C33A731A41A435CC454439FCDBC3B595F9110E3E0C2B32F12C464C5A9

InlineEqPresetControl.exe
Length 18432 bytes
SHA256 B8F60F1555C722D0D8BA29EBAA4D042CA7D61582B10552C6120A6227E804CA7A

InlineEqLivePresetProbe.exe
Length 30720 bytes
SHA256 A0CA9B55F1F95AD211061B3A301E51F1BD68CAE7AA387F339A24A01CCB06D3DB

InlineEqBypassStateProbe.exe
Length 11264 bytes
SHA256 EE4F71D4FC810D3342597229EA2D0D27E8E1670E3F7061E3F5006A76C8609928

InlineEqRuntimeStatus.exe
Length 15872 bytes
SHA256 82DCDC5E946F701B448C72F34284062A6043CD7A3AD6540CF0180FA342F9556A

InlineEqRuntimeStatusProbe.exe
Length 11776 bytes
SHA256 A588DB02215B8C920BEBA20AD80D81F018322B58CD49710261854699683FA9CC

presets\DT770-Oratory1990.json
Length 991 bytes
SHA256 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0

presets\DT770-PreampMinus6.json
Length 877 bytes
SHA256 3A007BA34FBA29AA2C493A88A9C46EA5E5F65CEDE2AC826540273E8D0C1A1180
```

This gate confirms the standalone status client/probe build and telemetry math
while preserving every earlier semantic gate. Live request/response transport,
stream metadata values and read-only reflection of live counters remain
separate runtime acceptance gates.


### Confirmed - Phase 3 runtime-status v0.11 registered artifact identity

The shared InlineEQ ASIO CLSID remained
`{2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}` and now resolves to:

```text
C:\Users\SoR\Downloads\inlineeq-asio\production\phase3-runtime-status-v0.11\build-x64\Release\InlineEqAsioProxy.dll
```

with:

```text
ThreadingModel: Apartment
Length: 231936 bytes
SHA256: A71562180FAA00AAC3DB89B11E85E5C320B1D0E9177493A9A99E5C9B51D1853C
```

Runtime-status client/probe identities:

```text
InlineEqRuntimeStatus.exe
SHA256: 82DCDC5E946F701B448C72F34284062A6043CD7A3AD6540CF0180FA342F9556A

InlineEqRuntimeStatusProbe.exe
SHA256: A588DB02215B8C920BEBA20AD80D81F018322B58CD49710261854699683FA9CC
```

Canonical preset identity remains:

```text
DT770-Oratory1990.json
SHA256: 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0
```

This proves registration identity only. Live request/response transport,
structured stream metadata and live callback counter reflection remain separate
runtime acceptance gates.


### Confirmed - Phase 3 runtime-status v0.11 live static/read-only transport

Stable structured fields reported by three live status requests:

```text
protocolVersion=1
streamActive=1
backend=Yamaha Steinberg USB ASIO
backendClsid={CB7F9FFD-A33B-48B2-8BC0-437D94F37142}
sampleRate=96000
bufferSize=64
latency=224/224
outputChannels=0,1
outputEntries=2,3
sampleType=18
activeGeneration=1
activeSourceFnv1a64=7A3D83EE12CE8281
activePreampDb=-5.8
requestedEnabled=1
appliedEnabled=1
```

Callback count advanced:

```text
39464 -> 42488 -> 49335
```

Each live snapshot reported zero deadline misses, and final post-stop telemetry
reported:

```text
count=75473
avgUs=100.180
maxUs=231.300
deadlineUs=666.667
misses=0
maxLoadPct=34.70
bankSwitches=0
bypassTransitions=0
bypassedBlocks=0
stateResets=0
```

Playback remained clean before, during and after repeated status requests.

This confirms the static/read-only transport and telemetry path. Reflection of
externally initiated live-preset and bypass mutations remains pending under
runtime-status v1 acceptance item 6.


### Confirmed - Phase 3 runtime-status v0.11 live-preset reflection

Before external live publication:

```text
generation=1
sourceFnv1a64=7A3D83EE12CE8281
preampDb=-5.800000
bankSwitches=0
stateResets=0
misses=0
```

After `InlineEqPresetControl.exe` published the existing preamp-only fixture,
the independent runtime-status client reported:

```text
generation=2
sourceFnv1a64=2B41513ACACD986F
preampDb=-6.000000
bankSwitches=1
stateResets=0
misses=0
```

Final callback telemetry remained clean:

```text
count=76067
avgUs=100.343
maxUs=152.000
deadlineUs=666.667
misses=0
maxLoadPct=22.80
bankSwitches=1
bypassTransitions=0
bypassedBlocks=0
stateResets=0
```

Playback remained artifact-free. This confirms read-only reflection of an
externally initiated live-preset state change.


### Confirmed - Phase 3 runtime-status v0.11 bypass reflection

Runtime-status snapshots reflected the external bypass sequence:

```text
initial:
requestedEnabled=1
appliedEnabled=1
bypassTransitions=0
bypassedBlocks=0
stateResets=0

settled OFF:
requestedEnabled=0
appliedEnabled=0
bypassTransitions=1
bypassedBlocks=1520
stateResets=0

settled ON:
requestedEnabled=1
appliedEnabled=1
bypassTransitions=2
bypassedBlocks=13369
stateResets=1
```

The active preset remained canonical generation 1 / FNV
`7A3D83EE12CE8281` / preamp `-5.8 dB`, and `bankSwitches=0`.

Final callback telemetry:

```text
count=84896
avgUs=100.306
maxUs=154.600
deadlineUs=666.667
misses=0
maxLoadPct=23.19
bankSwitches=0
bypassTransitions=2
bypassedBlocks=13369
stateResets=1
```

Playback remained artifact-free before, during and after bypass. This closes
runtime-status v1 acceptance item 6 and Phase 3 step 2.


## Phase 3 control-services v0.12 evidence

### Confirmed - reusable service build and offline validation

The clean v0.12 build succeeded at `4d085dd862215cb8f48d3ecade0c2df209724f39`.

Validation output:

```text
REFERENCE_MATCH=PASS
SCHEMA_V1_TESTS=PASS
EQAPO_TEXT_TESTS=PASS
EQAPO_REFERENCE_MATCH=PASS
EQAPO_ROUNDTRIP=PASS
OUTPUT_PAIR_ROUTING_TESTS=PASS
HEADROOM_TESTS=PASS
HEADROOM_REFERENCE_MATCH=PASS
LIVE_PRESET_VALIDATION_TESTS=PASS
LIVE_PRESET_FIXTURE=PASS
BYPASS_STATE_TESTS=PASS
RUNTIME_STATUS_MATH_TESTS=PASS
CONTROL_SERVICES_TESTS=PASS
```

Built artifact identities:

```text
InlineEqAsioProxy.dll
Length 119808 bytes
SHA256 10468703C154318255A79008973321A123D7D0726032788DA3C34DFD6D8050AE

YamahaInlineEQControl.exe
Length 12288 bytes
SHA256 B813F3B8C5B8D450908075F0E72F946D8BDD0B60AF0D696B70F38C3173BB25C7

InlineEqPresetProbe.exe
Length 60928 bytes
SHA256 75AFC7A624D750AB23D30F8C4CDDCB7A4B7AE7CE675C303A875B9954A38D1F45

InlineEqEqApoProbe.exe
Length 200192 bytes
SHA256 446CA321A35DAB3947EC1DA0067F4330EA86B30698EE9BC9A2D6767EFE3FCA26

InlineEqOutputPairProbe.exe
Length 12800 bytes
SHA256 E86AC2DF9A56D01ACB4A3554B0028D5FE37C9BAF1AF117843870AB50BFBB2340

InlineEqHeadroomProbe.exe
Length 73728 bytes
SHA256 4DB5473FB131D7353C4B950E49D50A4E6D6CC20CD67ECF0C093A9AD0F1A3CCD5

InlineEqPresetControl.exe
Length 18432 bytes
SHA256 DC65031F75415AE2E40A6763DA7A03D31C39BDB1D334966CBF96C70F04224E3F

InlineEqLivePresetProbe.exe
Length 30720 bytes
SHA256 3E4DA2EB15CBE855E40C1FED4D6CE2B396C8E2E5CF3D3713E2E28DF09BD8523E

InlineEqBypassStateProbe.exe
Length 11264 bytes
SHA256 6D806F6DA0DC9BB171B31BEC09C719E7C40DE7E13391FF5DA7DD1B845C60A002

InlineEqRuntimeStatus.exe
Length 15872 bytes
SHA256 FA9B55016147184C22C83D2ADC9F8E0C56503470DE4DEB65E8D594357556F8A0

InlineEqRuntimeStatusProbe.exe
Length 11776 bytes
SHA256 C87E7FAB1B40699C179C679929691055CFCEC0271FAA46BD41C692DB25225C3E

InlineEqControlServicesProbe.exe
Length 195584 bytes
SHA256 C0182DEA7E1FCB838614BFEA86634358621C3A2442C80B7E9A0EC3D52FF21076

InlineEqControlServices.lib
Length 1200190 bytes
SHA256 74D56185E2EF59106F203B6309C0CAC7460A374F2D3CDB639E2145908B8A9E55

presets\DT770-Oratory1990.json
Length 991 bytes
SHA256 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0

presets\DT770-PreampMinus6.json
Length 877 bytes
SHA256 3A007BA34FBA29AA2C493A88A9C46EA5E5F65CEDE2AC826540273E8D0C1A1180
```

This confirms the shared control-services build and all retained offline
semantics. Registered proxy identity, installed backend-catalog observation and
Yamaha runtime behavior remain separate acceptance gates.


### Confirmed - Phase 3 control-services v0.12 registered artifact identity

The shared InlineEQ ASIO CLSID remained
`{2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}` and now resolves to the exact v0.12
proxy build:

```text
InlineEqAsioProxy.dll
Length: 119808 bytes
SHA256: 10468703C154318255A79008973321A123D7D0726032788DA3C34DFD6D8050AE
```

Reusable control-service artifacts:

```text
InlineEqControlServicesProbe.exe
SHA256: C0182DEA7E1FCB838614BFEA86634358621C3A2442C80B7E9A0EC3D52FF21076

InlineEqControlServices.lib
SHA256: 74D56185E2EF59106F203B6309C0CAC7460A374F2D3CDB639E2145908B8A9E55
```

Runtime-status client:

```text
InlineEqRuntimeStatus.exe
SHA256: FA9B55016147184C22C83D2ADC9F8E0C56503470DE4DEB65E8D594357556F8A0
```

Canonical preset:

```text
DT770-Oratory1990.json
SHA256: 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0
```

This proves registration/artifact identity only. Shared installed-backend
catalog enumeration and Yamaha runtime behavior remain separate step-3
acceptance gates.


### Confirmed - Phase 3 control-services v0.12 installed catalog observation

`InlineEqControlServicesProbe.exe --list` exited `0` and reported the
installed Yamaha backend:

```text
key=Yamaha Steinberg USB ASIO
description=Yamaha Steinberg USB ASIO
clsid={CB7F9FFD-A33B-48B2-8BC0-437D94F37142}
```

The current production InlineEQ proxy CLSID
`{2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}` was absent from the returned
catalog as required.

HKCU configuration remained:

```text
BackendName  : Yamaha Steinberg USB ASIO
BackendCLSID : {CB7F9FFD-A33B-48B2-8BC0-437D94F37142}
```

The catalog also contained an unclassified installed entry:

```text
key=Yamaha A1 Inline EQ Proxy
description=Yamaha A1 Inline EQ Proxy
clsid={A7C1D55B-0C4F-4F86-9D8A-6E2C20A9D641}
```

Its provenance is **Unknown** pending a read-only registry/COM target audit.


### Confirmed - legacy installed entry identity

Read-only registry/COM inspection established that:

```text
Yamaha A1 Inline EQ Proxy
{A7C1D55B-0C4F-4F86-9D8A-6E2C20A9D641}
```

maps to:

```text
C:\Users\SoR\Downloads\Yamaha_A1_InlineEQ_Proxy_v0_4\build-x64\Release\YamahaA1InlineEQProxy.dll
SHA256 9B921A3849624C8CC6DE0232F8A80E391DEAE8C5BFA3469B08DC4FC4AC21D18E
```

This hash exactly matches the canonical frozen v0.4 prototype artifact.
Therefore the installed catalog entry is **Confirmed** legacy InlineEQ
prototype state rather than an unrelated ASIO backend.

Owner authorized removing the stale registration.


### Confirmed - legacy v0.4 cleanup and clean backend catalog

The owner-authorized stale-v0.4 cleanup produced:

```text
Legacy ASIO exists: False
Legacy COM exists:  False
Legacy folder exists: False
Catalog ExitCode=0
```

The reusable catalog still reports Yamaha:

```text
key=Yamaha Steinberg USB ASIO
description=Yamaha Steinberg USB ASIO
clsid={CB7F9FFD-A33B-48B2-8BC0-437D94F37142}
```

and no longer reports the legacy v0.4 proxy CLSID
`{A7C1D55B-0C4F-4F86-9D8A-6E2C20A9D641}`.

Configured backend and production InlineEQ registration remained unchanged.


### Confirmed - Phase 3 control-services v0.12 final runtime acceptance

The refactored v0.12 proxy linked against the reusable control-services library
resolved and ran the configured Yamaha backend at the validated settings:

```text
backend=Yamaha Steinberg USB ASIO
backendClsid={CB7F9FFD-A33B-48B2-8BC0-437D94F37142}
sampleRate=96000
bufferSize=64
latency=224/224
outputChannels=0,1
outputEntries=2,3
sampleType=18
generation=1
sourceFnv1a64=7A3D83EE12CE8281
preampDb=-5.8
```

Callback count advanced across repeated status requests:

```text
35756 -> 42551
```

Final post-stop telemetry:

```text
count=67238
avgUs=100.005
maxUs=212.500
deadlineUs=666.667
misses=0
maxLoadPct=31.88
bankSwitches=0
bypassTransitions=0
bypassedBlocks=0
stateResets=0
```

Playback remained clean before, during and through normal shutdown.

This closes Phase 3 step 3.


## Phase 3 control-panel shell v0.13 evidence

### Confirmed - clean build and offline state validation

The clean v0.13 build at `f6e8590be2ebdfd415818d4ba260b98db0af03f0` passed every retained gate and the new:

```text
CONTROL_PANEL_STATE_TESTS=PASS
```

Key step-4 artifacts:

```text
InlineEqRuntimeStatusClient.lib
Length 66902
SHA256 153B437B485F7BCEA844195C341485A527571E94D9EED27225A183191B88878A

InlineEqControlPanelModel.lib
Length 66650
SHA256 F9573C30D3C3449E1A073E3F7F952143A648AC58118EF44915A47DEDAE8CB383

InlineEqControlPanel.exe
Length 47616
SHA256 62E9FFFFD6A3C20352887161F37C058F424F92766F5EADEF556474661229DE2A

InlineEqControlPanelStateProbe.exe
Length 21504
SHA256 3C4C82E62730F164B14E9287DAE1D0CC4CC31C4C3903F76639DFCC2B4D76F21C
```

The canonical preset remains:

```text
DT770-Oratory1990.json
SHA256 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0
```

UI behavior and persisted backend/restart-required semantics remain separate
runtime acceptance gates.


### Confirmed - Phase 3 v0.13 initial control-panel UI behavior

With the validated v0.12 proxy still registered and an active Yamaha
96 kHz / 64-sample stream, `InlineEqControlPanel.exe` initially showed:

```text
combo: Yamaha Steinberg USB ASIO
saved backend: Yamaha
runtime backend: Yamaha / stream active
Apply: disabled
state: Active backend matches saved configuration.
```

Selecting ReaRoute without Apply produced GUI dirty state only:

```text
Apply enabled
unsaved/restart message displayed
saved backend remained Yamaha
runtime backend remained Yamaha
HKCU remained Yamaha
```

Refresh restored the Yamaha combo selection and disabled Apply. Playback
remained clean.

This confirms the no-Apply path does not write backend configuration or
retarget the allocated stream.


### Confirmed - Phase 3 v0.13 persisted backend / restart-required semantics

Applying ReaRoute while Yamaha remained allocated changed HKCU to:

```text
ReaRoute ASIO (x64)
{9761988D-FB5D-4258-9AE4-0B99B5D5FD33}
```

while runtime-status continued to report the already allocated Yamaha backend
at 96 kHz / 64 samples / 224+224 latency. The GUI displayed
`RESTART REQUIRED`, playback remained clean and deadline misses remained 0.

Yamaha was then restored through the same GUI Apply path. HKCU returned to the
canonical Yamaha CLSID, runtime remained Yamaha, Apply disabled, and the
active-match message returned.

This confirms Apply persists future backend selection without retargeting the
allocated stream.


### Confirmed - Phase 3 v0.13 no-stream UI semantics

With Potato fully closed and Yamaha still persisted, runtime-status returned the
normal no-server condition with exit code 5.

The control panel showed:

```text
Runtime backend: no allocated InlineEQ stream
Apply: disabled
No allocated InlineEQ stream. Saved backend will apply on next start.
```

The backend combo and saved backend remained Yamaha.

This closes the final control-panel-shell v1 acceptance condition and therefore
closes Phase 3 step 4.


## Phase 3 preset editor v0.14 evidence

### Confirmed - clean build and offline editor/response validation

The clean v0.14 build at `c4cb160d70b5be126048f791d48eb046c5237627` passed every retained gate plus:

```text
RESPONSE_CURVE_TESTS=PASS
PRESET_EDITOR_MODEL_TESTS=PASS
```

Key step-5 artifacts:

```text
InlineEqPresetEditorModel.lib
Length 177766
SHA256 350863CB80BADE35CAE38CF6CBD89418E4AE5B44C1D3C20D6C180C5519943E1B

InlineEqControlPanel.exe
Length 139776
SHA256 B10573A2737EA52F9777EAC1EDE7DDB6C436D99D723F637CB026ACF7580AD551

InlineEqPresetEditorModelProbe.exe
Length 38400
SHA256 5D69400967554EC734E86F56BE57B9BA6E50859669F4EDD55B8F73659B438A46
```

The canonical preset remains:

```text
DT770-Oratory1990.json
SHA256 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0
```

UI behavior and local-only editing remain separate runtime acceptance gates.


### Confirmed - Phase 3 v0.14 initial editor UI/runtime observation

The v0.14 GUI loaded the canonical DT770 model with channels 0/1, ten filters,
preamp -5.8 dB, a visible modeled response at runtime 96 kHz, modeled headroom
0.30 dB and recommended preamp -5.8 dB.

Runtime state remained generation 1 / FNV `7A3D83EE12CE8281` / preamp -5.8 dB,
with zero bank switches and zero deadline misses while playback remained clean.

The accompanying screenshot also established layout defects: the bottom
local-only notice is clipped, editor labels/fields are cramped, and the window
is fixed-size rather than responsive. These are promoted to Phase 3 step-5
acceptance defects before further edit/drag behavior testing.


### Confirmed - Phase 3 v0.15 responsive-layout build

The clean layout-only v0.15 build passed every retained gate, including:

```text
RESPONSE_CURVE_TESTS=PASS
CONTROL_PANEL_STATE_TESTS=PASS
PRESET_EDITOR_MODEL_TESTS=PASS
Build succeeded.
```

Key layout artifact:

```text
InlineEqControlPanel.exe
Length 145920
SHA256 C70E574E2A562DD1A70BB045C9FD10F41E521C3CB7141D875DEA274D5E3177F8
```

Canonical preset remained:

```text
DT770-Oratory1990.json
SHA256 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0
```

Visual/layout behavior remains a separate acceptance gate.


### Confirmed - Phase 3 v0.16 full-range response-plot build

The clean v0.16 build passed every retained gate plus:

```text
PLOT_RANGE_TESTS=PASS
```

Key plot artifact:

```text
InlineEqControlPanel.exe
Length 148992
SHA256 5441AF84F3BD2265CD2CBA04F06B9614F837595CA7120DDBE74AAD4A2AA102B9
```

The canonical preset remains:

```text
DT770-Oratory1990.json
SHA256 437F9C3544669BE37187DCF2D52B4F0D53DE1E74054038AC24E735787ABD30D0
```

Visual full-range plot behavior remains a separate acceptance gate.
