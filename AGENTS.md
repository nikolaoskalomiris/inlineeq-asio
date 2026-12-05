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

Active public release candidate:

~~~text
product version 1.0.0
proxy build artifact InlineEqAsioProxyV100.dll
shipping proxy name InlineEqAsioProxy.dll
Windows file/product version 1.0.0.0
behavior baseline v0.39
candidate binary/setup hashes PENDING OWNER CLEAN BUILD
~~~

Do not call the v1.0.0 DLL or setup accepted until the owner clean build,
candidate identity capture and bounded clean-install smoke gate pass. Never
substitute a differently built binary merely because the semantic version is
the same.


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

Normal install/repair/upgrade/uninstall preserve:

- `HKCU\Software\InlineEQ ASIO`;
- `%LOCALAPPDATA%\InlineEQ\CurrentPreset.json`;
- user-created presets outside Program Files.

The deliberately pristine first-install acceptance test is an exception: it
backs up and temporarily removes InlineEQ user state first.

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
3. **Active:** owner pulls latest `main` in the already-clean fresh clone and
   runs root `build.ps1`. Require the deterministic production gates,
   `V100_BINARY_VERSION_GATE=PASS`, release-stage/installer source gates and
   final `INLINEEQ_ROOT_BUILD=PASS`;
4. if the build passes, record exact v1.0.0 proxy/control-panel/launcher/setup
   bytes and SHA256 values, freeze the candidate evidence, publish/tag Release
   `v1.0.0`, then install that exact released setup and perform the bounded
   clean-install smoke gate;
5. **Source prototype complete / owner validation pending:** validate the
   isolated OPRA JSONL catalog/import tool under Windows PowerShell 5.1 before
   native UI wiring;
6. later prototype/document the optional Voicemeeter-free ordinary-Windows-
   audio path without removing direct-ASIO or Voicemeeter support.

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
