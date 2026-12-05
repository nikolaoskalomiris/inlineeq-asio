# UR22mkII release-hardening contract v1

Status: **Active**

Date: 2026-12-05

## Purpose

This phase freezes the accepted v0.38 runtime as the canonical development
baseline while the Steinberg UR22mkII / Yamaha Steinberg USB ASIO path is
exercised as deeply as practical before packaging.

The product architecture remains generic. Yamaha-specific observations are
evidence for this backend, not capability limits or permission to add
Yamaha-only workarounds without a demonstrated defect.

## Canonical baseline

~~~text
source build commit a7dd14da8d53c428f0ed7011bafd83da5c59f4d5
production/phase5-headroom-claim-v0.38/build-headroom-claim-x64/Release/InlineEqAsioProxyV038.dll
bytes 261120
SHA256 89BBB5A7CDF5FADAA0B5C422EE8296AA3AA435FD72554D661EC66F71C238873D
~~~

Normal development use leaves this runtime registered. No Candidate action is
required.

Any runtime/DSP change must fork a distinct successor artifact and must not
rebuild the registered v0.38 output path in place.

## Existing robustness already closed

The baseline already has:

- completion-safe/fail-closed callback bridge semantics;
- backend-driven positive finite sample rates;
- backend-driven positive accepted buffer sizes;
- stale-sample-rate dry fail-safe;
- immutable prepared parameter banks;
- lock-free callback-side publication/read semantics;
- sample adapters for all inspected ASIO 2.3 PCM representations;
- deterministic DSD rejection;
- Equalizer-APO-compatible Q/RBJ filter mode;
- modeled steady-state DSP headroom analysis;
- requested/applied bypass;
- Listen preview/restore;
- live Apply;
- live backend hardware-panel access;
- callback timing/deadline telemetry;
- clean stop/dispose/bridge-fault telemetry.

On x86/x64 the realtime EQ region temporarily sets MXCSR FTZ+DAZ bits
(0x8040) and restores the incoming MXCSR afterward, preventing persistent IIR
subnormal states from creating avoidable denormal CPU penalties.

## UR22mkII qualification matrix

Use backend-reported/driver-accepted configurations. Do not invent a fixed
product whitelist.

For every Yamaha sample rate actually accepted by the driver, qualify at least:

1. the smallest buffer the driver accepts at that rate;
2. one normal/reference buffer where available;
3. the owner's primary monitoring configuration.

At each point capture:

~~~text
backendConfiguredName
sampleRate
bufferSize
sampleType
filterMode
callbackCount
callbackMaximumUs
callbackDeadlineUs
callbackMaximumLoadPercent
callbackDeadlineMisses
prepared-log match
clean audio
~~~

The historical six rates remain useful qualification references:

~~~text
44100
48000
88200
96000
176400
192000
~~~

They are not runtime whitelists.

## Lifecycle/control stress

At representative low-latency points:

- repeat create/start/stop/dispose cycles;
- exercise EQ OFF/ON repeatedly;
- exercise Listen preview/restore repeatedly;
- exercise Apply with coefficient-changing and coefficient-identical updates;
- open/close Hardware Panel repeatedly while playback remains active;
- verify backend ownership exclusion when appropriate;
- verify no callback-bridge fault accumulation;
- verify no unexpected parameter-generation/state-reset growth;
- verify clean restart after host shutdown.

Where the Yamaha panel/host combination permits sample-rate or buffer-size
changes while allocated, capture the exact ASIO reset/reconfiguration callback
behavior. Do not require live reconfiguration if the backend legitimately
requires host restart.

## Soak gate

Run one bounded soak at the owner's normal monitoring configuration and one at
the most timing-constrained configuration the driver actually accepts.

Acceptance:

- clean audio;
- no callback deadline misses;
- no bridge faults;
- no unexpected state-reset/bank-switch growth while controls are idle;
- stable control-panel and Hardware Panel behavior;
- clean stop/dispose.

Maximum callback load is diagnostic evidence, not a distribution. Any deadline
miss is investigated rather than normalized away.

## DSP/fidelity decision before packaging

The existing Equalizer-APO-compatible mode remains the canonical interpretation
of existing/imported presets.

An optional de-cramped design may be evaluated separately under
`docs/decramped-filter-design-evaluation-v1.md`.

It must never silently replace `EQUALIZER_APO_RBJ_Q`.

If no de-cramped runtime mode is accepted for the first release, v0.38 may
remain the final runtime candidate once this hardening contract closes.

If a de-cramped mode is implemented, it must use a distinct successor artifact
and repeat the bounded build/live regression before canonical promotion.

## Universality boundary

The application should remain generic by construction, but the release claims
must distinguish deterministic capability from hardware evidence.

Deterministically implemented:

- backend enumeration/selection;
- backend-driven rates and block lengths;
- generic PCM conversion;
- output-pair routing;
- callback-completion bridge;
- generic ASIO callback forwarding.

Real-driver evidence currently:

~~~text
Yamaha Steinberg USB ASIO / Steinberg UR22mkII
ASIOSTInt32LSB / sample type 18
~~~

Additional devices remain unvalidated until physically tested.

## Packaging handoff

After this contract and the de-cramped-filter decision close:

1. freeze the final runtime tree;
2. pin final proxy/control-panel/backend-launcher hashes and byte counts;
3. choose the installer authoring toolchain;
4. stage immutable release payload;
5. generate `InlineEqReleaseManifest.json`;
6. implement direct x64 ASIO/COM registration;
7. implement install/repair/upgrade/rollback/uninstall tests;
8. add final version resources, publisher string, license/notices and original
   application icon;
9. build the first installable application package.

Canonical installer contract:
`docs/installer-lifecycle-v1.md`.
