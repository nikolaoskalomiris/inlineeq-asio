# Lexicon Alpha live hardware-panel crash evidence - 2026-12-06

Status: preserved failure evidence  
Scope: Voicemeeter Potato x64 -> InlineEQ ASIO -> Alpha ASIO, with the
Lexicon Alpha vendor control panel opened through InlineEQ while the backend
stream was live.

## Owner-observed sequence

The owner reported two failures in the same session.

First failure:

1. Voicemeeter Potato x64 was using A1 = InlineEQ ASIO.
2. InlineEQ backend was Alpha ASIO.
3. Windows audio was routed to Voicemeeter Input for audible EQ testing.
4. InlineEQ Hardware Panel opened the Alpha vendor panel.
5. Opening the panel interrupted audio momentarily.
6. Moving Alpha Audio Buffering from 36.1 ms to 5.6 ms caused the displayed
   latency text to become malformed, approximately "$.5 ms".
7. Voicemeeter and the Alpha panel crashed.

Second failure:

1. Voicemeeter was restarted and again used InlineEQ ASIO -> Alpha ASIO.
2. The Alpha Hardware Panel opened at 36.1 ms.
3. No slider change was made.
4. The owner pressed Cancel.
5. Voicemeeter crashed again and the vendor panel closed.

The second failure is important because it shows the crash is not limited to
selecting the minimum 5.6 ms latency value.

## Windows Application Error

Two event ID 1000 Application Error records were captured.

~~~text
Time:                 2026-12-06 09:50:20 local
Faulting application: voicemeeter8x64.exe
Application version:  3.1.2.2
Faulting module:      unknown
Module version:       0.0.0.0
Exception code:       0xc0000005
Fault offset:         0x0000000000000000
Process ID:            0x2BA8
Report ID:             e7afd115-c8e1-4121-a361-ec826a6f3079
~~~

~~~text
Time:                 2026-12-06 09:57:36 local
Faulting application: voicemeeter8x64.exe
Application version:  3.1.2.2
Faulting module:      unknown
Module version:       0.0.0.0
Exception code:       0xc0000005
Fault offset:         0x0000000000000000
Process ID:            0x184
Report ID:             b4dd2641-8008-4364-9653-5394eed5501d
~~~

**Confirmed:** Windows identifies Voicemeeter as the faulting application.

**Unknown:** Windows does not identify a faulting module. The event therefore
does not establish whether the faulting instruction belongs to Voicemeeter,
AlphaAsio.dll, InlineEQ, or another loaded component.

## InlineEQ log - live panel boundary

Before the panel request, the Alpha backend was running at 44.1 kHz / 512
samples:

~~~text
backend opened ... name=Alpha ASIO ... sr=44100.000000
createBuffers ... bufferSize=512
createBuffers ... rc=0 ... inLatency=1591 outLatency=1591
start rc=0
~~~

The live panel request then begins while the stream is active:

~~~text
[4338093][tid=8904] backend panel live request begin sequence=1 tid=8904 streamActive=1
~~~

The next lifecycle evidence is:

~~~text
[4345000][tid=8904] callback telemetry ...
[4345000][tid=8904] stop rc=0 ...
[4345000][tid=8904] disposeBuffers rc=0 ...
[4345046][tid=8904] destructor this=...
~~~

There is no matching:

~~~text
backend panel live request end sequence=1 ...
~~~

before teardown.

**Confirmed:** the proxy entered backend_->controlPanel() with streamActive=1
and the proxy/backend lifecycle was torn down before the expected request-end
log record appeared.

**Strongly supported:** the relevant failure boundary is live
controlPanel()/host reconfiguration or teardown, not steady-state DSP.

## Steady-state Alpha stream evidence

The same owner log contains successful 48 kHz operation.

### 48 kHz / 64 samples - first captured interval

~~~text
EQ prepared ... sampleRate=48000.000000 bufferSize=64
createBuffers ... rc=0 ... inLatency=1596 outLatency=1596
start rc=0

callback telemetry:
count=90731
avgUs=105.985
maxUs=1036.200
deadlineUs=1333.333
misses=0
maxLoadPct=77.72
~~~

### 48 kHz / 64 samples - later captured interval

~~~text
EQ prepared ... sampleRate=48000.000000 bufferSize=64
createBuffers ... rc=0 ... inLatency=1596 outLatency=1596
start rc=0

callback telemetry:
count=140013
avgUs=103.608
maxUs=363.600
deadlineUs=1333.333
misses=0
maxLoadPct=27.27
~~~

**Confirmed:** Alpha ASIO is capable of steady-state 48 kHz / 64-sample
operation through InlineEQ in this session with zero recorded callback deadline
misses in both captured intervals.

Several later host-driven teardowns record:

~~~text
stop rc=-997
disposeBuffers rc=0
~~~

Preserve -997 numerically until its meaning is verified against the exact ASIO
SDK enum used for the build.

## Relevant InlineEQ source behavior

The production live backend panel path is implemented in:

- ../../production/phase5-release-universal-v0.39/src/BackendPanelClient.cpp
- ../../production/phase5-release-universal-v0.39/src/BackendPanelControl.h
- ../../production/phase5-release-universal-v0.39/src/YamahaA1InlineEQProxy.cpp

The live proxy handler invokes backend_->controlPanel() directly. It does not
first stop/dispose the active backend stream.

Backend asioMessage callbacks are forwarded to the ASIO host when host
callbacks are available.

## Current classification

### Confirmed

- Two Voicemeeter access-violation crashes occurred while using the live Alpha
  Hardware Panel through InlineEQ.
- One crash followed a latency-slider change.
- One crash occurred on Cancel without a slider change.
- Windows reported exception 0xc0000005 and an unknown faulting module.
- The live panel call began with streamActive=1.
- The log has no matching live panel request-end record before teardown.
- 48 kHz / 64 steady-state streaming itself produced zero callback deadline
  misses in the captured intervals.

### Strongly supported

The crash concerns live control-panel lifecycle/reconfiguration rather than the
Alpha audio path's basic ability to stream.

### Hypothesis

AlphaAsio.dll may emit an ASIO reset/buffer/configuration notification during
panel change or close. InlineEQ forwards that notification to Voicemeeter.
Voicemeeter may tear down or recreate the proxy/backend while Alpha
controlPanel() remains on the call stack, allowing stale/null state to be used.

### Unknown

- Whether Voicemeeter -> Alpha ASIO direct, with InlineEQ removed, reproduces
  the same panel crash.
- Which component executes the faulting instruction.
- Which exact ASIO notification(s), if any, Alpha emits.
- Whether stopping the stream before invoking Alpha controlPanel() makes the
  operation safe.
- Whether this crash shares a root cause with the older backend-independent
  intermittent Voicemeeter/InlineEQ stream-loss issue.

## Next discriminator

After reboot, do not immediately repeat the known crashing graph.

The cleanest next A/B test is:

1. Voicemeeter -> Alpha ASIO directly, without InlineEQ.
2. Establish normal audio.
3. Open Alpha's vendor panel through Voicemeeter's normal ASIO control path.
4. First close with Cancel without a setting change.
5. Only if stable, test a latency change.

If that direct-host path also crashes, keep the fault scoped to
Voicemeeter/Alpha until stronger evidence exists.

If it is stable, instrument InlineEQ's forwarded ASIO messages and live backend
lifecycle around controlPanel() before another proxied test.

## Direct-host discriminator completed

After reboot, the owner removed InlineEQ from the minimum reproducer:

~~~text
Voicemeeter Potato x64
  -> A1 = Alpha ASIO directly
  -> 48 kHz / 64 samples
  -> open Alpha ASIO control panel through Voicemeeter
  -> press Cancel
~~~

Result: Voicemeeter crashed again.

**Confirmed:** InlineEQ is not required for the Alpha vendor-panel crash.

**Strongly supported:** the relevant compatibility boundary is now
Voicemeeter <-> legacy AlphaAsio.dll control-panel lifecycle. The owner also
reports that the newer Yamaha Steinberg USB ASIO / UR22mkII vendor panel opens
normally in Voicemeeter on the same system, which makes the Alpha driver's old
control-panel implementation the stronger component-specific suspect.

**Unknown:** this still does not prove Voicemeeter is completely uninvolved;
a second independent ASIO host has not yet been used to determine whether the
Alpha panel crashes outside Voicemeeter.


## Cubase 14 control condition

The owner then tested the same Alpha ASIO driver directly in Cubase 14.

~~~text
Cubase 14
  -> Alpha ASIO directly
  -> open Lexicon Alpha control panel
  -> move Audio Buffering slider
  -> observe input/output latency
  -> OK / Cancel
~~~

Result:

- panel opened normally;
- slider changes applied normally;
- Cubase input/output latency changed with the slider;
- Cubase latency timing matched the Lexicon panel millisecond steps;
- OK was stable;
- Cancel was stable;
- no crash occurred.

**Confirmed:** AlphaAsio.dll controlPanel() is functional in another active ASIO
host.

**Confirmed:** InlineEQ is not required for the Voicemeeter crash.

**Strongly supported:** the failure is a Voicemeeter <-> AlphaAsio.dll
compatibility/lifecycle problem rather than a general Alpha control-panel
failure.

**Unknown:** without a call stack or lifecycle trace, sole fault cannot be
assigned to Voicemeeter or AlphaAsio.dll.
