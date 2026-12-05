# v0.39 release-universality live acceptance

Date: 2026-12-05

## Accepted runtime identity

~~~text
source build commit 87973f4b975cc03bb9bda67118e4128e04d6c94e
production/phase5-release-universal-v0.39/build-release-universal-x64/Release/InlineEqAsioProxyV039.dll
bytes 273920
SHA256 123C7D5AED33BC51C5A497AD3A108D28E0FF5D6FF236AD56947696E6AF0362F0
~~~

Immediate rollback runtime:

~~~text
production/phase5-headroom-claim-v0.38/build-headroom-claim-x64/Release/InlineEqAsioProxyV038.dll
bytes 261120
SHA256 89BBB5A7CDF5FADAA0B5C422EE8296AA3AA435FD72554D661EC66F71C238873D
~~~

## Candidate substitution

The exact v0.38 and v0.39 identities were verified before mutation. Canonical
64-bit ASIO/COM metadata remained unchanged and only InprocServer32 changed.

~~~text
V039_SWITCH_REGISTRY_MUTATION=INPROC_SERVER32_ONLY
V039_CANDIDATE_SUBSTITUTION=PASS
~~~

## Neutral startup

Before first v0.39 launch:

~~~text
%LOCALAPPDATA%\InlineEQ\CurrentPreset.json absent
~~~

The runtime log recorded:

~~~text
startup preset source=neutral
~~~

Yamaha Steinberg USB ASIO reference stream:

~~~text
sampleRate=96000
bufferSize=64
sampleType=18
filterMode=EQUALIZER_APO_RBJ_Q
filterCount=0
callbackCount=411987
callbackMaximumUs=369.4
callbackMaximumLoadPercent=55.41
deadlineUs=666.667
deadlineMisses=0
V039_STREAM_CONFIG=PASS
~~~

## Preview v2 and variable-count Apply

One neutral editor band was added:

~~~text
PK 1000 Hz 0 dB Q 1
~~~

Listen preview became active:

~~~text
previewActive=1
previewActiveGeneration=2
previewCommittedGeneration=1
previewSignature=A54393DDB555C15A
~~~

After Listen restore:

~~~text
previewActive=0
previewActiveGeneration=3
previewCommittedGeneration=1
previewSignature=0
~~~

Runtime restore evidence:

~~~text
listen preview restored committed bank=1 generation=3 committedGeneration=1 sourceFnv1a64=75A9B482D1213F4C
~~~

Apply publication:

~~~text
filters=1
sourceFnv1a64=5352B83091A14DAD
previousFnv1a64=75A9B482D1213F4C
generation=4
filterStateSignature=307DFF16823AE2F5
~~~

Persisted startup state:

~~~text
%LOCALAPPDATA%\InlineEQ\CurrentPreset.json
bytes 261
SHA256 C907E1EAD64C75E13B084B5A8B7B87030DBBF837E8C7EAFC00EF4ACDF2BF9C71
filters = [ PK 1000 Hz, 0 dB, Q 1 ]
~~~

The active stream correlated the live Apply exactly:

~~~text
V039_RUNTIME_ACTIVE_GENERATION=4
V039_RUNTIME_ACTIVE_SOURCE_FNV1A64=5352B83091A14DAD
V039_RUNTIME_FILTER_COUNT=1
V039_FILTER_COUNT_EVIDENCE=LIVE_APPLY_GENERATION_AND_SOURCE_IDENTITY
V039_RUNTIME_CALLBACK_COUNT=1356452
V039_RUNTIME_CALLBACK_MAXIMUM_US=406.3
V039_RUNTIME_CALLBACK_MAXIMUM_LOAD_PERCENT=60.95
V039_RUNTIME_DEADLINE_MISSES=0
V039_STREAM_CONFIG=PASS
~~~

## First normal shutdown

~~~text
V039_POST_STOP_CALLBACK_COUNT=1521303
V039_POST_STOP_MAXIMUM_LOAD_PERCENT=60.95
V039_POST_STOP_DEADLINE_MISSES=0
V039_STOP_RC=0
V039_STOP_BRIDGE_FAULT_CODE=0
V039_STOP_BRIDGE_FAULT_COUNT=0
V039_DISPOSE_BUFFERS_RC=0
V039_DISPOSE_BRIDGE_FAULT_CODE=0
V039_DISPOSE_BRIDGE_FAULT_COUNT=0
V039_CLEAN_STOP_DISPOSE=PASS
V039_LIVE_REGRESSION_SHUTDOWN=PASS
~~~

## Durable restart

After normal host restart the runtime log recorded:

~~~text
startup preset source=current path=%LOCALAPPDATA%\InlineEQ\CurrentPreset.json filters=1
~~~

The restarted stream remained:

~~~text
V039_RUNTIME_SAMPLE_RATE=96000
V039_RUNTIME_BUFFER_SIZE=64
V039_RUNTIME_SAMPLE_TYPE=18
V039_RUNTIME_FILTER_MODE=EQUALIZER_APO_RBJ_Q
V039_RUNTIME_ACTIVE_GENERATION=1
V039_RUNTIME_ACTIVE_SOURCE_FNV1A64=5352B83091A14DAD
V039_RUNTIME_FILTER_COUNT=1
V039_RUNTIME_CALLBACK_COUNT=161385
V039_RUNTIME_CALLBACK_MAXIMUM_US=590.2
V039_RUNTIME_CALLBACK_MAXIMUM_LOAD_PERCENT=88.53
V039_RUNTIME_DEADLINE_US=666.667
V039_RUNTIME_DEADLINE_MISSES=0
V039_STREAM_CONFIG=PASS
~~~

The captured validator labeled the filter-count evidence
LIVE_APPLY_SOURCE_IDENTITY because the append-only log still contained the
prior session's Apply record with the same source hash. The separate current
startup log line above establishes that this process loaded CurrentPreset. The
validator was subsequently corrected to prefer matching startup identity over
stale prior-session Apply records. No runtime binary changed.

The 590.2-us maximum remained below the 666.667-us period and no deadline miss
was observed. It is retained as a single-session maximum observation, not a
generalized CPU distribution.

## Manual acceptance on restarted stream

Owner confirmed:

~~~text
application/window/taskbar icon correct: PASS
persisted one-band preset visible: PASS
audio clean: PASS
EQ OFF/ON: PASS
Hardware Panel: PASS
Modeled DSP headroom visible: PASS
~~~

Listen and Apply were not repeated after restart because both had already passed
in the same bounded v0.39 regression.

## Final normal shutdown

~~~text
V039_POST_STOP_CALLBACK_COUNT=333322
V039_POST_STOP_MAXIMUM_LOAD_PERCENT=88.53
V039_POST_STOP_DEADLINE_MISSES=0
V039_STOP_RC=0
V039_STOP_BRIDGE_FAULT_CODE=0
V039_STOP_BRIDGE_FAULT_COUNT=0
V039_DISPOSE_BUFFERS_RC=0
V039_DISPOSE_BRIDGE_FAULT_CODE=0
V039_DISPOSE_BRIDGE_FAULT_COUNT=0
V039_CLEAN_STOP_DISPOSE=PASS
V039_LIVE_REGRESSION_SHUTDOWN=PASS
~~~

## Decision

The bounded v0.39 release-universality regression passed. v0.39 is promoted to
the canonical accepted development runtime. v0.38 is the immediate rollback
runtime. No broad Yamaha rate/buffer qualification matrix was repeated.
