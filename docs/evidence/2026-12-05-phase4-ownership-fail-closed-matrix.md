# Phase 4 ownership fail-closed acceptance matrix

Date: 2026-12-05
Status: PASS

Accepted setup identity:

~~~text
bytes 520389
SHA256 A7E5BE92E6F12F5537616C51DED2E7AB05A81F90057930E92CC84BA5281CFFDF
~~~

Pre-test canonical registration audit passed.

## Case 1 - unexpected non-owned Program Files content

A synthetic non-owned file was added under the otherwise valid installer-owned
Program Files root.

~~~text
UNKNOWN_FILE_EXIT=40
UNKNOWN_FILE_STILL_PRESENT=True
UNKNOWN_FILE_USER_STATE_UNCHANGED=True
REGISTRATION_CLASSIFICATION=InstalledRelease
FAIL code=40 message=Installed release contains an unexpected non-owned file: InlineEQ-OWNERSHIP-FAIL-CLOSED-PROBE.txt
~~~

After removing only the synthetic file:

~~~text
UNKNOWN_FILE_USER_STATE_RESTORED=True
UNKNOWN_FILE_FILES_RESTORED=True
UNKNOWN_FILE_ARP_RESTORED=True
UNKNOWN_FILE_SHORTCUT_RESTORED=True
INLINEEQ_REGISTRATION_AUDIT=PASS
UNKNOWN_FILE_RESIDUE_COUNT=0
~~~

## Case 2 - unexpected Registry32 InlineEQ registration

A synthetic canonical-looking InlineEQ ASIO key was added in Registry32.

~~~text
REGISTRY32_EXIT=40
REGISTRY32_SYNTHETIC_STATE_STILL_PRESENT=True
REGISTRY32_USER_STATE_UNCHANGED=True
REGISTRATION_CLASSIFICATION=Ambiguous
FAIL code=40 message=Ambiguous/stale InlineEQ registration: InlineEQ registration exists in Registry32.
~~~

After removing only the synthetic Registry32 state:

~~~text
REGISTRY32_USER_STATE_RESTORED=True
REGISTRY32_FILES_RESTORED=True
REGISTRY32_ARP_RESTORED=True
REGISTRY32_SHORTCUT_RESTORED=True
INLINEEQ_REGISTRATION_AUDIT=PASS
REGISTRY32_RESIDUE_COUNT=0
~~~

## Case 3 - installed CLSID redirected outside installer ownership

Registry64 InprocServer32 was temporarily redirected from the owned installed
proxy to a synthetic unknown DLL path.

~~~text
UNKNOWN_INPROC_EXIT=40
UNKNOWN_INPROC_SYNTHETIC_STATE_UNCHANGED=True
UNKNOWN_INPROC_USER_STATE_UNCHANGED=True
REGISTRATION_CLASSIFICATION=Ambiguous
FAIL code=40 message=Ambiguous/stale InlineEQ registration: Installed release CLSID points outside its owned Program Files proxy path.
~~~

After restoring only the synthetic InprocServer32 value:

~~~text
UNKNOWN_INPROC_USER_STATE_RESTORED=True
UNKNOWN_INPROC_FILES_RESTORED=True
UNKNOWN_INPROC_ARP_RESTORED=True
UNKNOWN_INPROC_SHORTCUT_RESTORED=True
INLINEEQ_REGISTRATION_AUDIT=PASS
UNKNOWN_INPROC_RESIDUE_COUNT=0
~~~

## Final state

~~~text
FINAL_USER_STATE_UNCHANGED=True
FINAL_FILES_UNCHANGED=True
FINAL_ARP_UNCHANGED=True
FINAL_SHORTCUT_UNCHANGED=True
FINAL_FAILCLOSED_RESIDUE_COUNT=0
INLINEEQ_REGISTRATION_AUDIT=PASS
~~~

## Decision

All bounded final ownership ambiguity cases are **PASS**. The installer fails
closed on unexpected Program Files content, unexpected Registry32 InlineEQ
state, and an installed CLSID path outside installer ownership without
silently deleting or adopting unknown state.
