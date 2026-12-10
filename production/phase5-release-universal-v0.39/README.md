# InlineEQ ASIO production build tree

Status: **this is the active production tree. It builds the published v1.0.3
release.**

## Why the directory is named `phase5-release-universal-v0.39`

The tree was created for the v0.39 release-universality milestone and was then
promoted in place to the v1.0.x release identity instead of being copied into a
new directory. The directory name is therefore a historical lineage marker, not
the shipped product version.

The shipped identities are:

~~~text
product/runtime version   1.0.3
proxy build artifact      InlineEqAsioProxyV103.dll
shipping proxy name       InlineEqAsioProxy.dll
Windows file/product ver  1.0.3.0
runtime behavior baseline v1.0.2
~~~

v1.0.3 was a Control Panel-only change. The accepted realtime behavior baseline
remains v1.0.2.

Published release identity:

~~~text
release source/tag commit 5b541d1792faf6603d8086a273a87a69852ccf67
installer                 InlineEQ-ASIO-Setup-1.0.3-x64.exe
installer bytes           525772
installer SHA256          78517AB704F7AE897EAD87BC1471760B8FEB90462CC95C9B6AA5D8254334B584
signed                    NO
~~~

Later documentation or comment maintenance on `main` does not redefine that tag,
source commit or installer identity.

Canonical contracts:

~~~text
../../docs/v0.39-release-universality-v1.md
../../docs/v1.0.2-performance-roadmap.md
../../AGENTS.md
~~~

## Building

~~~powershell
# From the repository root, with every ASIO host closed:
.\build.ps1
~~~

The root build verifies prerequisites, requires a clean Git working tree,
requires the backend-ownership mutex to be free, builds this tree, runs the
deterministic gates, stages the release payload, bootstraps pinned NSIS 3.13 and
builds the x64 installer.

The build is non-destructive: it does not register or install the generated
binaries.

## Output isolation

~~~text
build directory: build-release-universal-x64
proxy output:    InlineEqAsioProxyV103.dll
panel output:    InlineEqControlPanel.exe
launcher output: InlineEqBackendPanelLauncher.exe
runtime log:     InlineEQ_ASIO_v1_0_3.log
registration:    disabled / fail closed
~~~

`register-proxy.ps1` and `unregister-proxy.ps1` throw by design, so building
this tree never alters canonical ASIO registration. The installer authors the
reviewed Registry64 state directly instead of using `regsvr32`.

## Universality changes

### Variable active filter count

Realtime storage has a fixed preallocated capacity:

~~~text
kMaxFilterCount = 64
~~~

Every prepared bank carries an active filterCount. Initial preparation,
Apply, Listen preview, filter-state signatures and callback processing use only
that active count.

Therefore:

- zero-band neutral presets are valid;
- presets with 1..64 bands are supported;
- presets over 64 bands fail clearly;
- a normal 10-band preset still executes 10 biquads per channel rather than 64;
- callback-side allocation/resize is not introduced.

### Preview protocol v2

The v0.38 preview ABI embedded exactly ten filter slots.

v0.39 uses a distinct v2 mapping/event namespace and 64-slot capacity with an
explicit active filter count. Old and new Preview clients cannot accidentally
interpret each other's shared-memory payload.

The Apply file-path protocol remains v1 because it does not embed filter-array
storage.

### Universal startup preset

The proxy no longer hard-codes DT770-Oratory1990.json.

Startup policy:

1. load %LOCALAPPDATA%\InlineEQ\CurrentPreset.json when valid and within
   runtime capacity;
2. otherwise load presets\InlineEQ-Neutral.json;
3. invalid/oversized durable state logs a diagnostic and falls back neutral.

The neutral preset has 0 dB preamp and zero bands.

### Durable Apply

After a runtime Apply succeeds, the control panel atomically saves the same
working preset to:

~~~text
%LOCALAPPDATA%\InlineEQ\CurrentPreset.json
~~~

A failed runtime Apply never replaces the durable preset. A persistence write
failure after successful Apply is reported as an applied-with-persistence-error
condition rather than misreported as an audio/DSP Apply failure.

### Generic editor band count

The editor model and panel now support Add Band / Remove Band.

- Add creates a neutral PK 1000 Hz / 0 dB / Q 1 band.
- Remove can reduce a preset to zero filters.
- Add is disabled at the 64-band runtime capacity.
- imported presets above capacity are rejected by the editor model.

## Preserved DSP/runtime semantics

v0.39 intentionally does **not** change:

- EQUALIZER_APO_RBJ_Q coefficient equations;
- Oratory/Equalizer-APO compatibility semantics;
- headroom analysis equations;
- callback-completion ordering/fail-closed behavior;
- backend-driven sample-rate/buffer policy;
- PCM conversion;
- output-pair routing;
- bypass behavior;
- FTZ/DAZ protection;
- true-peak policy.

The Orfanidis/de-cramped work remains offline evaluation for a future explicit
mode; it is not part of v0.39.

## New deterministic gates

The build adds/extends tests for:

~~~text
UNIVERSAL_FILTER_CAPACITY=64
UNIVERSAL_ZERO_FILTER_PRESET=PASS
UNIVERSAL_VARIABLE_FILTER_COUNT=PASS
UNIVERSAL_FILTER_STATE_SIGNATURE=PASS
UNIVERSAL_PREVIEW_PROTOCOL_V2=PASS
UNIVERSAL_PREVIEW_VARIABLE_FILTER_COUNT=PASS
UNIVERSAL_EDITOR_VARIABLE_FILTER_COUNT=PASS
UNIVERSAL_EDITOR_BAND_CONTROLS=PASS
UNIVERSAL_STARTUP_DT770_HARDCODE_ABSENT=PASS
UNIVERSAL_NEUTRAL_FALLBACK=PASS
UNIVERSAL_COMMITTED_PRESET_PERSISTENCE=PASS
SUCCESSOR_REGISTRATION_DISABLED=PASS
SUCCESSOR_DISTINCT_DLL_NAME=PASS
~~~

The persistence probe redirects LOCALAPPDATA to a temporary process-specific
sandbox, verifies save/load/corrupt/missing behavior, restores the environment
and removes the sandbox. It does not touch the owner's real current preset.

All inherited v0.38 deterministic probes remain required.

## Build gates

`build.ps1` runs the full deterministic gate set. It requires:

- Windows PowerShell 5.1+ and 64-bit Windows;
- CMake and Git on `PATH`;
- Visual Studio 2022 / Build Tools with the MSVC x64 C++ workload;
- a clean Git working tree;
- a locally supplied Steinberg ASIO SDK containing `common\asio.h` and
  `common\asiosys.h` (nothing is downloaded automatically);
- the `resources/InlineEQ.ico` branding identity to match its pinned SHA256;
- the backend-ownership mutex `Local\InlineEQBackendInstanceOwner_v1` to be
  free, so every ASIO host must be closed before building.

Runtime artifact identities are computed by `tools/Stage-InlineEqRelease.ps1`
from the actual build output rather than pinned as literals, so byte identity
depends on the local toolchain build. Only the published installer identity is
frozen.

Deterministic probes run offline. `InlineEqBackendPanelControlProbe`,
`InlineEqBackendInstanceGuardProbe` and
`InlineEqSampleRateCapabilityProbe` additionally require an idle backend, i.e.
no ASIO host holding the ownership mutex.

## Live reference acceptance configuration

~~~text
Steinberg UR22mkII
Yamaha Steinberg USB ASIO
96 kHz / 64 samples
~~~

That configuration is the established live reference gate. Additional devices
may be used for compatibility evidence but do not replace it, and compatibility
claims remain bounded to the devices actually tested.
