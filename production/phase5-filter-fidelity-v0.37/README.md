# InlineEQ ASIO v0.36 PCM sample-format successor

Status: **accepted canonical development runtime**

v0.36 is forked from the accepted canonical v0.35 backend-driven runtime. It
exists in a distinct tree and produces a distinct DLL so the registered v0.35
artifact is never rebuilt or overwritten in place.

Immediate rollback/recovery runtime:

~~~text
source build commit 838a0b3fad09a340d0c05c1ae7fbec5a3b656c48
production/phase5-sample-rate-v0.35/build-sample-rate-x64/Release/InlineEqAsioProxyV035.dll
bytes 255488
SHA256 ACB44EDB80345DEC107918304B2AC4A3C9BB8BF732EA59907A2202348DE1479C
~~~

Accepted canonical v0.36 runtime:

~~~text
source build commit 1885abfac136df09403f18881a45b7fb5d0fb05b
production/phase5-sample-format-v0.36/build-sample-format-x64/Release/InlineEqAsioProxyV036.dll
bytes 261120
SHA256 C3A9483149CD7313B4672F31FDE7FBF630185070517B0C60B56BEC2375DA88D0
canonical InprocServer32 target; self-registration exports remain disabled
~~~

## Scope

The accepted v0.35 callback-completion bridge, backend-driven sample-rate
policy, runtime-variable buffer path, prepared immutable parameter banks,
bypass/Listen/Apply semantics and control panel are inherited unchanged in
architecture.

The bounded v0.36 change removes the selected-output
`ASIOSTInt32LSB`-only transport assumption.

A per-stream immutable sample-format descriptor is prepared before realtime
processing. The selected output pair is shadowed as raw bytes whose size is:

~~~text
bufferFrames * bytesPerSample
~~~

The callback converts each selected PCM sample to the existing normalized
double DSP domain, applies the existing preamp/biquads, and converts back to the
same ASIO PCM representation. The accepted signed-32-bit little-endian layout
is recognized structurally and retains a direct Int32 conversion fast path so
the Yamaha regression does not pay the generic adapter dispatch cost.

No sample-format discovery, allocation, logging, file I/O, registry access,
mutex acquisition or coefficient construction is added to the callback.

## Supported PCM representations

v0.36 implements all PCM sample-type entries in the inspected ASIO 2.3
`ASIOSampleType` enum:

~~~text
ASIOSTInt16MSB
ASIOSTInt24MSB
ASIOSTInt32MSB
ASIOSTFloat32MSB
ASIOSTFloat64MSB
ASIOSTInt32MSB16
ASIOSTInt32MSB18
ASIOSTInt32MSB20
ASIOSTInt32MSB24

ASIOSTInt16LSB
ASIOSTInt24LSB
ASIOSTInt32LSB
ASIOSTFloat32LSB
ASIOSTFloat64LSB
ASIOSTInt32LSB16
ASIOSTInt32LSB18
ASIOSTInt32LSB20
ASIOSTInt32LSB24
~~~

The ordinary integer formats use their complete 2/3/4-byte signed container in
the ASIO-defined byte order. The `Int32*16/18/20/24` variants use a four-byte
container with right-aligned signed sample bits and sign extension.

Integer output is quantized/saturated at normalized signed full scale. Float32
and Float64 preserve finite values outside +/-1 rather than introducing an
integer-style clip. Non-finite float source samples decode to digital silence
before the filters, and non-finite values presented to the format encoder are
written as silence. This prevents non-finite source samples from entering the
IIR state; it does not claim recovery from an independent arithmetic overflow
that occurs after filter state has already been updated.

## Explicitly unsupported in v0.36

DSD is not a PCM byte encoding and is not passed through the biquad PCM path:

~~~text
ASIOSTDSDInt8LSB1
ASIOSTDSDInt8MSB1
ASIOSTDSDInt8NER8
~~~

Those formats fail closed.

The selected left/right output channels must currently report the same
`ASIOSampleType`. A mixed-format stereo pair fails closed rather than
silently converting asymmetric channel representations.

These are explicit product limits, not inferred backend behavior.

## Deterministic format probe

`InlineEqSampleFormatProbe.exe` checks:

- the exact inspected ASIO sample-type numeric contract;
- descriptors for all 18 PCM entries;
- encode/decode round trips;
- endian and right-alignment byte vectors;
- integer saturation and float range policy;
- DSD fail-closed behavior;
- non-finite float sanitization.

Expected markers:

~~~text
SAMPLE_FORMAT_ENUM_CONTRACT=PASS
SAMPLE_FORMAT_PCM_DESCRIPTOR_TESTS=PASS
SAMPLE_FORMAT_PCM_ROUNDTRIP_TESTS=PASS
SAMPLE_FORMAT_ENDIAN_LAYOUT_TESTS=PASS
SAMPLE_FORMAT_RANGE_POLICY_TESTS=PASS
SAMPLE_FORMAT_DSD_FAIL_CLOSED=PASS
SAMPLE_FORMAT_NONFINITE_SANITIZE=PASS
SAMPLE_FORMAT_PCM_ADAPTERS=PASS
SAMPLE_FORMAT_ADAPTER_TESTS=PASS
SAMPLE_FORMAT_RUNTIME_PCM_ADAPTERS=PASS
SAMPLE_FORMAT_ACCEPTED_INT32_FAST_PATH=PASS
~~~

The static enum assertions compile against the owner's pinned local SDK headers,
so a differing SDK enum fails the build instead of being silently assumed.

Canonical design/acceptance contract:

~~~text
../../docs/sample-format-compatibility-v1.md
~~~

## Owner build

Established local ASIO SDK subset:

~~~text
C:\Users\SoR\Downloads\UR22_ASIO_Native_StreamTrace_v1_src\sdk
~~~

From the repository root:

~~~powershell
.\production\phase5-sample-format-v0.36\build.ps1 `
    -AsioSdkDir "C:\Users\SoR\Downloads\UR22_ASIO_Native_StreamTrace_v1_src\sdk"
~~~

The build directory and DLL name are distinct from accepted v0.35:

~~~text
build-sample-format-x64
InlineEqAsioProxyV036.dll
~~~

Close Potato/DAW/other ASIO hosts before the build so inherited named-object probes run in isolation. **Do not roll back, unregister, or switch the accepted v0.35 runtime before this build.** v0.36 is unregistered and isolated by path/name. The build emits `V036_BUILD_BACKEND_IDLE=PASS` before CMake. Its
`DllRegisterServer` / `DllUnregisterServer` exports and local registration
scripts remain fail-closed.

The successful owner build identity above is pinned by `../../tools/Switch-InlineEqV036Candidate.ps1`. The matching runtime validator is `../../tools/Validate-InlineEqV036StreamConfig.ps1`.

## Acceptance result

The Yamaha inherited regression passed at 96 kHz / 64 samples with
`sampleType=18`, zero deadline misses, clean audible/control behavior and
clean stop/dispose with zero callback-bridge faults.

Observed timing:

~~~text
active callbackCount=41672
maxCallbackUs=484.7
maxLoadPct=72.71
deadlineUs=666.667
deadlineMisses=0
postStopCallbackCount=181011
postStopDeadlineMisses=0
~~~

The 72.71% maximum observed load is higher than v0.35's 50.28% baseline and is
retained as a performance observation. It did not cause deadline misses in the
accepted run.

Normal use leaves v0.36 registered. No Candidate action is required on startup
or reboot. v0.35 remains the immediate rollback/recovery runtime.

Hardware evidence for non-Int32LSB PCM representations is still absent. The
offline adapter tests establish conversion correctness, not universal
real-driver compatibility.



A clean v0.36 build plus deterministic adapter tests proves the conversion
contract, but not hardware compatibility with every ASIO backend.

The first live regression is now active: Yamaha at the accepted 96 kHz / 64-sample
topology. Yamaha currently reports sample type 18 (`ASIOSTInt32LSB`), so that
gate proves the generalized transport did not regress the accepted Yamaha path.

Live evidence for non-Int32 PCM formats requires a backend that actually
exposes those formats. Universal ASIO-device support must not be claimed from
offline conversion tests alone.
