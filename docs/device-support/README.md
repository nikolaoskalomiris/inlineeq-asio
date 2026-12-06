# InlineEQ device-support workspace

This directory is the durable engineering workspace for testing, qualifying,
and, when justified, adapting additional audio interfaces for InlineEQ.

It is intentionally separate from README.md. A device dossier records
development evidence and unresolved engineering questions; it is not a public
compatibility promise.

## Operating model

Use one dossier per physical interface or driver family. Start from
template.md.

Every material claim must retain one of these evidence levels:

- **Confirmed** - established by exact source/package inspection, deterministic
  probe output, or owner runtime evidence.
- **Strongly supported** - multiple independent observations agree, but the
  exact condition has not been measured directly.
- **Hypothesis** - plausible explanation requiring a bounded test.
- **Unknown** - material fact not established.

Do not rewrite an old observation to fit a newer theory. Record the new
evidence and change the current conclusion explicitly.

## Preferred investigation order

1. Establish a clean Windows baseline before installing vendor software.
2. Record USB/PnP identities, bound services, INFs and endpoint behavior.
3. Inspect any vendor installer statically before executing it.
4. Identify the smallest user-mode components required for ASIO.
5. Query the ASIO contract directly: channels, sample rates, buffer constraints,
   sample formats, latency and control-panel behavior.
6. Validate the device directly before inserting InlineEQ.
7. Validate host -> InlineEQ -> backend behavior.
8. Treat live control-panel/reconfiguration behavior as a separate lifecycle
   surface from steady-state audio.
9. Only consider custom WinUSB/kernel/firmware work when evidence shows the
   inbox Windows path cannot provide the required function.

## Packaging rule

Do not commit or redistribute third-party vendor binaries merely because they
are technically sufficient. Record hashes, versions and extraction provenance
instead. Any eventual helper installer must have a separate redistribution and
licensing review.

## Current dossiers

- [Lexicon Alpha USB](lexicon-alpha.md) - characterization closed; minimal x64
  ASIO registration and 44.1/48 kHz streaming work. The vendor panel is stable
  in Cubase 14 but incompatible with Voicemeeter's panel lifecycle.

## Relationship to the main project

Device dossiers may discover general InlineEQ lifecycle defects. When a finding
is shown to be backend-independent, promote it to the appropriate general
design/evidence document instead of leaving it device-specific.

The existing intermittent Voicemeeter/InlineEQ stream-loss investigation is an
example: do not classify it as a Lexicon defect merely because the Alpha also
exposes a stop/restart symptom.


## Device prioritization

Do not turn this workspace into an unbounded compatibility catalog.

Prefer hands-on work in this order:

1. devices physically available for repeatable testing;
2. devices for which a user can supply bounded runtime evidence;
3. devices whose driver architecture exposes a concrete InlineEQ compatibility
   gap or useful new capability;
4. public-spec research only as a candidate inventory, clearly marked
   unvalidated.

Do not prioritize by connector label alone. USB 2.0, USB 3.x, USB-C and
Thunderbolt describe transport/connector choices, not the ASIO buffering,
clocking or DSP contract by themselves. FireWire is a distinct legacy transport
but still requires device/driver-specific characterization.

The current reference-development priority remains the known-good
UR22mkII/Yamaha Steinberg USB ASIO path and preservation of correct low-latency
InlineEQ behavior. Future device ports should be opened only when there is
hardware or owner-supplied evidence to close the test loop.
