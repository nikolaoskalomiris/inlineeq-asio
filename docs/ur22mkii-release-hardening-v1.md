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

## No repeated qualification requirement

The UR22mkII/Yamaha path has already been exercised extensively across the
development sequence. Do not require another broad sample-rate/buffer matrix or
soak merely because packaging is approaching.

A new live regression is required only when a successor changes runtime/DSP/
callback/lifecycle behavior relevant to the tested contract.

Documentation-only changes, installer work and offline coefficient probes do
not trigger another ASIO qualification run.

## Targeted performance work

The accepted v0.38 run observed a 536-us maximum forwarded-callback interval
at 96 kHz / 64 samples against a 666.667-us deadline, with zero misses through
567762 callbacks.

The current telemetry measures the complete forwarded host callback interval,
not the biquad loop alone. The v0.37 and v0.38 callback source is identical
after version/log identity normalization.

Canonical analysis:
`docs/callback-performance-attribution-v1.md`.

Do not optimize the EQ loop based only on this maximum. If performance work is
pursued, first attribute the time using external ETW/WPR/WPA profiling or a
separate successor with bounded phase telemetry.

## Remaining UR22mkII work

Only evidence-driven work remains:

- investigate a reproducible deadline/miss/performance issue if one appears;
- inspect reset/reconfiguration behavior only when a real owner workflow
  exposes a problem;
- preserve clean hardware-panel/live-control behavior;
- preserve fail-closed callback semantics;
- avoid Yamaha-specific workarounds unless a concrete Yamaha defect requires
  one.

The accepted v0.38 runtime remains canonical while this work is diagnostic.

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
