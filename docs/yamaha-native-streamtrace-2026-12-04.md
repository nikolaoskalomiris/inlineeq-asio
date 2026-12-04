# Yamaha direct native stream trace - 2026-12-04

Status: canonical target-specific evidence for the ASIO callback-contract investigation.

## Artifact identity

Owner-supplied archive:

```text
UR22_ASIOStream_20261204_123738.zip
size=257138
SHA256=FFBF60B5644E83F13AF17ECDF6A034937C47731E74E916767F6F7DD39EAB8B51
```

Contained artifacts:

```text
callbacks.csv
size=1197424
SHA256=557C14C2E4B8F32EC62F2AA9BE3FFAB9D46A5BD7983A0F6658F8B668DA31E71C

summary.txt
size=2800
SHA256=DCFF0A69379B0391E5CF07048521CF3AD8E3CCD0F171E74C9A05AF708A5E25BB

harness_hash.txt
size=210
SHA256=256982B76C54ABF9313C46C6FC7556465FCB9120BBBF2D3C1498E4211AE644BB
```

Harness executable recorded inside the archive:

```text
UR22_ASIOStreamTrace.exe
SHA256=2298CA0826FB361C3C145C6C5A53A9B3B56C1276E9D14F89F165FE188C761861
```

## Confirmed Yamaha target state

The direct harness opened Yamaha Steinberg USB ASIO without InlineEQ or
Voicemeeter and observed:

```text
sampleRate=96000
ASIO buffer min/max/preferred=64/64/64
inputLatency=224
outputLatency=224
kAsioGetInternalBufferSamples input=96 output=96
kAsioCanReportOverload=ASE_SUCCESS
ASIOOutputReady supported=yes
sampleType=18 / ASIOSTInt32LSB
```

The 10-second stream produced 14940 callbacks.

**Confirmed:**

- all 14940 callbacks were `bufferSwitchTimeInfo`;
- `process_now=1` for all 14940 callbacks;
- all callbacks used one Win32 thread ID;
- buffer indices alternated 0/1 with zero violations;
- every recorded sample-position delta was exactly 64;
- zero overload messages;
- zero resync requests;
- zero reset requests;
- zero latency-change messages;
- zero buffer-size-change messages;
- zero sample-rate-change callbacks;
- no fixed trace records were dropped.

Therefore the generic `directProcess=false` path is not exercised by Yamaha in
this exact 96 kHz / 64-sample direct-host trace.

Yamaha also positively supports `ASIOOutputReady()`, so the v0.12 proxy's
synthetic in-callback `ASE_OK` does not disagree with the direct backend
capability result for this target. It remains a generic proxy-contract defect,
but this trace does not support it as the target-specific stall initiator.

## Callback cadence

The first stream startup contains one 41.3338 ms transient between callbacks 1
and 2. Sample position still advances by only one 64-sample block across that
startup event.

After callback 2, the steady-state interval statistics are:

```text
count=14937
min=0.0032 ms
mean=0.6666585 ms
median=0.9927 ms
max=1.1394 ms
intervals <0.05 ms=4944
intervals >1.2 ms=0
```

The stable cadence repeatedly forms three 64-sample callbacks per approximately
2.000 ms. Typical interval pattern:

```text
~0.99 ms, ~0.007-0.010 ms, ~0.99 ms
```

This is consistent with the driver's reported 96-sample internal buffering:
three external 64-sample blocks equal 192 samples, matching two internal
96-sample blocks.

**Important:** the existing proxy telemetry's fixed 64/96000 = 666.667 us
"deadline" is only a nominal block-duration metric. It does not describe the
actual Yamaha callback-start cadence, which is deliberately bursty because
64-sample host buffers and 96-sample internal buffers are not commensurate.

Do not infer that the ~7-10 us inter-callback gaps are themselves hard host
processing deadlines. They are observed start-to-start spacing with the
lightweight native harness. The actual completion budget must be established
from callback/outputReady behavior rather than guessed from those gaps.

## Relation to the captured long-run silence

Historical registered-v0.12 evidence shows callback processing around 100 us
average and callback counts continuing at the expected approximately 1500/s
rate even during the captured silent state.

Therefore:

- callback cessation is disfavored;
- direct Yamaha callback generation is healthy in a clean short run;
- raw CPU saturation remains disfavored;
- the next useful boundary is the Voicemeeter -> proxy -> Yamaha completion
  lifecycle, not another generic system trace.

A targeted diagnostic must establish, with no audio buffering and no semantic
change to DSP:

- callback entry depth / overlap;
- callback-start interval distribution under the real proxy workload;
- Yamaha `directProcess` values at the proxy boundary;
- host `outputReady()` count and whether calls occur inside or outside the
  forwarded host callback;
- backend `outputReady()` count/return value;
- ASIO message counts, especially overload/resync/reset.

No successor proxy registration is authorized by this document.


## Owner Windows endpoint topology clarification

The production workstation is intentionally configured so that Windows shared
audio exposes/uses Voicemeeter Input as the normal playback path.

Owner-confirmed topology:

- Voicemeeter Input is the Windows audio endpoint used by the workstation;
- Yamaha Windows playback/recording endpoints are disabled in Windows Sound
  settings so Windows applications cannot accidentally select them;
- the Yamaha hardware/device remains enabled in Device Manager;
- Yamaha Steinberg USB ASIO remains directly openable by ASIO clients.

Therefore the successful direct-Yamaha native trace is compatible with the
owner's normal configuration. Disabling a Yamaha Windows/WDM endpoint in Sound
settings did not disable the Yamaha ASIO driver or hardware device.

This also changes interpretation of the prior stall symptom: the Windows Sound
meter for the default Voicemeeter endpoint freezing together with Voicemeeter
does not by itself prove a separate Yamaha/WDM or Windows endpoint failure.
It is consistent with the normal Windows shared-audio path terminating at
Voicemeeter while that engine is no longer making audio progress.

No Windows fallback to a Yamaha playback endpoint should be assumed in this
configuration.


## Callback-topology harness v1.2 prepared

Owner supplied the exact source-only harness snapshot:

```text
UR22_ASIO_Native_StreamTrace_harness-src.zip
size=11895
SHA256=258A6A735065E0C2B4D298972F231081A813C3C99180F7F91399673E64060CA0
```

Source identities inside that snapshot:

```text
UR22_ASIOStreamTrace.cpp
SHA256=7EF09C570045ABF78208A0553695FE37E698AF4587D6A27E87B7E5B5EE49D41C

Build.ps1
SHA256=454121C9A2CE30E786AFA031B85DB34D5F60218F040C37154400C53C0172CD46

RunTrace.ps1
SHA256=D2E51E874E01DCBF33322D12FBF0D8B451FB71DD6515829FC1A9B0AB6A96E7BC
```

A diagnostic-only v1.2 source patch has been prepared from this exact snapshot.

Patch artifact:

```text
UR22_ASIO_Native_StreamTrace_v1.2_patch.zip
size=13772
SHA256=26BE5343DF77686F9332D3707C9EF5AC015BF7CC16EBF15F547E8E25BA3CB2A9
```

Patched source identity:

```text
UR22_ASIOStreamTrace.cpp
SHA256=6A8103D3C6FDDFACFB1F7D4147CB10E5DD803F606FBC1EFF1A8BFA58ABB6F1A
```

The patch preserves the existing stream behavior:

- same Yamaha driver;
- same preferred ASIO buffers;
- same digital-silence output;
- same per-callback ASIOOutputReady call when supported.

It adds only fixed callback-path diagnostic state:

- callback entry/exit QPC timestamps and duration;
- active callback count and maximum concurrency;
- same-thread callback recursion depth;
- callback entry while ASIOOutputReady is active;
- ASIOOutputReady call duration and exact return code.

Static source audit confirms no new callback-path heap allocation, mutex/wait,
file I/O, console output, sleep, audio FIFO or DSP. Output formatting remains
after ASIOStop.

Owner MSVC build/run is still required before these measurements become
runtime evidence.
