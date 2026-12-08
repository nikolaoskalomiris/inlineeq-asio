# InlineEQ development / agent continuity contract

This file is the first handoff document for AI agents and human contributors.
The public `README.md` is intentionally user-facing and must not become the
project's internal scratchpad.

## When the owner says "continue development"

Treat prompts such as:

> Please continue the development for InlineEQ app.

as an instruction to **study the repository before proposing changes**.

Do not ask the owner to restate prior work when the repository contains the
answer. First establish the current accepted state, active branch, current
frontier and evidence.

Read in this order:

1. `AGENTS.md`
2. `docs/roadmap.md`
3. the current authoritative tail of `docs/continuity.md`
4. the evidence document(s) linked by that active frontier
5. any design contract named by the frontier
6. the exact source files involved in the proposed change

Also inspect current Git branches / open PRs before assuming `main` contains
the latest accepted development.

## Source-of-truth hierarchy

Use this order when documents disagree:

1. owner-provided current-session evidence;
2. exact committed artifact/source identity and deterministic validators;
3. latest evidence document;
4. latest authoritative continuity/roadmap frontier;
5. older historical notes.

Do not silently rewrite history to make documents look consistent. Preserve old
evidence and append the newer accepted state.

## Evidence language

Use these labels precisely:

- **Confirmed** - directly established by source, exact artifact identity,
  deterministic test, or owner runtime evidence.
- **Strongly supported** - multiple independent indicators support the claim,
  but the exact condition was not directly measured.
- **Hypothesis** - plausible explanation that still requires a bounded test.
- **Unknown** - material fact not yet established.

Do not convert owner observations such as "tested every sample rate" into an
invented enumerated matrix unless the exact rates are recorded.

## Current release-cycle identities

Before relying on these values, verify that the end of `docs/continuity.md`
has not promoted a newer successor.

Historical accepted v0.39 behavior baseline:

~~~text
source build commit 87973f4b975cc03bb9bda67118e4128e04d6c94e
proxy bytes 273920
proxy SHA256 123C7D5AED33BC51C5A497AD3A108D28E0FF5D6FF236AD56947696E6AF0362F0
control panel SHA256 24FE23AA96115A08A548946B467C93F6DDFDE7AE2B3E55845CF6BC6751EBFD41
backend launcher SHA256 E390A10A23A0D479C6A70BFE035650B0770BAC8B737FDEF0F950FE625F927EB6
~~~

Historical installer acceptance artifact:

~~~text
InlineEQ-ASIO-Setup-0.39.0-x64.exe
bytes 520389
SHA256 A7E5BE92E6F12F5537616C51DED2E7AB05A81F90057930E92CC84BA5281CFFDF
Publisher InlineEQ Audio
signed NO
~~~

Built public v1.0.0 release candidate:

~~~text
Source commit:
43d8a9c690e750cb6df39a804ffded7a4a036b1e

InlineEqAsioProxyV100.dll
bytes 274944
SHA256 2E0329FCA0F837E9434A693092531CF0607E44C26F2DF9CBA986176A3557CA80

InlineEqControlPanel.exe
bytes 475136
SHA256 172E172ABB7D2AF0CCB0FAE1501C39BAC9000326A62FA2CDF255A715636975E2

InlineEqBackendPanelLauncher.exe
bytes 29696
SHA256 9AE23177C43CDA91AC102F1025DBBCBB5511E391BAAC478BC43D310898E24CA4

InlineEQ-ASIO-Setup-1.0.0-x64.exe
bytes 521389
SHA256 1D7969378CB768250A96D17E1199D044D5425392CD28D86B70601ECD24000E8C
Windows file/product version 1.0.0.0
behavior baseline v0.39
manifest SHA256 F238B2804253007559D7A1ABDC4F0B7CA300D072E3BC515CDB9050CD004AB996
NSIS 3.13
signed NO
~~~

The clean owner build passed. Do not call the v1.0.0 DLL/setup release-accepted
until the exact setup above is published from source commit `43d8a9c...`,
installed, and the bounded clean-install smoke gate passes. Never substitute a
different rebuild merely because the semantic version is the same.


Published stable release:

~~~text
version v1.0.2
source/tag commit 55a8d244dd75e8775c670c5476514672949e3d11
installer InlineEQ-ASIO-Setup-1.0.2-x64.exe
installer bytes 525701
installer SHA256 F172D6D9386ED938A637E793917B4318DC0CD961C30202C7C8107FBAA5A14046
owner install smoke PASS
owner runtime observation clean / quick / smooth
~~~

Active bounded successor:

~~~text
branch dev/v1.0.3-control-panel
issue #13
base published v1.0.2
scope Control Panel only
release identity remains 1.0.2 / V102 until owner candidate acceptance
~~~

v1.0.3 currently contains only two requested Control Panel changes:
balanced ASIO Device / EQ Preset section-label backgrounds and graph
double-click reset of the hit band gain to 0.0 dB. Mouse-wheel Q and graph drag
behavior remain unchanged. Do not promote runtime/installer identity to 1.0.3
until the owner accepts the live candidate.


## Branch policy

The long-term public contract is:

- `main` = stable source users can download/build;
- temporary feature/acceptance branch = bounded unmerged work only;
- once the acceptance matrix closes, merge the accepted branch to `main`;
- then delete the temporary branch and close/merge its PR;
- do not tell normal users to hunt for a special development branch.

At the time this contract was expanded, installer acceptance was still being
completed on `phase4-nsis-installer-v1`. Do **not** merge merely to simplify
the branch list. Close the remaining lifecycle gates first.

## Documentation split

Keep these roles distinct:

- `README.md` - concise user-facing product/install/use/build overview;
- `AGENTS.md` - agent/contributor operating rules;
- `docs/roadmap.md` - ordered future work and acceptance gates;
- `docs/continuity.md` - detailed historical continuity and current frontier;
- `docs/evidence/` - immutable factual acceptance records;
- focused design documents - architecture decisions before implementation.

Do not put AI workflow instructions back into the public README.


## v1.0.2 performance / fidelity work

Before changing realtime DSP, preview cadence, callback telemetry, or sample-format
handling for v1.0.2, read:

- docs/v1.0.2-performance-roadmap.md
- GitHub Issue #7

Treat that roadmap as the canonical execution order and preserve its fidelity /
realtime invariants. Do not ask the owner to restate the eight-step roadmap from
conversation history.

## Device-support workspaces

Device-specific ASIO/interface investigation lives under
docs/device-support/. This is a durable engineering workspace, not public
marketing or a compatibility guarantee.

When the owner asks to continue work on a device already represented there:

1. read docs/device-support/README.md;
2. read that device's dossier before asking the owner to restate history;
3. preserve the dossier's Confirmed / Strongly supported / Hypothesis /
   Unknown distinctions;
4. append new runtime evidence and update the current frontier rather than
   replacing older observations;
5. keep vendor binaries out of the repository unless redistribution rights
   have been explicitly established;
6. prefer bounded characterization and user-mode integration before proposing
   a custom kernel driver.

The current first device dossier is:

- docs/device-support/lexicon-alpha.md

Use docs/device-support/template.md when opening a new device investigation.

## Realtime architecture invariants

The accepted architecture is a user-mode in-process ASIO proxy.

Preserve unless an explicit successor design and acceptance test says otherwise:

- no allocation in the realtime audio callback;
- no locks, waits, filesystem access, registry access, logging, GUI calls or
  blocking IPC in the callback;
- no deliberate FIFO / asynchronous audio transport queue;
- no extra audio worker thread in the ASIO transport path;
- coefficient design and preset parsing outside realtime;
- immutable prepared parameter banks atomically published to realtime;
- fixed preallocated filter capacity with active count 0..64;
- selected output-pair shadow buffers allocated outside realtime;
- completion ownership handled by `CallbackCompletionState`;
- unsupported/ambiguous callback lifecycle fails closed;
- unsupported format/rate/routing fails closed instead of guessing;
- sample-rate invalidation in callback remains atomic-only;
- backend sample-rate/buffer capability remains backend-driven.

A change that violates these rules is not a refactor. It is a new transport
architecture and requires a separate design/evidence path.

## ASIO/backend rules

- Canonical ASIO display name: `InlineEQ ASIO`.
- Canonical CLSID:
  `{2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}`.
- Runtime backend user configuration:
  `HKCU\Software\InlineEQ ASIO`.
- Values: `BackendCLSID`, `BackendName`.
- Backend ownership mutex:
  `Local\InlineEQBackendInstanceOwner_v1`.
- Do not silently auto-select an ASIO backend on first launch.
- Do not patch or redistribute Yamaha/Steinberg production driver binaries.
- Do not use `regsvr32` for installer ownership; the installer authors the
  reviewed Registry64 state directly.

## User-state rules

Install/repair/upgrade preserve InlineEQ current-user state so an existing
backend selection and last applied preset survive an in-place update.

A successful uninstall removes application-owned current-user state:

- `HKCU\Software\InlineEQ ASIO`;
- `%LOCALAPPDATA%\InlineEQ\CurrentPreset.json`;
- the internal `%LOCALAPPDATA%\InlineEQ\Staging` directory.

Do not recursively delete the entire `%LOCALAPPDATA%\InlineEQ` root: unknown
or user-added files there are outside installer ownership. Presets explicitly
saved/imported/downloaded to user-selected paths are also outside installer
ownership and must survive uninstall.

Windows-maintained history such as Program Compatibility Assistant
`AppCompatFlags\Compatibility Assistant\Store` and
`Software\Microsoft\Windows\CurrentVersion\UFH\SHC` is not InlineEQ
product state. Do not scrub those OS-owned history/cache locations merely to
make third-party residue scanners show zero.

The deliberately pristine first-install acceptance test removes InlineEQ-owned
state before installation and proves the expected neutral startup boundary.

## Preset rules

Current runtime schema:

- schema version 1;
- PK / LSC / HSC;
- 0..64 active filters;
- two output channel indices;
- independent preamp;
- Equalizer APO-compatible RBJ/Q mode.

Presets need provenance. Do not bulk-copy third-party headphone databases into
this repository without reviewing their exact dataset license, attribution and
share-alike requirements.

## Installer/uninstaller test semantics

NSIS uninstallers normally self-copy to a temporary directory. A process waiting
on the installed `uninstall.exe /S` can therefore receive the outer stub exit
code rather than the worker transaction's `SetErrorLevel`.

Do not diagnose `ACTIVE_UNINSTALL_EXIT=0` as a guard failure when:

- the installed payload/registration remains intact;
- user state remains unchanged;
- the uninstall transaction log records the active-backend rejection.

For deterministic active-uninstall rejection testing, use
`/S _?=<install root>` with `_?=` last. This disables the self-copy and exposes
the worker exit code. Do not make that the normal successful-uninstall path,
because normal self-copy is what allows NSIS to remove the installed
uninstaller.

## Build/release rules

The public release is intentionally unsigned until the owner explicitly changes
that policy.

Current production builds require the Steinberg ASIO SDK locally. Do not
silently download an unreviewed SDK mirror in a convenience script.

The intended stable repository end state is a root-level PowerShell 5.1 / CMD
build entrypoint that:

1. verifies prerequisites;
2. resolves the reviewed ASIO SDK source/path;
3. builds the stable runtime/control panel;
4. runs deterministic gates;
5. stages the release payload;
6. bootstraps pinned NSIS;
7. builds the installer;
8. prints exact output paths, sizes and SHA256 identities.

Do not create a "one click" wrapper that bypasses the existing validation gates.

## Current release frontier

Consult the end of `docs/continuity.md` and `docs/roadmap.md` every session.

PR #1 was merged into `main` at
`03fb9bf85e680757da5f761cb391fe7e63008dcb` after the final v0.39
source/evidence review. The temporary branch was subsequently deleted.

The owner has now completed a clean uninstall, reboot, fresh clone and
cross-view absence audit:

~~~text
Registry64 ASIO_INLINEEQ_MATCH_COUNT=0
Registry64 CLSID_PRESENT=False
Registry32 ASIO_INLINEEQ_MATCH_COUNT=0
Registry32 CLSID_PRESENT=False
STALE_REGISTRATION_COUNT=0
INLINEEQ_REGISTRATION_AUDIT=PASS
~~~

The current high-level sequence is:

1. **Complete:** public source is back to one branch, `main`;
2. **Complete:** v1.0.0 source identity is coherent across CMake, proxy DLL,
   control panel, backend launcher, installer and ARP product version. The
   v0.39 runtime is retained only as the validated behavior baseline;
3. **Complete:** owner clean root build passed from
   `43d8a9c690e750cb6df39a804ffded7a4a036b1e`, including deterministic
   runtime gates, `V100_BINARY_VERSION_GATE=PASS`, staging/installer gates,
   pinned NSIS 3.13 and `INLINEEQ_ROOT_BUILD=PASS`; exact candidate identities
   are frozen in `docs/evidence/2026-12-05-v100-clean-build.md`;
4. **Complete:** GitHub Release/tag `v1.0.0` was published from the exact
   frozen source/artifact; canonical registration and live owner audio passed.
   Post-release use then exposed the active-third-party-ASIO install gap and
   app-owned user-state uninstall residue;
5. **Active:** validate draft PR #2 / `installer-ux-v1.0.1`: Windows
   PowerShell 5.1 parser/root build, Voicemeeter+Yamaha active-install rejection,
   v1.0.0 -> v1.0.1 upgrade, Desktop shortcut lifecycle, and automatic
   HKCU/CurrentPreset/Staging cleanup. Freeze hashes only after those rows pass;
6. **Source prototype complete / owner validation pending:** validate the
   isolated OPRA JSONL catalog/import tool under Windows PowerShell 5.1 before
   native UI wiring, then continue the optional Voicemeeter-free ordinary-
   Windows-audio path without removing direct-ASIO or Voicemeeter support.

The v1.0.0 installer embeds the exact generated release manifest as a private
transaction ownership ledger. Therefore missing/corrupt installed-manifest
uninstall remains hash-bounded without requiring v1.0.0 hashes to be known
before the first clean build.

Real upgrade-success/cross-version rollback remains deferred to a genuine later
release. The no-third-party-ASIO-backend warning row remains a clean-environment
/ VM gate and must not be manufactured by altering vendor registrations.


## Safety / owner interaction

Ask the owner only for narrowly bounded evidence that cannot be derived from the
repository or tools.

When a test fails:

- preserve the exact failing evidence;
- find the smallest causal boundary;
- patch the repository rather than asking the owner to hand-edit source;
- rerun the narrowest source/build gate first;
- do not broaden the test until that gate closes.

Do not claim work is accepted merely because source compiles.


## Post-v1.0.0 installer UX findings

The published v1.0.0 artifact remains immutable. Owner post-release use exposed
three installer UX/ownership requirements for the next patch revision:

- setup must actively fail closed when a registered 64-bit third-party ASIO
  backend DLL is already loaded by a running process, with guidance to close
  Voicemeeter/DAWs/media players/other ASIO hosts before retrying;
- successful uninstall must automatically remove InlineEQ-owned current-user
  backend configuration, `CurrentPreset.json`, and internal `Staging`
  state while preserving unknown/user-created preset files;
- setup must create an all-users Desktop shortcut in addition to the Start Menu
  shortcut, with both shortcuts participating in transaction rollback.

The first v1.0.0 post-install registration audit passed. A prior
`CurrentPreset.json` surviving uninstall/reinstall was the reason the control
panel reopened with DT770 rather than Neutral. The owner later established the
Hardware Panel symptom's causal boundary: Voicemeeter had already loaded Yamaha
Steinberg USB ASIO directly, so the Yamaha driver rejected a second hardware
panel/backend initialization until Voicemeeter was closed. Treat this as an
installer preflight defect, not as evidence of a broken InlineEQ hardware-panel
implementation.

Do not classify Windows PCA/AppCompat or UFH/SHC execution/shortcut history as
InlineEQ-owned uninstall residue.
