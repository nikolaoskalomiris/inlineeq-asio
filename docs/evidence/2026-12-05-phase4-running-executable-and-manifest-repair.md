# Phase 4 running-executable and installed-manifest repair acceptance

Date: 2026-12-05
Status: PASS

## Running installer-owned executable exclusion

The installed InlineEQ Control Panel was running while the accepted setup was
invoked silently.

~~~text
RUNNING_PANEL_INSTALL_EXIT=31
RUNNING_PANEL_USER_STATE_UNCHANGED=True
RUNNING_PANEL_FILES_UNCHANGED=True
RUNNING_PANEL_ARP_UNCHANGED=True
RUNNING_PANEL_SHORTCUT_UNCHANGED=True
~~~

Transaction log:

~~~text
REGISTRATION_CLASSIFICATION=InstalledRelease
FAIL code=31 message=Installer-owned executable is running: C:\Program Files\InlineEQ ASIO\InlineEqControlPanel.exe
FINAL_FAILURE=Installer-owned executable is running: C:\Program Files\InlineEQ ASIO\InlineEqControlPanel.exe
~~~

Post-attempt:

~~~text
INLINEEQ_REGISTRATION_AUDIT=PASS
RUNNING_PANEL_RESIDUE_COUNT=0
~~~

Decision: **PASS**.

## Corrupt installed manifest repair

Canonical manifest before corruption:

~~~text
SHA256 859F51AE301C8659E998606F05F61A626F0D71B8E30373400B608C4ED6F7FC34
~~~

The installed manifest was replaced by deliberately invalid JSON.

Observed repair:

~~~text
CORRUPT_MANIFEST_REPAIR_EXIT=0
CORRUPT_MANIFEST_RESTORED=True
CORRUPT_MANIFEST_USER_STATE_UNCHANGED=True
CORRUPT_MANIFEST_FILES_RESTORED=True
CORRUPT_MANIFEST_ARP_RESTORED=True
CORRUPT_MANIFEST_SHORTCUT_RESTORED=True
~~~

Log:

~~~text
REGISTRATION_CLASSIFICATION=InstalledRelease
Existing release manifest could not be parsed: ...
REPAIR_OWNERSHIP_LEDGER=STAGED_ACCEPTED_V039
PHASE4_INSTALL_TRANSACTION=PASS
~~~

Decision: **PASS**.

## Missing installed manifest repair

The restored canonical manifest was then deleted completely before repair.

~~~text
MANIFEST_MISSING_BEFORE_REPAIR=True
MISSING_MANIFEST_REPAIR_EXIT=0
MISSING_MANIFEST_RESTORED=True
MISSING_MANIFEST_USER_STATE_UNCHANGED=True
MISSING_MANIFEST_FILES_RESTORED=True
MISSING_MANIFEST_ARP_RESTORED=True
MISSING_MANIFEST_SHORTCUT_RESTORED=True
INLINEEQ_REGISTRATION_AUDIT=PASS
MANIFEST_REPAIR_RESIDUE_COUNT=0
~~~

Decision: **PASS**.

## Overall decision

The running installer-owned executable exclusion and both installed-manifest
repair paths are **PASS** for the accepted setup candidate.
