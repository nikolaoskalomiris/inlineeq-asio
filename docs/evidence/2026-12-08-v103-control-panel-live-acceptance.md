# v1.0.3 Control Panel candidate acceptance

Date: 2026-12-08

Status: **PASS — owner deterministic build and local live Control Panel acceptance**

## Candidate identity

```text
branch dev/v1.0.3-control-panel
source HEAD 62ce6f39eae6df8ea44b72a004ae69efae9ae308
base v1.0.2 / 55a8d244dd75e8775c670c5476514672949e3d11
candidate binary identity intentionally retained 1.0.2 / V102
```

The candidate deliberately retained the published v1.0.2 binary/version identity
until the bounded UI behavior was accepted. Release identity promotion is a
separate post-acceptance step.

## Deterministic owner build

The owner built the exact candidate head on Windows with the local Steinberg
ASIO SDK. The build transcript records:

```text
POWERSHELL_SCRIPT_PARSER_GATE=PASS
V102_BUILD_BACKEND_IDLE=PASS
V102_BUILD_CANONICAL_PATH_ISOLATION=PASS
V102_BINARY_VERSION_GATE=PASS
DOUBLE_CLICK_GAIN_RESET_TESTS=PASS
CONTROL_PANEL_SECTION_HEADER_BALANCE_SOURCE=PASS
CONTROL_PANEL_GRAPH_DOUBLE_CLICK_GAIN_RESET_SOURCE=PASS
Build succeeded.
```

All inherited deterministic runtime, PCM-fidelity, filter-fidelity, callback,
sample-rate, buffer-size, preset, bypass, preview and installer-independent
runtime gates in that build also remained PASS.

## Owner live acceptance

Current-session owner evidence states that the v1.0.3 candidate was tested
locally and approved in live use.

The accepted bounded scope is the Issue #13 matrix:

- ASIO Device and EQ Preset section-label surfaces are visually balanced;
- double-clicking an existing graph handle resets only that band's gain to
  exactly 0.0 dB;
- frequency, Q and filter type remain unchanged by the reset;
- an already-zero gain remains a semantic no-op for preview/DSP publication;
- graph drag remains correct;
- mouse-wheel Q remains correct;
- Listen and Apply remain correct;
- live audio remains clean.

No new sample-rate, buffer-size, callback-timing or device-compatibility claim is
made from this acceptance because those exact measurements were not supplied for
this UI-only candidate.

## Result

The bounded v1.0.3 Control Panel candidate is accepted. The next release steps
are:

1. merge the accepted feature PR to `main`;
2. promote public/runtime/installer identity coherently to v1.0.3 on a bounded
   release-promotion branch;
3. merge that promotion to `main`;
4. run the final root `build.ps1` from the exact merge commit with all ASIO
   hosts closed;
5. freeze final runtime/manifest/setup identities;
6. tag and publish `v1.0.3` against that exact merge commit and attach the
   exact setup built from it.
