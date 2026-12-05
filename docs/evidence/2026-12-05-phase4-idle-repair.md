# Phase 4 installed-release idle repair acceptance

Date: 2026-12-05
Status: PASS

## User-state baseline

~~~text
BackendName   Yamaha Steinberg USB ASIO
BackendCLSID  {CB7F9FFD-A33B-48B2-8BC0-437D94F37142}
PresetPresent True
PresetBytes   1069
PresetSHA256  DE4626D9ABFE1EE8C8B0E48581DB8BDD365E5F0D212B5843473E188E80CE191C
~~~

## Deliberate installer-owned drift

Before drift:

~~~text
THIRD_PARTY_NOTICES.txt SHA256
140546CB3F046B7817E9D1279103B4D693A657FB904E207480A47CB77BC3DC11
shortcut present True
~~~

The notice file was deliberately replaced with bounded ASCII test content and
the installer-owned Start Menu shortcut was removed.

Observed:

~~~text
NOTICE_DRIFT_SHA256=799EDF8698557282A5007EB3BE57952A5A689AF26ABD631628B13BF380B6F3F4
NOTICE_DRIFT_PRESENT=True
SHORTCUT_AFTER_DRIFT=False
~~~

## Repair

The exact accepted setup candidate was rerun silently while all ASIO hosts and
control panels were idle.

~~~text
IDLE_REPAIR_EXIT=0
REPAIR_USER_STATE_UNCHANGED=True
REPAIRED_NOTICE_BYTES=2258
REPAIRED_NOTICE_SHA256=140546CB3F046B7817E9D1279103B4D693A657FB904E207480A47CB77BC3DC11
REPAIRED_NOTICE_PASS=True
REPAIRED_SHORTCUT_PRESENT=True
~~~

Canonical registration audit:

~~~text
Registry64 canonical
Registry32 empty
STALE_REGISTRATION_COUNT=0
INLINEEQ_REGISTRATION_AUDIT=PASS
~~~

Transaction log:

~~~text
REGISTRATION_CLASSIFICATION=InstalledRelease
REPAIR_OWNERSHIP_LEDGER=STAGED_ACCEPTED_V039
EXISTING_INSTALLED_RELEASE_OWNERSHIP=VERIFIED
INSTALLED_VERSION=0.39.0 REQUESTED_VERSION=0.39.0 VERSION_COMPARISON=0
CANONICAL_REGISTRATION_AUDIT=PASS
PHASE4_ROLLBACK_CLEANUP=PASS
PHASE4_INSTALL_TRANSACTION=PASS
~~~

No `C:\Program Files\InlineEQ ASIO.__*` residue remained.

Note: `PHASE4_REPAIR_DRIFT_COUNT` is transaction stdout, not a
`Write-InstallerLog` line, so it is not expected in a later grep of the log.
The deliberate before/after file hash provides direct drift/repair evidence.

## Decision

Installed-release idle repair is **PASS**. The transaction restored owned drift
while preserving the exact external user-state fingerprint, canonical machine
registration and clean transaction lifecycle.
