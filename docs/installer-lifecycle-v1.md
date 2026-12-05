# InlineEQ installer / lifecycle contract v1

Status: **Design retained; implementation follows UR22mkII release-runtime hardening**

Date: 2026-12-05

## Purpose

This contract defines the Phase 4 installer lifecycle before packaging code is
allowed to mutate a user's machine.

The installer must preserve the evidence-backed Phase 3 runtime and stable
control panel, make machine ownership explicit, and make install/upgrade/
rollback/uninstall behavior deterministic.

## Reviewed payload baseline

The original Phase 3 artifacts remain historical evidence, but packaging must
use the final accepted release-runtime payload, not silently revert to an older
Phase 3 proxy.

Current accepted runtime baseline:

```text
source build commit a7dd14da8d53c428f0ed7011bafd83da5c59f4d5
InlineEqAsioProxyV038.dll
bytes 261120
SHA256 89BBB5A7CDF5FADAA0B5C422EE8296AA3AA435FD72554D661EC66F71C238873D
```

v0.38 is the canonical development baseline. If UR22mkII hardening or an
optional de-cramped filter mode produces a successor, packaging must pin that
new successor only after the same build/live-acceptance discipline.

Historical Phase 3 inputs retained for provenance:

```text
Runtime proxy:
  source build commit 493a383f39a9bd7499bf5ff56d4271919a00da63
  InlineEqAsioProxy.dll
  bytes 252928
  SHA256 83EC24F5F305C797D78D7DC9144E7E1DC26E734AFE6348259E833B1F90FF7E59

Stable control panel:
  source HEAD ae9c5121a77ac5e2a38fb942ce9e3afe749a2417
  InlineEqControlPanel.exe
  bytes 349184
  SHA256 32FCDEE4666A63B9BBC1B61DEF1EDFBDAA1B83A4046290C2C56A2803FCFF2325

Factory preset:
  presets/DT770-Oratory1990.json
  bytes 991
  SHA256 437F9C3544669BE37187DCF2D52B4F0D53DE1E740540273E8D0C1A1180
```

The exact accepted `InlineEqBackendPanelLauncher.exe` identity is not yet
pinned. Capturing that hash is the next payload gate.

## Installer technology

The ownership/lifecycle requirements in this document remain valid, but the
installer authoring tool is **not yet locked** because packaging implementation
is deferred until the release runtime is finalized.

Required properties of the eventual toolchain:

- x64 per-machine installation;
- elevated machine registry/file ownership;
- deterministic upgrade/rollback/uninstall;
- direct authored ASIO/COM registry state;
- no mandatory paid signing/service dependency;
- acceptable licensing for the owner's intended distribution model.

WiX remains a candidate because MSI gives strong transactional semantics, but
WiX v6/v7 binary releases participate in the Open Source Maintenance Fee model.
No WiX download/use/payment is assumed or required at this stage.

Alternative free/no-mandatory-fee authoring options may be evaluated when
Phase 4 implementation resumes.

The product lifecycle contract below is intentionally tool-independent where
possible.

References already reviewed:

- https://learn.microsoft.com/windows/win32/msi/windows-installer-best-practices
- https://learn.microsoft.com/windows/win32/msi/rollback-installation
- https://learn.microsoft.com/windows/win32/msi/major-upgrades
- https://github.com/wixtoolset/wix/releases

## Package identity

Product display name:

```text
InlineEQ ASIO
```

Stable MSI UpgradeCode:

```text
{6FC8F889-B702-5B13-BAD3-42DCE016E776}
```

This GUID is pinned and must never be regenerated for the same product line.

Rules:

- x64 package only;
- `Scope="perMachine"`;
- elevation required;
- new ProductCode for each distributable major-upgrade package;
- package version must change in one of the first three MSI version fields for
  every distributable upgrade;
- no same-version upgrade packages;
- downgrades blocked;
- no forced reboot in normal operation.

The public release version and final Publisher/Manufacturer display string are
still **Unknown** and must be fixed before the first release-candidate MSI.

## Major-upgrade strategy

Use a major upgrade and schedule removal of the prior MSI product
`afterInstallInitialize`.

Reason:

- the old package is removed inside the installer transaction;
- if the new installation fails, Windows Installer can roll the old package
  removal back;
- it permits more package-layout evolution than late
  `afterInstallExecute` scheduling.

Do not use `afterInstallValidate`, because failure after early removal can
leave neither version installed. Do not use `afterInstallFinalize`, because
the old product removal is outside the install transaction.

Downgrade failure is mandatory. Removal failures during upgrade are fatal.

## Installed file layout

Target directory:

```text
%ProgramFiles%\InlineEQ ASIO\
```

MSI-owned v1 payload:

```text
InlineEqAsioProxy.dll
InlineEqControlPanel.exe
InlineEqBackendPanelLauncher.exe
InlineEqReleaseManifest.json
LICENSE.txt
THIRD_PARTY_NOTICES.txt
presets\
  DT770-Oratory1990.json
```

The control panel, proxy and backend-panel launcher remain in one directory.
This preserves the current module-relative launcher/preset lookup.

Do **not** install:

- build probes;
- static libraries;
- PDB/build intermediates;
- `DT770-PreampMinus6.json` or other test fixtures;
- PowerShell development registration scripts;
- the Steinberg ASIO SDK;
- Yamaha binaries/installers;
- Equalizer APO binaries;
- Voicemeeter binaries.

A Start Menu shortcut to `InlineEqControlPanel.exe` is MSI-owned. No desktop
shortcut and no automatic startup entry are installed by default.

## Release manifest

`InlineEqReleaseManifest.json` is generated from a reviewed payload, not from
unverified build-directory contents.

It must contain at least:

- product/package version;
- source repository commit(s);
- SHA256 and byte count for every installed executable/DLL/preset;
- proxy CLSID;
- canonical ASIO name;
- installer technology/version;
- architecture;
- build timestamp in UTC;
- schema version for the manifest.

The MSI build must fail if any staged payload hash differs from the reviewed
manifest.

## Machine-owned registry state

The MSI directly authors registry state. It does **not** call
`DllRegisterServer`, `DllUnregisterServer` or `regsvr32`.

Canonical 64-bit COM registration:

```text
HKLM\SOFTWARE\Classes\CLSID\{2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}
    (Default) = InlineEQ ASIO

HKLM\SOFTWARE\Classes\CLSID\{2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}\InprocServer32
    (Default) = %ProgramFiles%\InlineEQ ASIO\InlineEqAsioProxy.dll
    ThreadingModel = Apartment
```

Canonical 64-bit ASIO registration:

```text
HKLM\SOFTWARE\ASIO\InlineEQ ASIO
    CLSID = {2CF1E84C-3AC5-4A4D-9B9F-7C39DA21E801}
    Description = InlineEQ ASIO
```

Legacy entry to remove transactionally during install/upgrade:

```text
HKLM\SOFTWARE\ASIO\InlineEQ ASIO Phase1
```

The package must create **no** corresponding 32-bit ASIO/CLSID registration.

Registry entries must be authored as x64 MSI components. The package must not
use Windows Installer SelfReg tables.

## User-owned state

The installer does not own or delete:

```text
HKCU\Software\InlineEQ ASIO
    BackendCLSID
    BackendName
```

Existing valid backend selection survives install, repair, upgrade and
uninstall.

On a first install where this key does not exist, the installer does not guess
a backend. The user selects an installed backend in the InlineEQ control panel.

The installer also does not own arbitrary user-saved preset files.

Current transient Apply staging:

```text
%LOCALAPPDATA%\InlineEQ\Staging\live-preset-<pid>.json
```

is runtime-created ephemeral per-user state. The per-machine MSI neither
depends on nor enumerates/deletes other users' LocalAppData.

## Existing ASIO backend detection

Preflight enumerates the 64-bit:

```text
HKLM\SOFTWARE\ASIO
```

catalog and excludes InlineEQ's own CLSID.

Results:

- one or more backends: report available choices;
- zero backends: warn, but allow installation because hardware/driver may be
  installed later;
- ambiguous/corrupt ASIO registration: report exact keys; do not silently
  repair third-party drivers.

Backend selection remains a control-panel/user-state operation, not an
installer choice.

## Existing InlineEQ registration classification

Before install/upgrade/uninstall, audit both 64-bit and 32-bit registry views.

Classify the machine as one of:

1. **Clean:** no InlineEQ registration.
2. **Recognized manual canonical:** canonical InlineEQ ASIO/CLSID registration
   points to an exact reviewed Phase 3 artifact.
3. **Recognized legacy:** legacy `InlineEQ ASIO Phase1` registration.
4. **Installed MSI:** registration points to the MSI-owned Program Files path.
5. **Ambiguous/stale:** duplicates, 32-bit entries, same CLSID at conflicting
   paths, unknown InlineEQ DLL hash, or canonical+legacy state not matching a
   recognized migration scenario.

Fresh install and recognized migrations are allowed.

Ambiguous/stale state fails closed and prints the exact conflicting
keys/paths/hashes. The installer must never guess which registration to delete.

A successful migration from a manually registered development build does not
delete the old development binary. It only transfers machine registration to
the MSI-owned Program Files path.

If installation fails, the pre-install registration state must be restored.
After a later intentional uninstall, no manual/legacy registration is
resurrected automatically.

## Active-runtime/file-in-use policy

Install, upgrade, repair and uninstall must not replace/remove the ASIO DLL
while an InlineEQ backend instance is active.

The implementation must combine:

- Windows Installer/Restart Manager file-in-use handling for MSI-owned binaries;
- an InlineEQ-specific read-only preflight against the existing runtime/backend
  ownership surfaces, including
  `Local\InlineEQBackendInstanceOwner_v1` and runtime control objects.

Policy:

- prompt/instruct the user to close ASIO hosts;
- silent mode fails with a deterministic nonzero exit code;
- never force-terminate Potato, a DAW, Yamaha software or another ASIO host;
- do not defer proxy replacement to reboot as the normal upgrade mechanism.

## Equalizer APO / Voicemeeter integration

InlineEQ no longer requires Equalizer APO or Voicemeeter startup integration to
operate as the ASIO proxy.

Installer v1 therefore uses the safest reversible policy:

- detect/report relevant existing integration if an exact supported detector is
  implemented;
- **make no automatic Equalizer APO or Voicemeeter configuration change by
  default**;
- never delete third-party configuration;
- never reinstall/uninstall third-party software;
- any future optional cleanup/integration feature must be explicitly opted in,
  capture the exact pre-change state, and provide deterministic restore.

This satisfies the first installer release without reintroducing the previously
isolated environment-instability branch into product installation.

## Preset/config migration

Factory presets in Program Files are MSI-owned and may be updated by a package
upgrade.

User-authored presets are not overwritten or removed.

`HKCU\Software\InlineEQ ASIO` remains user-owned and is preserved.

If a future schema migration changes user configuration, it must be versioned
and performed by application code or a separately audited migration step; the
MSI must not infer semantic changes from raw registry values.

## Repair

MSI repair must restore:

- missing/corrupt MSI-owned binaries;
- factory preset;
- canonical machine registry entries;
- Start Menu shortcut;
- installed release manifest.

Repair must not overwrite:

- backend selection in HKCU;
- user presets;
- LocalAppData runtime files;
- third-party audio configuration.

## Uninstall

Uninstall removes all MSI-owned:

- Program Files payload;
- Start Menu shortcut;
- canonical InlineEQ ASIO registration;
- canonical InlineEQ COM registration.

It also ensures the legacy `InlineEQ ASIO Phase1` ASIO key is absent.

Uninstall preserves:

- `HKCU\Software\InlineEQ ASIO`;
- user-saved presets outside Program Files;
- LocalAppData state;
- Yamaha/Steinberg software;
- Voicemeeter;
- Equalizer APO.

A future explicit "purge user settings" operation may be added separately, but
is not part of MSI uninstall v1.

## Interrupted-install and rollback requirements

Standard MSI file/registry operations must remain inside the Windows Installer
transaction.

Avoid state-changing custom actions. If one later becomes unavoidable, it must
have an explicit rollback action before it is accepted.

Injected-failure testing must prove:

- failed fresh install leaves no partial InlineEQ registration/files;
- failed migration restores the pre-install manual/legacy registration;
- failed major upgrade restores the previous installed product;
- HKCU backend configuration is unchanged throughout.

## Silent deployment

The MSI must support standard Windows Installer quiet operation.

No required configuration may exist only in wizard UI.

Backend selection is deliberately excluded from MSI configuration, so a silent
installation can complete without choosing hardware.

Post-install configuration can be performed later through the control panel.

## Code signing / SmartScreen policy

Release v1 is allowed to ship **unsigned**.

There is no requirement to:

- purchase a Microsoft/third-party code-signing certificate;
- enroll in Microsoft Store;
- create a Microsoft Store developer account;
- block release on SmartScreen reputation.

Expected consequence: Windows may display Unknown Publisher / SmartScreen
warnings for downloaded unsigned installer/application binaries.

This is accepted as a distribution tradeoff.

Release integrity will instead be documented with:

- repository release tags/commits;
- SHA256 checksums;
- `InlineEqReleaseManifest.json`;
- reproducible file/registry audits.

Checksums provide integrity verification, not publisher authentication.

No claim is made that SmartScreen reputation will improve on any guaranteed
schedule.

If signing is added voluntarily in the future, signed files become new binary
identities and their post-signing hashes must be pinned separately.

## Branding/resources

Before release-candidate packaging, add original project-owned resources:

- InlineEQ application icon;
- MSI/Add-Remove-Programs icon where supported;
- version information;
- Publisher/Manufacturer string;
- license/notices files.

Do not derive the icon from Yamaha, Steinberg, Voicemeeter or another
third-party vendor mark.

No branding asset currently exists in the repository.

## Acceptance matrix

Every first installer candidate must cover at least:

| Scenario | Required result |
| --- | --- |
| Payload hash mismatch | build fails before MSI creation |
| Fresh install | files + canonical x64 ASIO/COM registration correct |
| No ASIO backend installed | install succeeds with warning; runtime remains unconfigured |
| Existing valid HKCU backend | preserved byte/registry-value equivalent |
| Recognized manual canonical migration | registration moves to Program Files; dev files untouched |
| Recognized legacy Phase1 migration | canonical registration created; legacy ASIO key absent |
| Ambiguous/stale registration | install fails closed with exact conflict report |
| Active InlineEQ/ASIO host | install/upgrade/uninstall blocked; no forced termination |
| Repair | MSI-owned files/registry restored; user state preserved |
| Major upgrade success | new version active; one canonical registration |
| Injected major-upgrade failure | previous installed version restored |
| Downgrade attempt | blocked |
| Silent install | succeeds without backend selection |
| Uninstall | MSI-owned files/registry removed; user/third-party state preserved |
| Registry audit | Registry64 exactly canonical; Registry32 empty |
| Reinstall after uninstall | behaves as clean install while preserved HKCU config remains available |

## Build-time and postflight gates

The packaging pipeline must emit deterministic machine-readable gates such as:

```text
PHASE4_PAYLOAD_MANIFEST=PASS
PHASE4_PAYLOAD_HASHES=PASS
PHASE4_MSI_BUILD=PASS
PHASE4_MSI_ARCH=x64
PHASE4_MSI_SCOPE=perMachine
PHASE4_SELFREG_ABSENT=PASS
PHASE4_REGISTRY_AUTHORING=PASS
PHASE4_LEGACY_REMOVAL_AUTHORING=PASS
PHASE4_DOWNGRADE_BLOCK=PASS
PHASE4_UPGRADE_ROLLBACK_SCHEDULE=afterInstallInitialize
```

After install/repair/upgrade/uninstall, reuse/extend the existing
`Audit-InlineEqRegistration.ps1` checks instead of creating an unrelated
registration truth model.

## Design result

**Confirmed:** Phase 4 installer/lifecycle requirements are now bounded.

**Strongly supported:** an x64 per-machine MSI is the correct Windows ownership
model because InlineEQ must own HKLM ASIO and machine COM registration.

**Unknown:** exact final launcher SHA256, public release version,
Publisher/Manufacturer string, original icon/resources, and owner acceptance of
the current WiX v7 OSMF/EULA.

## Deferred packaging gate

Do not pin the final installer payload until the UR22mkII release-hardening gate
and the de-cramped-filter design decision are closed.

The generic callback-completion bridge, backend-driven stream configuration,
sample-format generalization, filter-fidelity compatibility mode and headroom
claim gates are already complete.

After `docs/ur22mkii-release-hardening-v1.md` closes, capture the final
runtime/control-panel/launcher identities, select the installer authoring
toolchain, stage the immutable reviewed payload, generate the release manifest,
and implement/test this lifecycle contract.
