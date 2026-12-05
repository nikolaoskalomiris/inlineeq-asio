# ASIO sample-format compatibility contract v1

Status: **accepted; v0.36 is the canonical development runtime**

Date: 2026-12-05

## Purpose

InlineEQ's selected output pair must not be restricted to the Yamaha-tested
`ASIOSTInt32LSB` representation.

This contract generalizes only the PCM sample representation at the host/proxy
and proxy/backend buffer boundary. It does not reopen the accepted
callback-completion bridge, backend-driven sample-rate policy, runtime-variable
buffer policy, preset/control semantics or filter design.

Accepted runtime baseline remains:

~~~text
InlineEqAsioProxyV035.dll
bytes 255488
SHA256 ACB44EDB80345DEC107918304B2AC4A3C9BB8BF732EA59907A2202348DE1479C
~~~

Successor implementation tree and pinned owner-built artifact:

~~~text
source build commit 1885abfac136df09403f18881a45b7fb5d0fb05b
production/phase5-sample-format-v0.36/build-sample-format-x64/Release/InlineEqAsioProxyV036.dll
bytes 261120
SHA256 C3A9483149CD7313B4672F31FDE7FBF630185070517B0C60B56BEC2375DA88D0
~~~

## Source contract

The inspected ASIO 2.3 `ASIOSampleType` definitions contain eighteen PCM
representations and three DSD representations.

PCM:

| ASIO type | Value | Container | Encoding |
| --- | ---: | ---: | --- |
| ASIOSTInt16MSB | 0 | 2 bytes | signed integer, big-endian |
| ASIOSTInt24MSB | 1 | 3 bytes | signed integer, big-endian |
| ASIOSTInt32MSB | 2 | 4 bytes | signed integer, big-endian |
| ASIOSTFloat32MSB | 3 | 4 bytes | IEEE-754 float, big-endian |
| ASIOSTFloat64MSB | 4 | 8 bytes | IEEE-754 double, big-endian |
| ASIOSTInt32MSB16 | 8 | 4 bytes | signed 16-bit, right-aligned/sign-extended |
| ASIOSTInt32MSB18 | 9 | 4 bytes | signed 18-bit, right-aligned/sign-extended |
| ASIOSTInt32MSB20 | 10 | 4 bytes | signed 20-bit, right-aligned/sign-extended |
| ASIOSTInt32MSB24 | 11 | 4 bytes | signed 24-bit, right-aligned/sign-extended |
| ASIOSTInt16LSB | 16 | 2 bytes | signed integer, little-endian |
| ASIOSTInt24LSB | 17 | 3 bytes | signed integer, little-endian |
| ASIOSTInt32LSB | 18 | 4 bytes | signed integer, little-endian |
| ASIOSTFloat32LSB | 19 | 4 bytes | IEEE-754 float, little-endian |
| ASIOSTFloat64LSB | 20 | 8 bytes | IEEE-754 double, little-endian |
| ASIOSTInt32LSB16 | 24 | 4 bytes | signed 16-bit, right-aligned/sign-extended |
| ASIOSTInt32LSB18 | 25 | 4 bytes | signed 18-bit, right-aligned/sign-extended |
| ASIOSTInt32LSB20 | 26 | 4 bytes | signed 20-bit, right-aligned/sign-extended |
| ASIOSTInt32LSB24 | 27 | 4 bytes | signed 24-bit, right-aligned/sign-extended |

DSD:

~~~text
ASIOSTDSDInt8LSB1 = 32
ASIOSTDSDInt8MSB1 = 33
ASIOSTDSDInt8NER8 = 40
~~~

The numeric contract is compile-time asserted against the owner's pinned local
SDK during the deterministic probe. If the local SDK differs, the build must
fail and the difference must be reviewed rather than normalized silently.

Reference material inspected for this contract:

- Steinberg ASIO SDK 2.3 sample-format specification;
- the public `audiosdk/asio` mirror, `common/asio.h`, inspected at the
  revision surfaced during this implementation.

No SDK headers or proprietary driver files are committed to this repository.

## PCM normalization

### Signed integer formats

The DSP domain is normalized double precision.

For an N-bit signed integer sample:

~~~text
decode = signedValue / 2^(N-1)
~~~

So digital negative full scale maps exactly to `-1.0`, while positive full
scale maps to the largest representable value below `+1.0`.

Encoding rounds to nearest with the existing away-from-zero half-step behavior
and saturates to the N-bit signed range.

For the ordinary 16/24/32-bit ASIO integer formats, the entire container is
interpreted in the declared byte order. Lower unused precision bits from a
backend that carries fewer meaningful bits in that container remain naturally
part of the container value and do not require a separate hidden precision
parameter.

For `Int32*16/18/20/24`, the meaningful sample is right-aligned in the
32-bit container. Decode sign-extends from the declared valid sign bit. Encode
writes a sign-extended 32-bit container.

### Float32 / Float64

IEEE-754 bit patterns are converted explicitly according to ASIO byte order.

Finite floating-point values are not clipped merely because they exceed
`+/-1.0`; float ASIO paths may carry finite over-range values.

NaN and positive/negative infinity from the ASIO source are sanitized to
`0.0` before entering the DSP domain. A non-finite value presented to the
format encoder is written as `0.0`. This prevents a non-finite source sample
from entering persistent IIR history; it does not claim automatic recovery
from a separate arithmetic overflow that occurs after filter state has already
been updated.

## DSD policy

DSD is not a PCM sample representation. The existing preamp/biquad path is a
PCM signal-processing path and must not reinterpret DSD bytes as PCM.

v0.36 therefore rejects all three ASIO DSD types during non-realtime stream
preparation.

Adding a DSD mode in the future would require a separately designed signal
path and acceptance contract.

## Stereo format policy

The selected left and right output channels must currently expose the same
`ASIOSampleType`.

A mixed-format selected stereo pair fails closed.

This keeps one immutable stream format descriptor and one RuntimeStatus
`sampleType` value truthful. Supporting asymmetric selected-pair sample
representations is a later extension if a real backend demonstrates that need.

## Realtime architecture

Before backend buffers are exposed to the host:

1. query selected output channel metadata;
2. resolve the selected PCM format;
3. reject unsupported/DSD/mixed selected-pair formats;
4. compute `bytesPerSample`;
5. allocate two double-buffer halves for each selected channel as raw,
   64-byte-aligned storage;
6. store the immutable stream format descriptor.

The callback path then performs only:

~~~text
raw selected shadow bytes
  -> decode PCM sample to double
  -> existing preamp + 10-band prepared biquad bank
  -> encode double to original PCM representation
  -> selected backend buffer
~~~

Bypass and stale-sample-rate fail-safe paths copy the exact raw selected buffer
bytes rather than decode/re-encode them.

For the accepted signed-32-bit little-endian representation, v0.36 selects a
structural fast path that keeps the direct Int32 normalization/quantization
execution shape used by v0.35. This is an optimization, not a capability gate;
all other supported PCM descriptors use the generic adapter path.

Non-selected channels remain backend-direct exactly as in accepted v0.35.

## Realtime invariants

The format generalization must preserve:

- no allocation in an audio callback;
- no locks/waits in an audio callback;
- no filesystem/registry/logging/GUI/IPC work in an audio callback;
- no new audio FIFO or block delay;
- no coefficient calculation in an audio callback;
- one prepared immutable parameter bank pinned for each processed block;
- fail-closed behavior on unsupported representation or invalid lifecycle
  state;
- callback-completion state semantics unchanged;
- sample-rate invalidation semantics unchanged.

## Deterministic acceptance

`InlineEqSampleFormatProbe.exe` must emit:

~~~text
SAMPLE_FORMAT_ENUM_CONTRACT=PASS
SAMPLE_FORMAT_PCM_DESCRIPTOR_TESTS=PASS
SAMPLE_FORMAT_PCM_ROUNDTRIP_TESTS=PASS
SAMPLE_FORMAT_ENDIAN_LAYOUT_TESTS=PASS
SAMPLE_FORMAT_RANGE_POLICY_TESTS=PASS
SAMPLE_FORMAT_DSD_FAIL_CLOSED=PASS
SAMPLE_FORMAT_NONFINITE_SANITIZE=PASS
SAMPLE_FORMAT_PCM_ADAPTERS=PASS
~~~

The v0.36 build must additionally emit:

~~~text
SAMPLE_FORMAT_ADAPTER_TESTS=PASS
SAMPLE_FORMAT_RUNTIME_PCM_ADAPTERS=PASS
SAMPLE_FORMAT_ACCEPTED_INT32_FAST_PATH=PASS
SUCCESSOR_REGISTRATION_DISABLED=PASS
SUCCESSOR_DISTINCT_DLL_NAME=PASS
~~~

All inherited v0.35 deterministic gates remain required.

## Artifact isolation gate

v0.36 must build only to:

~~~text
production/phase5-sample-format-v0.36/build-sample-format-x64/
InlineEqAsioProxyV036.dll
~~~

The accepted v0.35 build path must remain untouched.

v0.36 registration exports and local registration scripts remain disabled. The
successful owner-build identity is now pinned by
`tools/Switch-InlineEqV036Candidate.ps1`, which changes only canonical x64
`InprocServer32` during the controlled live gate and restores accepted v0.35
on rollback.

## Live acceptance result

The pinned v0.36 artifact completed the Yamaha inherited regression at
96 kHz / 64 samples:

~~~text
sampleType=18
callbackCount=41672
maxCallbackUs=484.7
maxLoadPct=72.71
deadlineUs=666.667
deadlineMisses=0
prepared log match=PASS
stream config=PASS
~~~

Owner interaction with EQ/bypass/Listen/Apply/Hardware Panel was reported good.

After normal shutdown:

~~~text
postStopCallbackCount=181011
postStopMaxLoadPct=72.71
postStopDeadlineMisses=0
stop rc=0
stop bridgeFaultCode=0
stop bridgeFaultCount=0
disposeBuffers rc=0
dispose bridgeFaultCode=0
dispose bridgeFaultCount=0
clean stop/dispose=PASS
live regression shutdown=PASS
~~~

This closes the v0.36 canonical-promotion gate for Yamaha sample type 18.

## Evidence boundary

**Confirmed source design:** v0.36 has explicit conversion definitions and
deterministic byte-vector tests for all eighteen ASIO 2.3 PCM enum entries.

**Confirmed owner build:** MSVC x64 compilation against the pinned local SDK
passed, including all deterministic sample-format probes and inherited gates.

**Confirmed Yamaha live substitution:** v0.36 preserved clean audible behavior
at 96 kHz / 64 samples with sample type 18, zero deadline misses and clean
shutdown. Its observed maximum callback load was 72.71%, higher than the v0.35
50.28% baseline, so peak timing headroom is reduced in this observed run.

**Unknown until another backend is tested:** real-driver behavior for any
non-Int32LSB PCM representation.

Do not state universal ASIO-device compatibility before backend-specific live
gates exist for additional PCM representations. v0.36 is accepted as the
canonical Yamaha-backed development runtime, not as proof that every ASIO
driver implements every supported PCM representation correctly.
