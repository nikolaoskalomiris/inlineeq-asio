# Phase 3 staged live editing / bypass integration v1

Status: **Phase 3 step 6 canonical GUI-integration contract**

This contract integrates the already validated Phase 2 live-preset and bypass
protocols into the standalone native control panel. It does not redefine their
wire formats or realtime semantics.

## Hard boundary

The validated realtime proxy remains authoritative.

The control panel must not add to the callback:

- allocation;
- locks or waits;
- filesystem or registry I/O;
- JSON parsing;
- coefficient calculation;
- logging;
- GUI/window work;
- control-protocol polling.

Live publication continues through the existing non-realtime worker and
immutable parameter-bank publisher.

## Staging semantics

Editor changes remain GUI-local until an explicit publish/apply action.

The GUI may serialize its current schema-v1 working model to an
application-owned staging JSON file and issue the existing live-preset v1
path-based load request.

A drag, mouse-wheel Q change, table edit, preamp edit, Save, Open or Reset must
not implicitly publish merely because the local model changed.

A failed publication leaves both:

- the local editor model intact; and
- the previously active runtime bank unchanged.

## Live-preset client boundary

The GUI must call a reusable C++ client for:

- live-preset status;
- path-based live-preset load;
- structured response message;
- published generation;
- published source FNV-1a64;
- published preamp;
- explicit unavailable/timeout/protocol/server/system error state.

The client must preserve the existing Local-session control objects, request
sequencing and timeout semantics from `docs/live-preset-control-v1.md`.

The command-line helper remains a validation surface and must use the same
client implementation rather than duplicate IPC logic.

## Runtime capability

The GUI must never assume an active stream accepts publication.

Before/after a publish attempt it may combine:

- runtime-status v1 availability and stream state;
- active sample rate/output pair/sample format;
- live-preset v1 server response;
- active generation/source identity/preamp.

The server remains the final capability authority. Unsupported routing,
Nyquist/filter-count/sample-format or other live-incompatible changes must be
reported as errors without mutating the active bank.

## Bypass

Requested/applied bypass remains the exact Phase 2 hard-bypass contract.

The GUI must distinguish:

- requested state;
- callback-applied state.

A control action changes requested state only. The UI must not claim the new
state is applied until callback-applied state converges.

No fade/crossfade or alternate DSP path is introduced.

## Step-6 implementation sequence

1. Extract the existing live-preset v1 client transport into a reusable
   non-realtime C++ library and refactor `InlineEqPresetControl.exe` to use it.
2. Extract the existing bypass mapping operations into a reusable non-realtime
   C++ client and refactor `YamahaInlineEQControl.exe` to use it.
3. Add application-owned staging JSON plus one explicit GUI publication action
   and structured capability/error state.
4. Add requested/applied bypass controls.
5. Validate live preamp-only publication first on the registered v0.12 runtime.
6. Validate one coefficient-changing publication with the existing Phase 2
   telemetry/state-reset contract.
7. Revalidate hard bypass and publication while bypassed.
8. Confirm callback deadline diagnostics remain within the established
   96 kHz / 64-sample Yamaha acceptance envelope.

Do not register an unvalidated successor proxy merely to test GUI client code;
the validated v0.12 registered runtime can serve the existing Phase 2 protocols.

## First-subtask acceptance

The reusable live-preset client extraction closes only after:

1. the full retained v0.28 build/semantic suite remains green;
2. `InlineEqPresetControl.exe` is linked through the new reusable client;
3. command-line status/load semantics and exit-code classes remain preserved;
4. source isolation confirms the proxy source is unchanged from validated v0.12;
5. the new client library is emitted and hashed as a build artifact;
6. a runtime status request through the refactored CLI succeeds against the
   already registered v0.12 stream before any GUI publication UI is added.
