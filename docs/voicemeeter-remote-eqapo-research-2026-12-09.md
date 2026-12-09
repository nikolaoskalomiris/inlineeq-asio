# Voicemeeter Remote / Equalizer APO latency research — 2026-12-09

## Purpose

This document preserves the current Voicemeeter / Equalizer APO research that
matters to InlineEQ's low-latency architecture.

It has two goals:

1. explain why the tested Voicemeeter Remote output-insert path is unsuitable
   for InlineEQ's primary 64-sample A1 monitoring target; and
2. preserve useful Equalizer APO / Mixomo latency-engineering findings without
   redistributing third-party binaries or private implementation source.

This is a research/evidence document. It does **not** authorize a production
Windows APO implementation or a new Voicemeeter client.

GitHub Issue #17 remains the governing Windows Audio research issue.

---

## Evidence handling rule

Owner-supplied third-party binaries may be inspected for interoperability,
performance and architecture research.

**Keep in the repository:**

- exact artifact identity: filename, version when known, byte size and SHA256;
- inspection method;
- imported/exported API names when architecturally relevant;
- derived threading, synchronization, buffer-transport and scheduling behavior;
- bounded architectural conclusions;
- owner runtime observations and reproducible test conditions.

**Do not keep in the repository without redistribution rights:**

- third-party proprietary executables/DLLs;
- copied/decompiled source listings;
- disassembly dumps;
- private source;
- bulk extracted binary contents.

The policy is:

> preserve the evidence and architectural findings; do not republish the
> third-party implementation.

This is consistent with the repository's existing policy of keeping vendor
binaries out of source while retaining the engineering evidence needed for
continuity.

---

## Test environment / artifact identities

### Owner production/reference environment

**Confirmed owner environment:**

~~~text
Voicemeeter Potato x64 paid
version 3.1.2.2

Physical interface:
Yamaha Steinberg USB ASIO
UR22mkII

Accepted InlineEQ reference:
Voicemeeter -> InlineEQ ASIO -> Yamaha Steinberg USB ASIO
~~~

### Owner-supplied Voicemeeter Remote API files

The following files were supplied privately for static inspection only:

~~~text
VoicemeeterRemote.dll
bytes 160616
SHA256 5D85A8E00C714A707A65671936FB49611F4E7751A9065C618804ED5CA47872CB

VoicemeeterRemote64.dll
bytes 192872
SHA256 6C108F99C955EC963702DBA37739D70C31C9CE4D77758B312C0233A1F435F4FB
~~~

The binaries are **not** committed to this repository.

### Earlier Mixomo Voicemeeter client supplied for comparison

~~~text
VoicemeeterClient.exe
bytes 762880
SHA256 28D448123DD1E5CFD345F913C5C2772026B050F4420E6F3F24C72D495EA7A477
PE/COFF timestamp 2026-11-27T21:51:49Z
~~~

Public source reference:

- https://github.com/Mixomo/EqAPO64_with_VST3_support
- public branch observed during this research: `v3-exp`
- public head observed: `fdffcfb8aa4f08c70f4091a972f0ac0078b36e0f`

### Owner-supplied unreleased Mixomo v3.0.7 installer

Source context:

- https://github.com/Mixomo/EqAPO64_with_VST3_support/issues/13
- issue title: `Delay`
- on 2026-12-07 Mixomo stated that the reported delay behavior had already
  been reported and would be fixed in the next version;
- on 2026-12-08 Mixomo supplied a new build and stated that it should fix the
  issue or significantly improve latency and performance.

Supplied installer identity:

~~~text
EqualizerAPO-x64-1.4.2-with-VST3-support-V3.0.7.exe
bytes 214171757
SHA256 180FC1ACD09BF28BC5F5B7FBE41E2710A9FC8BFEE2B34829FA5FCA3D4FEFE1AA
~~~

The installer was inspected/extracted statically. It was **not executed** for
this research.

The relevant extracted payload identities were:

~~~text
VoicemeeterClient.exe
bytes 788992
SHA256 A2C3C595E0674DFC8C903F7A18D64CFEB5CC2D2CE87B946CDCCCE39963F67CE3
PE/COFF timestamp 2026-12-08T23:02:18Z

EqualizerAPO.dll
bytes 869376
SHA256 F87A6EA6A62736B838A4B8DA755E3EC8B55D6DF23340CD8BFD885390EA14969C

EqApoOutProcHost.exe
bytes 319488
SHA256 39B6DD320E198A828DB5A7279D0E8477C06C61C035C298BD6A67F028D7D73634
~~~

These extracted binaries are research inputs only and are not committed.

---

## Confirmed owner runtime evidence — Remote output insert

The repository already records the decisive runtime boundary in
`docs/continuity.md`.

**Confirmed on the tested Yamaha/Voicemeeter topology:**

~~~text
Yamaha + Potato without VoicemeeterClient.exe
  64 samples
  -> clean

Mixomo Equalizer APO Voicemeeter client active
  64 samples
  -> artifacts

same client
  128 samples
  -> intermittent artifacts

same client
  256 samples
  -> clean / usable

Equalizer APO filters disabled while client remains active
  -> artifacts remain

custom minimal VBVMR_AUDIOCALLBACK_OUT pass-through callback
  64 samples
  -> artifacts while callback runs
  -> clean immediately when callback stops
~~~

The owner has additionally confirmed over extended use that limiting Equalizer
APO to A1 and intended L/R processing does not remove the low-buffer artifact
behavior.

### Consequence

**Confirmed:** Equalizer APO's EQ/filter workload is not required to reproduce
the tested 64-sample instability.

The Remote output-insert boundary itself is sufficient on the tested topology.

Therefore the earlier proposed experiment:

~~~text
minimal VBVMR pass-through vs Equalizer APO client
~~~

is no longer pending. The pass-through side of that experiment has already
failed the 64-sample target.

---

## Voicemeeter Remote x64 static architecture

### Inspection method

The supplied `VoicemeeterRemote64.dll` was inspected without executing it
using:

- PE import/export inspection;
- string/object-name inspection;
- bounded static control-flow/disassembly inspection around the exported audio
  callback start/worker path.

No disassembly listing or proprietary implementation body is reproduced here.

### Confirmed — external callback uses mapped shared state

The x64 Remote DLL imports and uses Windows mapped-file APIs including:

~~~text
CreateFileMappingA
OpenFileMappingA
MapViewOfFile
~~~

The binary also contains Voicemeeter callback mapping/object identities for
input/output/general callback state.

**Confirmed architectural conclusion:** the external Remote callback is not a
direct in-process function call from the Voicemeeter engine into the client
DSP. The client side consumes callback state/buffers through a mapped
cross-process mechanism.

### Confirmed — AudioCallbackStart creates a dedicated client thread

Static control-flow inspection of the supplied x64 DLL shows that the
`VBVMR_AudioCallbackStart` path creates a dedicated callback-dispatch thread.

The worker:

- requests `THREAD_PRIORITY_TIME_CRITICAL`;
- requests 1 ms multimedia timer resolution with `timeBeginPeriod(1)`;
- constructs/calls the registered application callback from the mapped callback
  state.

This explains why the Equalizer APO callback runs on a time-critical thread in
`VoicemeeterClient.exe` even though Equalizer APO itself does not explicitly
raise that callback thread's priority.

### Confirmed — active dispatch polls with a 1 ms sleep

The supplied x64 Remote DLL's active callback-dispatch loop contains a 1 ms
`Sleep` polling interval. The inactive path uses a longer sleep interval.

This finding is architecture-significant because the callback deadline at common
ASIO settings is:

~~~text
48 kHz / 64 samples   = 1.333 ms
48 kHz / 128 samples  = 2.667 ms
48 kHz / 256 samples  = 5.333 ms

96 kHz / 64 samples   = 0.667 ms
96 kHz / 128 samples  = 1.333 ms
96 kHz / 256 samples  = 2.667 ms
~~~

A time-critical priority does not make a sleeping thread runnable. A nominal
1 ms polling sleep therefore consumes a material fraction of the available
deadline at 48/64 and exceeds one whole 96/64 period before scheduler/wakeup
jitter or DSP cost is considered.

### Evidence conclusion

**Strongly supported:** the Remote API's external shared-memory polling/wakeup
architecture is a major contributor to the low-buffer deadline sensitivity
seen by the owner.

This is stronger than the earlier generic hypothesis of "cross-process
scheduling risk" because an actual millisecond-scale polling mechanism has now
been established in the exact supplied x64 Remote DLL.

**Unknown:** the exact distribution of delay/jitter among:

- the 1 ms poll/wakeup;
- shared-memory handoff;
- process scheduling;
- buffer-copy/state-transfer work;
- Voicemeeter-side synchronization.

The current evidence does not justify claiming that the Remote API contains a
specific extra FIFO or an exact fixed number of delayed audio blocks.

---

## Equalizer APO / Mixomo callback workload

Public Mixomo/Equalizer APO source confirms that the Voicemeeter client:

- registers `VBVMR_AUDIOCALLBACK_OUT`;
- initializes one selected Voicemeeter output bus as an 8-input / 8-real /
  8-output FilterEngine;
- scans input/output for silence;
- processes/copies the eight-channel Voicemeeter bus representation.

The Mixomo double-precision FilterEngine's float callback path also converts
its float channel buffers to double for processing and converts output back to
float.

### L/R selection interpretation

**Confirmed:** putting `Channel: L R` before a stereo plug-in can reduce
plug-in instances/work.

**Confirmed:** it does not change the underlying Voicemeeter Remote bus into a
two-channel transport.

**Strongly supported:** this work can reduce remaining callback margin, but it
is not the primary explanation for the owner's base 64-sample failure because
the custom pass-through Remote callback reproduces the failure without the
Equalizer APO FilterEngine.

---

## Realtime synchronization issue in Equalizer APO FilterEngine

Public source inspection established that Equalizer APO's FilterEngine process
path can execute `ReleaseSemaphore` when a configuration transition completes.

VB-Audio's public Remote API callback contract says the callback is time
critical and warns against waiting/synchronization/system operations that can
create scheduling stalls.

### Interpretation

**Confirmed:** this is a realtime-contract mismatch during configuration
transition.

**Strongly supported:** it can contribute to live-edit/configuration-change
artifacts.

**Not sufficient by itself:** it does not explain persistent steady-state
64-sample artifacts with a static configuration, and it is not required by the
minimal pass-through reproduction.

---

## Mixomo public latency work before v3.0.7

Public Mixomo source/README already documents several latency changes before the
unreleased v3.0.7 build.

Commit:

~~~text
ca23cc8cadf9701c7305da150ed757ae97114021
~~~

documents/implements, among other items:

- optional VST "Zero latency (hybrid)" behavior;
- a small-buffer deadline budget bounded by a fraction of the current block;
- buffered VST operation grouped to at least about 10 ms for small blocks;
- fallback after repeated missed deadlines;
- release of inherited graph-transition latency so a prior buffered plug-in
  does not permanently leave a later zero-latency/preamp graph delayed;
- explicit 64/128-frame smoke coverage;
- Voicemeeter-specific small-buffer testing;
- guidance to use `Channel: L R` to avoid four stereo VST instances across an
  eight-channel Voicemeeter bus.

This public work confirms that Mixomo had already identified multiple
latency-state and deadline-management problems before issue #13.

---

## Unreleased Mixomo v3.0.7 — new VST chain transport

The supplied v3.0.7 payload is materially different from the earlier supplied
Mixomo `VoicemeeterClient.exe`.

### Confirmed binary delta

Earlier client:

~~~text
bytes 762880
SHA256 28D448123DD1E5CFD345F913C5C2772026B050F4420E6F3F24C72D495EA7A477
~~~

v3.0.7 client:

~~~text
bytes 788992
SHA256 A2C3C595E0674DFC8C903F7A18D64CFEB5CC2D2CE87B946CDCCCE39963F67CE3
~~~

The v3.0.7 client newly imports synchronization/configuration primitives that
are not imported by the earlier supplied client, including:

~~~text
AcquireSRWLockExclusive
ReleaseSRWLockExclusive
SleepConditionVariableSRW
WakeAllConditionVariable
GetEnvironmentVariableW
wcstoul
~~~

### Confirmed binary-visible chain feature

The v3.0.7 `VoicemeeterClient.exe` and `EqualizerAPO.dll` contain a new
feature identity:

~~~text
EQAPO_VST_CHAIN
~~~

and diagnostic text establishing that:

- consecutive VST modules can share one transport;
- the transport has one frame/block quantum;
- if one VST worker fails/leaves the chain, modules around it can be linked
  directly rather than leaving the whole sequence unusable.

The corresponding chain identifiers were not found in the earlier supplied
client.

During this research, the exact v3.0.7 chain implementation was also not found
on Mixomo's public `main`, `exp`, `v3-exp` or `v3-rewrite` source
branches. Treat the exact implementation as **binary-derived unreleased
evidence**, not as public-source evidence.

### Interpretation

**Strongly supported:** at least one v3.0.7 latency/performance change addresses
the architecture where consecutive out-of-process VST modules previously had
independent audio transports.

Sharing one transport across a consecutive VST chain can prevent transport
latency from accumulating once per plug-in.

This aligns directly with Mixomo issue #13, where the reporter observed delay
growing after adding filters/plugins and Mixomo supplied this build specifically
as a latency/performance improvement.

**Unknown until runtime comparison:** the exact numerical latency reduction for
one, two, four or more plug-ins in the owner's Potato/Yamaha environment.

---

## Keep the latency classes separate

The current evidence identifies at least four distinct latency/artifact classes.

### Class A — Voicemeeter Remote external callback boundary

Exists with no Equalizer APO filters or VSTs.

Evidence:

- minimal pass-through Remote callback reproduces the 64-sample artifact;
- supplied Remote x64 DLL uses mapped shared state plus a dedicated
  time-critical polling thread with a 1 ms active sleep.

**Status:** closed as unsuitable for the tested primary 64-sample A1 target.

### Class B — Equalizer APO FilterEngine callback overhead/control behavior

Adds:

- eight-channel bus scanning/copy/conversion;
- general filter graph processing;
- configuration-transition work;
- a realtime semaphore release during graph transition.

**Status:** secondary contributor / separate transition artifact risk.

### Class C — out-of-process VST transport

Mixomo intentionally supports buffered out-of-process VST execution.

Older architecture can add transport buffering per VST/module. v3.0.7 appears
to aggregate consecutive VSTs into a shared chain transport.

**Status:** independent latency class; v3.0.7 is a useful comparator.

### Class D — plug-in intrinsic latency

A VST can report/require its own algorithmic latency independently of host
transport.

**Status:** plug-in-specific and outside InlineEQ's native biquad EQ contract.

---

## InlineEQ architecture consequences

### Existing ASIO path

The accepted low-latency Voicemeeter topology remains:

~~~text
Voicemeeter
  -> InlineEQ ASIO
  -> Yamaha / selected real ASIO backend
  -> hardware
~~~

The owner has already demonstrated this class of path clean at 64 samples.

**Do not replace it with a Voicemeeter Remote output-insert client.**

### Windows Audio path

For ordinary Windows endpoints, continue researching:

~~~text
Windows shared-mode app
  -> Windows audio engine
  -> InlineEQ APO
  -> preserved vendor effect chain
  -> endpoint
~~~

The goal remains no application-level capture/replay bridge, no InlineEQ audio
worker transport and no deliberate extra block.

### If external plug-in hosting is ever considered

External VST hosting is not part of the current InlineEQ EQ scope.

However, Mixomo v3.0.7 provides an important future design lesson:

> do not create an independent buffered audio transport per consecutive plug-in
> if one explicit chain transport can represent the sequence.

Any future plugin-hosting design would need its own latency contract and would
not be allowed to weaken the native InlineEQ biquad path.

### Realtime rule

The Remote API evidence reinforces the existing InlineEQ invariant:

- no polling sleeps in the primary realtime transport;
- no callback waits;
- no general OS synchronization in the realtime DSP callback;
- no extra process handoff for native EQ when the host/native audio path can
  execute the DSP directly.

---

## Recommended comparison using Potato 3.1.2.2

The unreleased v3.0.7 build is useful as a controlled comparator, not as the
InlineEQ architecture target.

Keep constant:

- Voicemeeter Potato x64 3.1.2.2;
- same installed `VoicemeeterRemote64.dll`;
- same Yamaha driver;
- same sample rate;
- same A1 selection;
- same L/R routing;
- same Windows/power/background-load conditions as practical.

### Matrix A — base Remote/client behavior

Compare earlier Mixomo client vs v3.0.7:

~~~text
64 / 128 / 256 samples

1. no VST; native/preamp/parametric EQ only
2. filters disabled but client callback still active
~~~

Purpose: determine whether v3.0.7 changes EqAPO-side callback cost enough to
move the artifact threshold even though the underlying Remote DLL is unchanged.

### Matrix B — VST transport behavior

At a buffer size where the Remote callback itself is stable enough to compare
VST behavior, test:

~~~text
0 VST
1 VST
2 consecutive VSTs
4 consecutive VSTs
~~~

Use `Channel: L R` before stereo VSTs so the test measures VST-chain transport
rather than four independent stereo instances across the eight-channel bus.

Record separately:

- buffered mode;
- zero-latency/hybrid mode;
- plug-in reported latency;
- audible/round-trip latency where measurable;
- clicks/pops;
- fallback/missed-deadline diagnostics.

The purpose is to validate the v3.0.7 shared-chain hypothesis, not to decide
InlineEQ's core DSP architecture.

---

## Current research conclusion

**Confirmed:**

- the tested Remote output-insert boundary is sufficient to break the
  64-sample target even with a minimal pass-through callback;
- the supplied Remote x64 DLL implements the external callback through mapped
  state plus a dedicated time-critical client thread with 1 ms active polling;
- v3.0.7 contains a new consecutive-VST shared-transport feature not present in
  the earlier supplied client;
- Mixomo supplied v3.0.7 in response to a public delay/performance report.

**Strongly supported:**

- the Remote API polling/process boundary is a major reason the owner's
  64-sample topology is unstable;
- v3.0.7 attacks a *different* latency class: accumulation/coordination of
  out-of-process VST transport;
- the correct InlineEQ low-latency path is still direct ASIO processing for
  Voicemeeter->ASIO and native AudioDG APO processing for ordinary Windows
  endpoints.

**Hypothesis:**

- v3.0.7 should reduce cumulative latency as consecutive VST count increases
  relative to the earlier Mixomo build.

**Unknown:**

- exact v3.0.7 numerical improvement in the owner's Potato/Yamaha environment;
- whether a future VB-Audio Remote API version replaces the millisecond polling
  behavior;
- exact contribution of each Remote-side synchronization/copy stage to
  callback jitter.

These unknowns can be resolved by bounded measurements without changing the
accepted InlineEQ ASIO runtime.
