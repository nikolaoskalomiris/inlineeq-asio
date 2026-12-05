# Phase 4 installed-runtime first-launch acceptance

Date: 2026-12-05

## Deterministic fresh-user startup evidence

Before starting the ASIO host:

~~~text
RUNTIME_LOG_PRESENT_BEFORE_HOST=False
CURRENT_PRESET_BEFORE_HOST=False
~~~

After configuring Yamaha Steinberg USB ASIO in the installed InlineEQ control
panel, the canonical installed proxy started from the factory neutral preset.

Runtime log:

~~~text
startup preset source=neutral

backend opened
key=Yamaha Steinberg USB ASIO
configuredName=Yamaha Steinberg USB ASIO
description=Yamaha Steinberg USB ASIO
name=Yamaha Steinberg USB ASIO
sr=96000.000000
min=64
max=64
pref=64
gran=0
in=2
out=2

EQ prepared
preset=InlineEQ Neutral
sampleRate=96000.000000
bufferSize=64
preampDb=0.000000
filters=0
outputChannels=0,1
outputEntries=2,3
sampleType=18
sampleTypeName=ASIOSTInt32LSB
sampleBytes=4
filterMode=EQUALIZER_APO_RBJ_Q
sourceFnv1a64=75A9B482D1213F4C
generation=1

start rc=0
bridgeFaultCode=0
bridgeFaultCount=0
~~~

Deterministic validator:

~~~text
V039_RUNTIME_SAMPLE_RATE=96000
V039_RUNTIME_BUFFER_SIZE=64
V039_RUNTIME_SAMPLE_TYPE=18
V039_RUNTIME_FILTER_MODE=EQUALIZER_APO_RBJ_Q
V039_RUNTIME_ACTIVE_GENERATION=1
V039_RUNTIME_ACTIVE_SOURCE_FNV1A64=75A9B482D1213F4C
V039_RUNTIME_FILTER_COUNT=0
V039_FILTER_COUNT_EVIDENCE=STARTUP_SOURCE_IDENTITY
V039_RUNTIME_CALLBACK_COUNT=73347
V039_RUNTIME_CALLBACK_MAXIMUM_US=312.6
V039_RUNTIME_CALLBACK_MAXIMUM_LOAD_PERCENT=46.89
V039_RUNTIME_DEADLINE_US=666.667
V039_RUNTIME_DEADLINE_MISSES=0
V039_PREPARED_LOG_MATCH=PASS
V039_STREAM_CONFIG=PASS
CURRENT_PRESET_AFTER_STREAM=False
~~~

This directly proves the installed Program Files proxy, pristine backend
configuration, neutral fallback and 96 kHz / 64-sample Yamaha path.

## Owner-observed broad manual sweep

After the deterministic neutral gate, the owner continued live testing beyond
the bounded scripted case.

Owner reports successful exercise of:

- every sample rate exposed/tested in the Yamaha/InlineEQ path;
- several buffer-size changes;
- preset dropdown operation;
- Listen;
- Apply;
- live editor dragging;
- EQ bypass;
- Hardware Panel launch from the InlineEQ button on each relevant test;
- normal audio playback throughout.

No failure was reported.

Final owner-reported operating state at the end of this sweep:

~~~text
sample rate 96000 Hz
buffer size 64 samples
preset Oratory1990 JSON selected from the InlineEQ dropdown
~~~

This section is **owner-observed manual acceptance**. It does not invent an
enumerated rate/buffer matrix or per-rate telemetry that was not captured in
the transcript.

## Decision

The installed v0.39 runtime first-launch / broad manual exercise gate is
accepted for the current Yamaha/Voicemeeter topology.

The remaining release-critical frontier is installer lifecycle behavior:
repair, active installed-release rejection, uninstall/reinstall, normal user
state preservation, recognized-manual migration while idle, and deterministic
rollback injection.
