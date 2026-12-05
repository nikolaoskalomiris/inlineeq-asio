# Callback performance attribution v1

Status: **source audit complete; no v0.38 performance defect established**

Date: 2026-12-05

## Observation

Accepted v0.38 Yamaha 96 kHz / 64-sample evidence recorded:

~~~text
callbackCount=369608
callbackMaximumUs=536
callbackDeadlineUs=666.667
callbackMaximumLoadPercent=80.4
callbackDeadlineMisses=0
~~~

After normal shutdown:

~~~text
callbackCount=567762
callbackDeadlineMisses=0
stop rc=0
disposeBuffers rc=0
bridgeFaultCode=0
bridgeFaultCount=0
~~~

Earlier accepted runs observed lower maxima, including v0.37 at 318.6 us /
47.79%. A maximum alone is not a CPU distribution.

## What the timer actually measures

The current callback timer starts before InlineEQ calls the host's forwarded
`bufferSwitch` / `bufferSwitchTimeInfo` callback and ends only after the
host callback returns and InlineEQ finishes callback-completion/commit work.

Therefore:

~~~text
callbackMaximumUs
    = host callback wall time
    + InlineEQ bridge/inspection/commit wall time
    + any scheduler/preemption delay occurring inside that interval
~~~

It is not a measurement of EQ biquad CPU time.

The clock source is `QueryPerformanceCounter`, so a thread deschedule or DPC/
ISR interruption occurring between start/end timestamps is included in the
elapsed maximum.

## v0.37 -> v0.38 source equivalence

A direct source comparison of:

~~~text
production/phase5-filter-fidelity-v0.37/src/YamahaA1InlineEQProxy.cpp
production/phase5-headroom-claim-v0.38/src/YamahaA1InlineEQProxy.cpp
~~~

after normalizing version/log identity produced:

~~~text
lineCount=4953 / 4953
normalizedCallbackSourceDiffCount=0
~~~

The v0.38 headroom-claim successor did not alter the callback implementation.

Consequently, the higher single-run maximum cannot be attributed to the v0.38
headroom terminology/claim changes.

## Existing DSP protections

The realtime EQ path already protects against denormal/subnormal CPU penalties
on x86/x64:

~~~text
oldMxcsr = _mm_getcsr()
_mm_setcsr(oldMxcsr | 0x8040)   # FTZ + DAZ
... realtime EQ ...
_mm_setcsr(oldMxcsr)
~~~

The caller's floating-point environment is restored after processing.

## Interpretation

**Confirmed:** no deadline miss was observed in the accepted v0.38 session.

**Strongly supported:** the 536-us maximum is a whole forwarded-callback
wall-time observation, not an EQ-only performance measurement.

**Hypothesis:** an isolated higher maximum can come from host work, Windows
scheduler preemption, DPC/ISR activity, cache effects, or another transient
inside the timed interval. Existing evidence does not distinguish these.

## Diagnostic path if performance work is pursued

Do not change the accepted v0.38 runtime merely to chase a single maximum.

Preferred first diagnostic is external Windows ETW/WPR/WPA profiling during
normal use, because it can attribute scheduling, CPU sampling, DPC/ISR and
thread execution without changing callback semantics.

If source instrumentation is later justified, use a distinct successor and
split elapsed time into preallocated atomic-only phase telemetry:

1. total forwarded callback wall time;
2. host callback wall time;
3. post-host completion/commit wall time;
4. selected-output DSP/format-conversion commit wall time.

Do not log, allocate, lock or wait from the callback. Any added timestamp calls
must first be measured for observer overhead.

## Acceptance consequence

No repeated qualification run is required solely because v0.38 once observed
536 us. Performance optimization should be evidence-driven and must target the
attributed phase rather than blindly rewriting the EQ loop.
