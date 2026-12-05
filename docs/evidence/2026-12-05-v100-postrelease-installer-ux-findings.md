# v1.0.0 post-release installer UX findings

Date: 2026-12-05
Status: observed on owner Windows system; next-patch source work started

## Confirmed release/install state

The exact published v1.0.0 setup was installed. Canonical registration audit
passed with one Registry64 InlineEQ ASIO registration, the canonical CLSID
pointing to `C:\Program Files\InlineEQ ASIO\InlineEqAsioProxy.dll`,
Registry32 empty, no legacy key and zero stale registrations.

The owner then obtained working audio for the livestream.

## Preserved preset behavior

The machine still had InlineEQ LocalAppData state. The control panel persistence
contract loads `%LOCALAPPDATA%\InlineEQ\CurrentPreset.json` after initially
selecting the factory Neutral preset. Therefore an existing valid current
preset supersedes Neutral at startup.

The owner closed Voicemeeter and deleted the persisted current-preset file to
return to a clean startup path. A later successful DT770 Apply recreated
`CurrentPreset.json`, confirming that persistence is written by the control
panel Apply path rather than by NSIS installation.

This means the earlier clean-registration baseline must not be described as a
pristine user-state baseline.

## UX requirements accepted for next patch

- Setup must clearly instruct users to close Voicemeeter, DAWs and other ASIO
  hosts before installation.
- After changing the configured backend, users must be told to fully restart
  the ASIO host before streaming.
- Setup must create an all-users Desktop shortcut in addition to the Start Menu
  shortcut.
- Default/silent uninstall must continue to preserve user state.
- Interactive uninstall must offer an explicit, unchecked option to remove the
  current user's `HKCU\Software\InlineEQ ASIO` and
  `%LOCALAPPDATA%\InlineEQ` state for a genuinely clean user-requested
  uninstall.
- User-state deletion must occur only after the machine uninstall transaction
  succeeds.

## Separate unresolved item

The Hardware Panel did not open while Voicemeeter was active during this
livestream-preparation session. The root cause is not yet established. Keep it
separate from installer acceptance until a bounded runtime/control-path test is
performed.
