# Repository stabilization plan v1

Date: 2026-12-05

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

Current temporary release/installer branch:

~~~text
phase4-nsis-installer-v1
~~~

Current open PR:

~~~text
#1 Implement first Phase 4 NSIS installer candidate
~~~

The accepted v0.39 runtime is stable. The installer candidate has passed:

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
  Panel invocation.

Do not merge solely because the runtime is working. Installer lifecycle
acceptance remains incomplete.

## Gates before merging to main

Close or explicitly disposition all release-critical lifecycle cases:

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

After the lifecycle matrix is accepted:

1. update `docs/continuity.md` and `docs/roadmap.md` to state release
   acceptance;
2. update PR #1 to the final accepted evidence;
3. merge PR #1 into `main`;
4. verify `main` contains the exact accepted source/evidence;
5. verify the GitHub default branch remains `main`;
6. delete `phase4-nsis-installer-v1`;
7. verify no other development branches remain;
8. optionally tag the accepted release (for example `v0.39.0`) after the
   source/installer identity is frozen;
9. publish release artifacts separately from source history if/when desired.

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
