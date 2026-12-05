# InlineEQ installer / lifecycle contract v1

Status: **NSIS 3.13 selected; accepted v0.39 setup built; major owner runtime/lifecycle acceptance passed; final narrow matrix rows under review**

Date: 2026-12-05

## Purpose

This contract defines the first distributable InlineEQ application package.

The installer must:

- install one reviewed x64 InlineEQ release payload under Program Files;
- author the canonical 64-bit ASIO/COM registration directly;
- preserve user backend selection and user presets;
- migrate recognized manual-development registration safely;
- fail closed on ambiguous/stale registration;
- never replace an active ASIO proxy;
- support deterministic upgrade, rollback and uninstall behavior;
- work without paid code signing or a paid installer-tool license.

## Selected installer technology

Use:

~~~text
NSIS 3.13
Modern UI 2
standalone setup EXE
per-machine installation
RequestExecutionLevel admin
SetRegView 64
native AMD64/x64 OS gate
WOW64-aware launch of 64-bit Windows PowerShell 5.1
unsigned release allowed
~~~

NSIS 3.13 is the current stable release as of 2026-09-27. The NSIS core uses
the zlib/libpng license, which permits use for any purpose including commercial
applications.

The product will not depend on WiX or Inno Setup for release v1.

Reason:

- WiX current binary distribution has a maintenance-fee/licensing consideration
  the owner does not want to make a release dependency;
- current Inno Setup asks commercial users to purchase a commercial license;
- NSIS has no mandatory paid authoring/signing dependency for this use;
- NSIS can write the 64-bit registry view explicitly and request administrator
  elevation;
- Modern UI 2 supports a customizable wizard, installer/uninstaller icons and
  branded header graphics.

The package filename should be:

~~~text
InlineEQ-ASIO-Setup-<version>-x64.exe
~~~

It is acceptable for the installer executable to be unsigned.

### Repo-local NSIS toolchain bootstrap

The canonical release build does not require a machine-wide NSIS installation
and does not commit third-party NSIS binaries into Git. When no explicit
`-MakeNsisPath` is supplied, the build invokes `tools/Bootstrap-Nsis.ps1`,
which downloads the byte-identical NSIS 3.13 portable ZIP from Tauri's
maintained GitHub binary mirror. That mirror identifies the original
SourceForge archive; the release asset is pinned to 2,363,925 bytes and SHA256
`BA63DFFC4410EE89193E1CB5A41989991BD77C61068DA17E3156D136B7B0B3D8`.
The verified archive is extracted into ignored repo-local
`.tools/nsis/nsis-3.13/` storage.

The bootstrap then verifies that `makensis.exe /VERSION` reports exactly 3.13.
An explicit `-MakeNsisPath` remains a developer/offline override, but the
reviewed release path is the pinned bootstrap so the compiler distribution is
transitively identified by the reviewed archive hash.

## Reviewed runtime baseline

Current accepted development runtime:

~~~text
source build commit 87973f4b975cc03bb9bda67118e4128e04d6c94e

InlineEqAsioProxyV039.dll
bytes 273920
SHA256 123C7D5AED33BC51C5A497AD3A108D28E0FF5D6FF236AD56947696E6AF0362F0

InlineEqControlPanel.exe
bytes 475136
SHA256 24FE23AA96115A08A548946B467C93F6DDFDE7AE2B3E55845CF6BC6751EBFD41

InlineEqBackendPanelLauncher.exe
bytes 28672
SHA256 E390A10A23A0D479C6A70BFE035650B0770BAC8B737FDEF0F950FE625F927EB6
~~~

v0.39 is canonical. v0.38 is the immediate rollback runtime.

The release payload must also contain the exact accepted neutral fallback:

~~~text
presets\InlineEQ-Neutral.json
bytes 197
SHA256 779DACFC53957501F6F8345E432C9792729909B81B59836AC1C5AC3A8BAB7653
~~~

and the source-faithful DT770 example preset:

~~~text
presets\DT770-Oratory1990.json
source build artifact: DT770-Oratory1990-Source-2025-07-30.json
bytes 1131
SHA256 614EC32FC7FB79C555C38D8459E0A8F389AF8C407B09356D0B8DE782DA4021CA
~~~

Never rebuild the accepted v0.39 output path merely for packaging.

## Installed file layout

Target directory:

~~~text
%ProgramFiles%\InlineEQ ASIO\
~~~

Installer-owned payload:

~~~text
InlineEqAsioProxy.dll
InlineEqControlPanel.exe
InlineEqBackendPanelLauncher.exe
InlineEqReleaseManifest.json
LICENSE.txt
THIRD_PARTY_NOTICES.txt
presets\
    <approved factory presets only>
uninstall.exe
~~~

Development version suffixes such as V039 are not part of the installed public
filename. The release manifest retains the source artifact identity and hash.

Do not install:

- build probes;
- static libraries;
- PDB/build intermediates;
- PowerShell development switch/registration tools;
- Steinberg ASIO SDK files;
- Yamaha/Steinberg driver binaries;
- Voicemeeter binaries;
- Equalizer APO binaries;
- downloaded Oratory1990 PDF collections.

A Start Menu shortcut to the control panel is installer-owned.

No desktop shortcut and no automatic startup entry are installed by default.

## Release manifest

Generate an immutable reviewed:

~~~text
InlineEqReleaseManifest.json
~~~

It must include at least:

- public product version;
- repository/source commit(s);
- SHA256 and byte count of every immutable staged executable/DLL/factory preset;
- accepted source proxy path/hash;
- proxy CLSID;
- canonical ASIO display name;
- installer tool/version;
- architecture;
- build timestamp UTC;
- manifest schema version.

The installer build fails before setup creation when staged bytes differ from
the reviewed manifest.

For project-authored release text, Git may materialize LF or CRLF line endings
without reporting a dirty working tree. Release v0.39 therefore accepts only
the two precomputed exact byte identities corresponding to the same pinned Git
text blobs:

~~~text
LICENSE
Git blob 53d1f3d01864c35841739c55aeba9700657627b7
LF    35150 bytes  E57F1C320B8CF8798A7D2FF83A6F9E06A33A03585F6E065FEA97F1D86DB84052
CRLF  35825 bytes  BFDE1FD94C3B17B89FBBFA6321660C8284F631BF126DB1E0A32C897944A842DB

THIRD_PARTY_NOTICES.txt
Git blob 95b2db32f970902ffc90d744989c1c6af9268c2a
LF     2196 bytes  51133C3413A9D1CD65E54728695789ADD0BD2542971BA0D051AF09649119A09A
CRLF   2258 bytes  140546CB3F046B7817E9D1279103B4D693A657FB904E207480A47CB77BC3DC11
~~~

No other text normalization or arbitrary alternate hash is accepted. The
release manifest still records the exact bytes/hash actually staged and
embedded, and runtime payload verification enforces that exact manifest entry
plus one of the reviewed LF/CRLF identities above.

The manifest is also installed for post-install integrity verification.

The NSIS-generated `uninstall.exe` is created only after the immutable stage
has been embedded/extracted and therefore is not part of the pre-build manifest
hash set. The installer records its generated SHA256 and byte count in
installer-owned uninstall metadata. Same-version repair treats a missing or
mismatched generated uninstaller as owned payload drift and replaces it from
the new setup; uninstall itself verifies the generated-uninstaller identity
before destructive removal. The setup EXE hash is published after the NSIS
build.

## Machine-owned registry state

Installer code directly authors the canonical 64-bit entries. It does not call
\`regsvr32\`, \`DllRegisterServer\`, or \`DllUnregisterServer\`.

Before registry operations:

~~~text
SetRegView 64
~~~

Canonical COM registration:

~~~text
HKLM\SOFTWARE\Classes\CLSID\{2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}
    (Default) = InlineEQ ASIO

HKLM\SOFTWARE\Classes\CLSID\{2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}\InprocServer32
    (Default) = %ProgramFiles%\InlineEQ ASIO\InlineEqAsioProxy.dll
    ThreadingModel = Apartment
~~~

Canonical ASIO registration:

~~~text
HKLM\SOFTWARE\ASIO\InlineEQ ASIO
    CLSID = {2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}
    Description = InlineEQ ASIO
~~~

Legacy entry that must be absent after a successful install:

~~~text
HKLM\SOFTWARE\ASIO\InlineEQ ASIO Phase1
~~~

No corresponding 32-bit ASIO or COM registration is created.

## Add/Remove Programs ownership

Create one machine uninstall entry under the 64-bit uninstall registry view.

It records at least:

- DisplayName = InlineEQ ASIO;
- DisplayVersion;
- Publisher;
- InstallLocation;
- DisplayIcon;
- UninstallString;
- QuietUninstallString;
- estimated size where practical.

The v0.39 release Publisher string is:

~~~text
InlineEQ Audio
~~~

This is a product/publisher brand string and does not claim an incorporated
legal entity.

## User-owned state

The installer does not own or remove:

~~~text
HKCU\Software\InlineEQ ASIO
    BackendCLSID
    BackendName
~~~

Valid backend selection survives install, repair, upgrade and uninstall.

User-authored presets outside Program Files are preserved.

Transient/app cache data under LocalAppData is not installer-owned.

Remote/source preset caches, including user-fetched Oratory1990 PDFs, remain
per-user data and are never treated as factory payload.

## Existing ASIO backend detection

Preflight may enumerate:

~~~text
HKLM\SOFTWARE\ASIO
~~~

in the 64-bit registry view and exclude InlineEQ's own CLSID.

Results:

- one or more backends: report that hardware drivers are available;
- zero backends: allow install but report that a backend must be installed and
  selected before InlineEQ can stream;
- corrupt/ambiguous third-party registration: report exact keys but do not
  silently modify another vendor's driver state.

Backend selection remains a control-panel/user-state operation.

## Existing InlineEQ registration classification

Before any machine mutation, audit both registry views.

Classify current state as:

1. **Clean:** no InlineEQ registration.
2. **Recognized manual canonical:** canonical name/CLSID points to an exact
   reviewed development artifact.
3. **Recognized legacy:** old \`InlineEQ ASIO Phase1\` state.
4. **Installed release:** canonical registration points to the installer-owned
   Program Files proxy.
5. **Ambiguous/stale:** duplicates, 32-bit entries, conflicting paths,
   unrecognized DLL hash, or inconsistent canonical/legacy state.

Fresh install and explicitly recognized migrations are allowed.

Ambiguous/stale state fails closed with the exact conflicting
keys/paths/hashes. The installer does not guess which unknown registration to
delete.

A successful migration from a manually registered development build transfers
registration to Program Files but leaves the old development binary untouched.

## Active-runtime/file-in-use gate

Install, upgrade, repair and uninstall must not replace/remove the ASIO DLL while
InlineEQ owns an active backend.

Preflight checks the existing ownership surface:

~~~text
Local\InlineEQBackendInstanceOwner_v1
~~~

and any final release-specific runtime ownership/status signals.

When active:

- interactive installer tells the user to close ASIO hosts;
- silent installation exits nonzero;
- never force-terminate Potato, Cubase, Yamaha software or another ASIO host;
- never schedule proxy replacement at reboot as the normal upgrade mechanism.

The control panel/backend launcher must also be closed before their executable
files are replaced. File-in-use failure is treated as an install failure, not
silently deferred.

## Explicit install/upgrade transaction model

NSIS does not provide MSI's automatic transactional rollback, so InlineEQ must
implement its own bounded transaction.

### Preflight

Before touching machine state:

1. verify OS is x64-capable;
2. verify elevation;
3. verify embedded/staged payload hashes against the release manifest;
4. verify backend ownership is idle;
5. classify current InlineEQ registration;
6. capture current recognized registration state;
7. inspect an existing installer-owned release if present.

### Staging

For fresh install/upgrade:

1. create a same-volume temporary staging directory under the installation
   parent;
2. extract the complete new payload there;
3. verify every staged SHA256/byte count again;
4. do not change ASIO/COM registration yet.

### Upgrade rollback snapshot

For an existing recognized installed release:

- move/copy the installer-owned live payload to a temporary rollback directory;
- capture installer-owned machine registry values needed for restoration;
- never snapshot/delete HKCU user state.

For a recognized manually registered development runtime:

- capture its exact ASIO/COM registration values;
- do not move/delete the development files.

### Commit

Only after staging verification:

1. move the staged payload into the live Program Files path;
2. author canonical 64-bit ASIO/COM registration;
3. write/update the uninstall entry;
4. write the uninstaller;
5. run postflight file/registration audit.

### Failure rollback

If any commit/postflight step fails:

- restore previous installer-owned files when upgrading;
- restore the exact recognized pre-install registration;
- remove fresh partial installer-owned state;
- leave HKCU/user presets untouched;
- return nonzero.

A failed fresh install must leave no new canonical registration or partial
Program Files payload.

### Success cleanup

Delete transaction backup/staging only after all postflight gates pass.

No reboot is required for a normal successful transaction.

### NSIS uninstaller process/exit-code semantics

A normal NSIS uninstaller copies itself to a temporary directory, launches that
temporary worker and lets the originally invoked installed uninstaller exit.
Therefore the exit code observed by a caller waiting on
`$INSTDIR\uninstall.exe /S` is the outer self-copy stub result, not necessarily
the transaction worker's `SetErrorLevel`.

For normal successful uninstall, retain standard NSIS self-copy behavior so the
installed `uninstall.exe` can be removed.

For a deterministic **active-uninstall rejection test only**, invoke:

~~~text
uninstall.exe /S _?=<install directory>
~~~

with `_?=` last. This disables the self-copy and lets the caller observe the
worker's transaction exit code directly. Because the active-runtime guard must
fail before uninstall mutation/self-deletion, this form is safe for the
rejection test.

Do not use the outer stub exit code alone as evidence that uninstall succeeded
or failed. Pair it with the transaction log and postflight machine-state audit.

NSIS cleanup must first move its current working directory outside
`$StageDir` / `$TxnDir` before removing either tree. `SetOutPath` changes
NSIS's current working directory, and Windows will not remove that current
directory. Install/uninstall success and failure paths therefore escape to
`$PROGRAMFILES64` before transaction-directory cleanup.

## Repair / reinstall

Running the same reviewed installer may serve as repair.

Repair:

- re-verifies manifest-owned bytes;
- restores missing/corrupt installer-owned files;
- restores canonical 64-bit registration;
- restores Start Menu shortcut/uninstall metadata.

Repair does not overwrite HKCU backend selection, user presets, or LocalAppData
state.

## Upgrade/downgrade policy

A newer semantic product version may upgrade an older installed release.

Rules:

- upgrade must pass the same active-runtime/preflight checks;
- exact previous installed version/hash set is recorded before mutation;
- failed upgrade restores the previous installed release;
- downgrade is blocked by default;
- an explicit developer recovery path may be provided separately, not hidden in
  the normal installer UI.

## Uninstall

Uninstall removes only installer-owned:

- Program Files release payload;
- Start Menu shortcut;
- canonical InlineEQ ASIO registration;
- canonical InlineEQ COM registration;
- uninstall registry entry.

It also ensures the known legacy \`InlineEQ ASIO Phase1\` key is absent.

Uninstall preserves:

- \`HKCU\Software\InlineEQ ASIO\`;
- user presets outside Program Files;
- LocalAppData state/cache;
- downloaded source PDFs;
- Yamaha/Steinberg software;
- Voicemeeter;
- Equalizer APO.

Uninstall obeys the same active-runtime/file-in-use gate.

## Silent deployment

NSIS standard silent invocation is:

~~~text
InlineEQ-ASIO-Setup-<version>-x64.exe /S
~~~

Uninstall supports \`/S\` as well.

Silent mode performs every integrity/ownership check. It never skips validation
because UI is absent.

Backend selection is deliberately excluded from installation, so silent install
can complete without choosing hardware.

## Equalizer APO / Voicemeeter policy

InlineEQ no longer requires Equalizer APO configuration changes or a
VoicemeeterClient startup integration.

Installer v1:

- makes no automatic Equalizer APO configuration change;
- makes no automatic Voicemeeter configuration change;
- never deletes third-party configuration;
- never installs/uninstalls third-party audio software;
- never packages third-party vendor binaries.

Any future integration/cleanup feature must be explicitly opted in and have
deterministic restoration.

## Code signing / SmartScreen policy

Release v0.39 ships publicly unsigned until the owner explicitly changes
that policy.

Expected consequence:

- Windows UAC/SmartScreen may display Unknown Publisher or reputation warnings.

This is accepted because the owner does not have a paid signing certificate.

Release integrity instead publishes:

- release tag/commit;
- setup EXE SHA256;
- installed release-manifest hashes;
- deterministic post-install registry/file audit.

Checksums verify bytes; they do not authenticate a publisher.

If signing is added later, signed artifacts have new hashes and must be pinned
after signing.

## Branding/resources

Before the first release candidate, add original project-owned visual resources:

- InlineEQ application icon;
- control-panel executable icon;
- installer icon;
- uninstaller icon;
- optional Modern UI header/welcome artwork;
- version information;
- Publisher string;
- license/notices files.

The icon must be original and not derived from Yamaha, Steinberg, Voicemeeter,
Equalizer APO, FabFilter or another vendor mark.

Prefer one recognizable InlineEQ identity across the driver/app/installer, with
a control-panel variant only when it remains legible at 16/20/24/32 px.

The Windows ICO should contain appropriate raster sizes through at least 256 px.

## Oratory/source preset packaging policy

Do not bundle a mirrored Oratory1990 PDF/preset collection without explicit
redistribution permission.

The release may provide:

- factory presets whose distribution basis is explicitly reviewed;
- an importer;
- a remote catalog/source-link workflow;
- user-owned downloaded cache outside Program Files.

Canonical source policy:
\`docs/oratory-preset-source-policy-v1.md\`.

## Acceptance matrix

First installer candidate must cover at least. As of 2026-12-05, the rows below
are classified by evidence rather than treating future-version-only cases as if
they could be proven by inventing a fake release:


| Scenario | Required result |
| --- | --- |
| Embedded/staged payload hash mismatch | fail before machine commit |
| Fresh install | files + canonical x64 ASIO/COM registration correct |
| No ASIO backend installed | install succeeds with warning |
| Existing valid HKCU backend | preserved |
| Recognized manual canonical migration | registration moves to Program Files; dev file untouched |
| Recognized legacy Phase1 migration | canonical registration created; legacy key absent |
| Ambiguous/stale InlineEQ registration | fail closed with exact conflict report |
| Active InlineEQ backend | install/upgrade/uninstall blocked |
| Running installer-owned executable | replacement fails cleanly; no reboot defer |
| Repair | owned files/registration restored even when the installed manifest is missing/corrupt; unknown paths fail closed; user state preserved |
| Upgrade success | new release active; one canonical registration |
| Injected upgrade failure | previous installed release restored |
| Downgrade attempt | blocked |
| Silent install \`/S\` | succeeds without backend selection |
| Uninstall | fixed reviewed v0.39 owned files/registration removed even with installed-manifest drift; unknown paths preserved; user state preserved |
| Registry audit | Registry64 exactly canonical; Registry32 empty |
| Reinstall after uninstall | clean install with preserved HKCU config |

## Build/postflight gates

The packaging pipeline should emit machine-readable gates such as:

~~~text
PHASE4_INSTALLER_TOOL=NSIS_3_13
PHASE4_PAYLOAD_MANIFEST=PASS
PHASE4_PAYLOAD_HASHES=PASS
PHASE4_INSTALLER_BUILD=PASS
PHASE4_INSTALLER_ARCH=x64
PHASE4_INSTALLER_SCOPE=perMachine
PHASE4_INSTALLER_SIGNED=NO
PHASE4_SELFREG_ABSENT=PASS
PHASE4_REGISTRY_AUTHORING=PASS
PHASE4_REGISTRY64_ONLY=PASS
PHASE4_ACTIVE_RUNTIME_GUARD=PASS
PHASE4_UPGRADE_ROLLBACK=PASS
~~~

Post-install/repair/upgrade/uninstall should reuse or extend
\`Audit-InlineEqRegistration.ps1\` rather than create a second registration
truth model.

## Current implementation/build gate

The pre-installer release prerequisites are closed for the accepted v0.39
payload. On the owner Windows environment, release staging passed from repository
HEAD `7b92cb602380ed23ddbbd3326e648546571d9001` with:

~~~text
RELEASE_STAGE_MANIFEST_SHA256=859F51AE301C8659E998606F05F61A626F0D71B8E30373400B608C4ED6F7FC34
RELEASE_STAGE_PAYLOAD_HASHES=PASS
RELEASE_STAGE_SOURCE_PRESET=PASS
RELEASE_STAGE=PASS
~~~

That manifest SHA remains canonical evidence for the owner validation run, but
it is not a reproducible build dependency because the manifest contains a
`generatedUtc` field. Installer builds instead pin the accepted staging-tool tracked Git blob
(`debb8cd262bee626c15f0c076dedb485eada0529`) plus a clean working tree,
every immutable staged file (including license/notices), and the manifest's
release/preset semantics. This avoids checkout-specific CRLF/LF byte identity
while still failing on any tracked source change. A regenerated manifest may therefore
have a different SHA without changing the accepted payload.

The first installer source candidate is now implemented in:

~~~text
packaging/nsis/InlineEQ-ASIO.nsi
packaging/nsis/InlineEqInstallerTransaction.ps1
packaging/nsis/InlineEqInstaller*.ps1
tools/Build-InlineEqInstaller.ps1
tools/Test-InlineEqInstallerSource.ps1
tools/Audit-InlineEqRegistration.ps1
~~~

The candidate preserves the accepted v0.39 runtime bytes. It implements
same-volume process-unique stage/rollback, protected process-unique Program Files transaction-source staging,
recognized-registration classification, direct Registry64 authoring,
active-runtime exclusion, generated-uninstaller identity pinning, repairable
owned-payload/registration drift, HKCU preservation checks, deterministic
failure injection and reuse of the canonical registration audit.

The owner-selected v0.39 Publisher value is `InlineEQ Audio`. It remains
a required build argument so the release identity is explicit at build time
rather than silently defaulted.

The owner Windows/PowerShell 5.1 build and active-runtime rejection gates are
now closed for the first installer candidate.

Accepted candidate evidence:

~~~text
source HEAD 05ca3c6b4d448b6a7ad1fcddbc1b0bf5283c0da1
InlineEQ-ASIO-Setup-0.39.0-x64.exe
bytes 520389
SHA256 A7E5BE92E6F12F5537616C51DED2E7AB05A81F90057930E92CC84BA5281CFFDF
Publisher InlineEQ Audio
NSIS 3.13
signed NO
ACTIVE_RUNTIME_INSTALL_EXIT=30
STALE_REGISTRATION_COUNT=0
INLINEEQ_REGISTRATION_AUDIT=PASS
temporary Program Files transaction residue = none
~~~

Canonical evidence:
`docs/evidence/2026-12-05-phase4-installer-active-runtime-rejection.md`.

For the first genuinely fresh-install gate, use
`tools/Prepare-InlineEqInstallerCleanBaseline.ps1`. The helper is deliberately
narrow: it only accepts the exact recognized manual v0.39 registration, refuses
to run while the backend mutex is owned or the proxy is loaded, backs up the
manual ASIO/COM state under ignored `.tools/installer-test-state/`, and then
removes only InlineEQ-owned/manual registration. With `-PristineUserState`, it
also backs up and temporarily removes `HKCU\Software\InlineEQ ASIO` and
`%LOCALAPPDATA%\InlineEQ` for the first-install baseline. Yamaha/Steinberg
and Voicemeeter state are outside its deletion surface.

If post-clean validation fails after mutation begins, the helper restores the
backed-up registry/user state before surfacing failure.

The pristine clean-baseline and first silent fresh-install gates are now closed.

Fresh-install evidence:

~~~text
FRESH_INSTALL_EXIT=0
FRESH_INSTALL_IMMUTABLE_PAYLOAD_PASS=True
Registry64 canonical registration PASS
Registry32 empty PASS
UNINSTALLER_BYTES_MATCH=True
UNINSTALLER_SHA256_MATCH=True
FRESH_INSTALL_ROOT_PRESENT=True
FRESH_INSTALL_SHORTCUT_PRESENT=True
POST_HKCU_INLINEEQ=False
POST_LOCALAPPDATA_INLINEEQ=False
THIRD_PARTY_ASIO_BACKEND_COUNT=7 CORRUPT_COUNT=0
REGISTRATION_CLASSIFICATION=Clean
CANONICAL_REGISTRATION_AUDIT=PASS
PHASE4_INSTALL_TRANSACTION=PASS
transaction residue none
~~~

Canonical evidence:
`docs/evidence/2026-12-05-phase4-fresh-install.md`.

The first-launch/runtime, active guards, repair, uninstall/reinstall,
manual-canonical migration, rollback injection, ambiguity fail-closed,
running-executable, missing/corrupt-manifest, recognized-legacy and synthetic
downgrade-policy gates are now closed in `docs/evidence/`.

The final owner-machine lifecycle sequence is recorded in
`docs/evidence/2026-12-05-phase4-final-v039-lifecycle-rows.md`.

Two acceptance-matrix rows remain explicitly deferred rather than failed:

- **Upgrade success / cross-version rollback:** requires the first genuine
  post-v0.39 release. A fabricated 0.40 payload would not validate a real
  upgrade.
- **No ASIO backend installed:** requires a clean environment/VM with zero
  third-party ASIO registrations. Do not delete or rename vendor registrations
  on the owner's machine to manufacture this condition.

The v0.39-testable installer lifecycle is therefore closed. The final
source/evidence review remained clean and PR #1 was merged into `main` at
`03fb9bf85e680757da5f761cb391fe7e63008dcb`.

Future lifecycle validation continues only where new evidence can exist: the
first genuine successor release must close real upgrade/cross-version rollback,
and a clean environment/VM must close the zero-third-party-ASIO warning row.
