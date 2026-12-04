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


## v1.2 callback topology result

Owner supplied the instrumented direct-Yamaha trace:

```text
UR22_ASIOStream_20261204_144449.zip
size=300069
SHA256=3ABB535ECBA096EC99FC7EA0DA38A17A64507AC11723B5CB76B377D1B8638882
```

Contained artifacts:

```text
callbacks.csv
size=1526262
SHA256=8607547949D0CC29736845B55D15227F2C9051341DAEE749CB68E7157570E332

summary.txt
size=3728
SHA256=2D7C5F4844B692A18BE0244C5DC6972C9D55DD1BE667B9431E08A5275B03F1DC

harness_hash.txt
size=210
SHA256=260684D854D5CB1A615F62E36015D3910C9E6763C6C77416750801FF82E41450
```

The built harness executable recorded by the trace:

```text
UR22_ASIOStreamTrace.exe
SHA256=6A6065E857D7D206F445A4AD3251A61855907DE722A5354D2CA714907AC04650
```

### Confirmed callback topology

For the 10-second direct Yamaha stream:

```text
callbacks=14940
process_now=1 for all 14940
one callback thread
max concurrent callbacks=1
overlapping callback entries=0
same-thread recursive entries=0
max same-thread callback depth=1
callbacks entered while ASIOOutputReady active=0
ASIOOutputReady callback-path calls=14940
ASIOOutputReady ASE_OK returns=14940
other outputReady returns=0
```

Therefore Yamaha does not synchronously re-enter the host callback through
`ASIOOutputReady()` in this direct lightweight 96 kHz / 64-sample run.

This closes the specific lightweight-path hypothesis that the driver's normal
`ASIOOutputReady()` call itself recursively invokes another callback before
the current callback returns.

It does **not** prove that callback overlap cannot occur if the host occupies the
callback thread substantially longer.

### Callback and outputReady duration

Measured callback duration:

```text
min=0.500 us
mean=1.729 us
p50=1.400 us
p95=2.900 us
p99=4.300 us
p99.9=5.900 us
max=9.100 us
```

Measured `ASIOOutputReady()` duration:

```text
min=0.300 us
mean=1.573 us
p50=1.300 us
p95=2.700 us
p99=3.000 us
p99.9=3.900 us
max=6.100 us
```

So the lightweight harness spends almost all of its callback time in or around
the outputReady call and returns quickly compared with the registered v0.12
proxy's historical approximately 100-103 us average callback duration.

### Callback cadence remains bursty

Excluding the startup transient, the 14937 steady-state intervals are:

```text
min=0.0034 ms
mean=0.6666675 ms
p50=0.9923 ms
p95=1.0007 ms
p99=1.003664 ms
p99.9=1.127413 ms
max=1.1327 ms
intervals <0.05 ms=4933
intervals 0.8-1.2 ms=9958
```

The same approximately 1 ms / very-short / approximately 1 ms cadence is
reproduced.

### Next bounded timing-pressure experiment

The remaining target-specific timing question is whether occupying the Yamaha
callback thread for approximately the duration already measured in the
registered v0.12 proxy changes callback topology or continuity.

A v1.3 source-only direct-harness patch is prepared with an optional
`--hold-us` argument. The scheduled run uses a QPC-bounded 100 us hold after
zero-filling the current output buffer and before `ASIOOutputReady()`.

This test is intentionally narrower than real proxy validation:

- it does not apply EQ;
- it does not load Voicemeeter;
- it does not change or register the proxy;
- it does not add an audio FIFO;
- it does not claim to reproduce the multi-hour stall;
- it tests Yamaha scheduler/reentrancy behavior under approximately the same
  callback-path occupancy as the registered proxy average.

Prepared patch identity:

```text
UR22_ASIO_Native_StreamTrace_v1.3_100us_patch.zip
size=14076
SHA256=E7EAD50C4D2B06E6B5797AC0428FF88600C51CD8E39F758816B71A4F1879EC0D

patched UR22_ASIOStreamTrace.cpp
SHA256=7DC56B8BA9418DC2B43DF8BA7CDA1054E942B58794AD8B4B20628674C6CCCB09
```


## v1.3 100 us timing-pressure result

Owner supplied the direct-Yamaha v1.3 trace:

```text
UR22_ASIOStream_20261204_161319.zip
size=304940
SHA256=EC85D8AE43D4FCD0CCD3E0ECA584310A5DFB298062D2E8D81B7849066C057248
```

Contained artifacts:

```text
callbacks.csv
size=1556142
SHA256=E19FF57D887DA5DF00399563966E0E0ED923E23EE6F1CB3CDF27683B7CE1ABBD

summary.txt
size=3782
SHA256=6F24C761079B13C4E75E86713F426C905D22E0EC571EACF4AF29956390917111

harness_hash.txt
size=210
SHA256=08857AA407DADD2A93FB61B9CC6B1A00AC5800844BD756780C04BF288A69FAB3
```

Built harness executable recorded by the trace:

```text
UR22_ASIOStreamTrace.exe
SHA256=E15C775F0198BBBAB803FC62F51DA6E823FA3D2EE9788D9CD08CA80C128BFF65
```

The run used:

```text
sampleRate=96000
ASIO buffer=64
internal buffer input/output=96/96
synthetic pre-outputReady hold=100 us
callbacks=14940
```

### Confirmed callback topology under ~100 us occupancy

Across all 14940 callbacks:

```text
process_now=1 for all callbacks
one callback thread
max concurrent callbacks=1
overlapping callback entries=0
same-thread recursive entries=0
max same-thread callback depth=1
callbacks entered while ASIOOutputReady active=0
ASIOOutputReady calls=14940
ASIOOutputReady ASE_OK returns=14940
other outputReady returns=0
sample-position delta mismatches=0
non-alternating buffer transitions=0
overload/resync/reset/latency/buffer-size/sample-rate notifications=0
```

Measured callback duration:

```text
min=100.400 us
mean=102.115 us
p50=102.400 us
p95=102.900 us
p99=104.900 us
p99.9=106.100 us
max=113.500 us
```

Measured ASIOOutputReady duration:

```text
min=0.400 us
mean=1.960 us
p50=2.300 us
p95=2.700 us
p99=3.000 us
p99.9=4.306 us
max=6.500 us
```

### Yamaha serializes the burst under callback occupancy

After excluding the single startup interval (~41.68 ms), the callback-start
interval mean remains 0.666637 ms, matching the required 64/96 kHz average.

The prior lightweight ~0.007-0.010 ms short intervals no longer occur because
the callback itself remains active for ~100 us. The short branch is instead
approximately 0.101-0.114 ms, followed by a complementary approximately
0.885-0.899 ms interval and then approximately 1.0 ms.

Representative cadence:

```text
~0.113 ms, ~0.887 ms, ~1.000 ms
```

The driver therefore waits for the current callback to return and compensates
the subsequent start timing; it does not overlap or recursively enter the host
callback merely because the callback occupies approximately the same duration
as the registered v0.12 proxy average.

This materially demotes ordinary ~100 us DSP/callback occupancy as the direct
cause of the long-run stall.

It does not prove that the real Voicemeeter/proxy completion lifecycle is safe,
because the direct harness does not reproduce Voicemeeter's host callback body,
its call timing to the proxy's `outputReady()`, or any long-run host state.

### Frontier

No further Yamaha-only synthetic timing-pressure test is currently justified.

The next evidence boundary is the actual:

```text
Yamaha callback
  -> InlineEQ forwarded host callback
    -> Voicemeeter host processing
      -> InlineEQ outputReady()
  -> InlineEQ in-place EQ
  -> Yamaha outputReady()
```

The next diagnostic should measure this real lifecycle with fixed preallocated
counters/timestamps only, preserving the zero-FIFO audio path and avoiding
per-callback logging, allocation, locks or waits.
