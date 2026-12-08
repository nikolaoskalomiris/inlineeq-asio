# Repository stabilization plan v1

Date: 2026-12-05

Status: **completed historical repository-stabilization plan**

This document is retained as the execution record for the transition from the
v0.39 development layout to the stable root build and public v1.x repository.
Earlier `Current`, `Remaining` and candidate wording below describes the state
at the time each plan section was written.

## Goal

The public repository should have one obvious stable source branch:

~~~text
main
~~~

A normal user should be able to open the repository, download/clone the default
branch, read one concise README, and build the accepted application without
having to understand the historical development phases or locate a special
branch.

Temporary development branches remain acceptable while a bounded change is
under active validation. They are not a user-facing distribution mechanism.

## Current state

Current default branch:

~~~text
main
~~~

Branch cleanup is complete. The public repository now has one branch:

~~~text
main
~~~

Merged PR:

~~~text
#1 Finalize Phase 4 NSIS installer and acceptance
merge commit 03fb9bf85e680757da5f761cb391fe7e63008dcb
~~~

The accepted v0.39 runtime and installer lifecycle are now on `main`. The
installer candidate passed:

- pinned source/build gates;
- active-runtime install rejection;
- pristine clean-baseline preparation;
- silent fresh install;
- exact installed payload verification;
- canonical Registry64 / empty Registry32 verification;
- generated uninstaller identity verification;
- first-run fail-closed behavior with no backend;
- first-run Yamaha backend configuration;
- neutral startup at Yamaha 96 kHz / 64 samples;
- live manual runtime exercise across the owner's tested sample-rate set and
  several buffer changes, Listen/Apply, editor dragging, bypass and Hardware
  Panel invocation;
- active installed-release install/uninstall rejection;
- idle repair, uninstall/reinstall preservation and deterministic rollback;
- recognized-manual and controlled recognized-legacy migration;
- ownership ambiguity fail-closed cases;
- running installer-owned executable rejection;
- corrupt/missing installed-manifest repair and missing-manifest uninstall;
- synthetic downgrade-policy rejection.

Real cross-version upgrade/rollback is explicitly deferred to the first genuine
successor release. The zero-third-party-ASIO warning path is deferred to a clean
environment/VM.

## Pre-merge gates (complete)

The release-critical lifecycle cases below were closed or explicitly
dispositioned before PR #1 merged:

- installed-release repair;
- install attempt while installed proxy is active;
- uninstall attempt while installed proxy is active;
- successful uninstall while idle;
- absence audit after uninstall;
- reinstall after uninstall;
- preservation of HKCU backend selection and durable CurrentPreset during
  normal repair/upgrade/uninstall/reinstall cases where preservation is the
  contract;
- recognized-manual migration while idle;
- deterministic injected rollback after payload move;
- deterministic injected rollback after registry authoring;
- deterministic injected rollback after shortcut creation;
- rollback leaves canonical old state and user state intact;
- unknown/ambiguous Program Files or registry ownership fails closed;
- no transaction residue after each success/failure case.

Record evidence under `docs/evidence/`.

## Merge / cleanup sequence

Completed:

1. `docs/continuity.md` and `docs/roadmap.md` record release acceptance;
2. PR #1 contains the final accepted evidence;
3. PR #1 was merged into `main` with merge commit
   `03fb9bf85e680757da5f761cb391fe7e63008dcb`;
4. `main` was verified to contain the exact accepted source/evidence;
5. the GitHub default branch remains `main`.

Completed after merge:

6. deleted `phase4-nsis-installer-v1`;
7. verified no other development branches remain.

Historical release housekeeping (completed):

8. v1.0.0 was subsequently built from the stable root entrypoint, validated,
   tagged and published; later stable patch releases superseded it;
9. release artifacts are published separately from source history through
   GitHub Releases.

A release tag is not a competing source branch.

## Public source layout after release acceptance

The historical `production/phase*` directories are valuable evidence and
should not be deleted casually. They also should not remain the path a normal
user must understand to build the product.

Create a stable public source surface, for example:

~~~text
src/
presets/
resources/
packaging/
tools/
build.ps1
build.cmd
~~~

The stable source tree should be promoted from the exact accepted v0.39 source,
not reconstructed manually.

Historical phase snapshots may remain under their existing paths or later move
under an archival namespace, but the default build must not depend on users
selecting a historical phase directory.

## Root build contract

The target public workflow is:

~~~powershell
.\build.ps1
~~~

or from Command Prompt / double-click:

~~~text
build.cmd
~~~

The wrapper must remain PowerShell 5.1 compatible.

It should:

1. verify Windows x64;
2. find/verify Visual Studio 2022 Build Tools and MSVC x64;
3. find/verify CMake;
4. resolve the reviewed Steinberg ASIO SDK path/source;
5. build the stable runtime/control panel/launcher;
6. run all deterministic production gates;
7. stage the release payload;
8. bootstrap the pinned NSIS version;
9. build the installer;
10. print exact paths, byte counts and SHA256 hashes.

It must not bypass existing gates merely to be convenient.

### Root entrypoint implementation status

Historical implementation state at the time of this plan:

Root `build.ps1` and `build.cmd` are implemented as orchestration only.
The public candidate is now genuinely versioned as `1.0.0` throughout its
shipping binary metadata while retaining the accepted v0.39 behavior baseline.

The wrapper:

- verifies Windows x64, PowerShell, Git, CMake and the Visual Studio 2022 MSVC
  x64 workload;
- resolves the local Steinberg ASIO SDK from `-AsioSdkDir`,
  `ASIO_SDK_DIR`, or an interactive first-run prompt;
- requires a clean Git checkout because release gates bind staging and packaging
  to tracked Git object identities;
- builds `InlineEqAsioProxyV100.dll` plus the v1.0.0 control panel and backend
  launcher and runs the inherited deterministic runtime gates;
- verifies Windows file/product version 1.0.0.0 on all three shipping binaries;
- stages through `tools/Stage-InlineEqRelease.ps1`, which records their actual
  fresh bytes/SHA256 values;
- builds through `tools/Build-InlineEqInstaller.ps1`, which verifies the stage
  came from the same clean Git commit and bootstraps pinned NSIS 3.13;
- embeds the exact release manifest into the generated setup/uninstaller as the
  immutable payload ownership ledger;
- prints runtime/control-panel/launcher/setup byte counts and SHA256 hashes;
- never registers or installs the freshly built artifacts.

**Historical validation boundary:** when this plan was written, source/static
consistency review was complete but the v1.0.0 root path had not yet been
executed on the owner Windows machine. The
owner has already completed clean uninstall, reboot, fresh clone and
`Audit-InlineEqRegistration.ps1 -ExpectAbsent` with
`INLINEEQ_REGISTRATION_AUDIT=PASS`. The current gate is therefore the first
clean v1.0.0 owner build, followed by candidate identity capture and bounded
install smoke validation.


### ASIO SDK bootstrap policy

The ASIO SDK now has a GPLv3 open-source licensing option, but dependency
provenance still matters.

Do not make the root build silently download an arbitrary third-party mirror.
Before an automatic ASIO SDK bootstrap is added, pin a reviewed source,
version/archive identity and license text. Until then, a first-run prompt or an
`ASIO_SDK_DIR` environment variable is preferable to an unreviewed download.

## README / internal documentation split

`README.md` is the user-facing product document.

Agent/developer continuity belongs in:

- `AGENTS.md`;
- `docs/roadmap.md`;
- `docs/continuity.md`;
- focused architecture documents;
- `docs/evidence/`.

Do not make users read the development chronology to learn how to install or
use InlineEQ.

## Acceptance

Repository stabilization is complete only when:

- GitHub default branch is `main`;
- users are not instructed to select another branch;
- there are no stale open release PRs;
- the root README describes the accepted product;
- a root build entrypoint builds the accepted source path;
- exact release identities are recorded;
- agent continuity remains sufficient to resume development without asking the
  owner to reconstruct history.
