# InlineEQ ASIO Phase 3 Listen + bypass v0.33

Status: **Phase 3 complete; Yamaha 96 kHz / 64-sample runtime and final Light/Dark control-panel UI accepted**

This snapshot is copied from the frozen v0.31 staged-live publication tree. It
preserves the already-validated Apply semantics while adding the owner-approved
Phase 3 playback controls:

- compact upper-right EQ `ON` / `OFF` hard-bypass control;
- requested and callback-applied bypass state remain distinct;
- `Apply to Playback` is shortened to `Apply` and moved to the bottom action
  area;
- adjacent toggleable `Listen` audition control;
- preset row returns to local-only `[preset] [Open] [Reset] [Save]`;
- Listen ON publishes accepted local model changes through an in-memory preview
  protocol;
- Listen OFF restores the last committed runtime parameter bank;
- Apply remains the only operation that replaces the committed playback
  baseline;
- Apply is disabled while Listen is active;
- a named Listen-owner mutex prevents two control panels from auditioning at
  the same time;
- the non-realtime proxy worker monitors that owner and restores committed
  playback automatically if the Listen-owning panel exits/crashes;
- preview submission is latest-value-wins and driven by one fixed 34 ms GUI
  timer (about 29.4 control updates/second maximum);
- no preview update writes a JSON staging file;
- preview validation and coefficient preparation run on the existing
  non-realtime control worker;
- the audio callback still receives only prepared immutable parameter banks;
- preview coefficient changes preserve IIR state; Apply/restore retain the
  existing one-time state-reset policy when the coefficient signature changes;
- no audio FIFO or additional audio transport buffering is introduced.

Realtime callback delta from v0.31 is deliberately bounded: the existing
generation/signature-change reset condition additionally reads the immutable
bank field `resetStateOnGenerationChange`. No callback-side allocation, lock,
wait, filesystem/registry access, GUI call or blocking IPC is added.

The v0.31 Apply path remains disk-backed and durable by design. Listen does not
reuse that path; its payload is fixed-size shared memory plus an event to the
non-realtime worker.

Build validation adds `InlineEqPreviewControlProbe.exe`, which must report:

```text
PREVIEW_WIRE_PAYLOAD=PASS
PREVIEW_COMMIT_RESTORE=PASS
PREVIEW_CONTROL_LOGIC=PASS
```

Do not register the v0.33 proxy until the clean owner build and all inherited
self-tests pass. After that, registration/live validation must be a controlled
successor test with deterministic rollback to the validated v0.12 proxy.

The remainder of this README describes inherited v0.31/v0.30/v0.29/v0.28 behavior.

It removes repaint churn observed during otherwise-correct graph dragging without
changing layout, colors, DSP, model semantics or runtime behavior:

- drag/wheel updates mutate only the affected filter-table row instead of
  deleting and rebuilding the complete list view on every interaction tick;
- the filter Type combo is only reselected when its value actually changes;
- static/edit text is only rewritten when the formatted string changes;
- intermediate drag frames update the response curve but defer full
  status/headroom text refresh until mouse release;
- Direct2D plot invalidation does not request a redundant background erase
  because the plot renderer already clears the entire render target.

It adds the missing roadmap-required local mouse-wheel Q interaction:

- wheel input is accepted only while the pointer is over a plot band handle;
- hovering a different handle selects that filter before applying Q;
- wheel up increases Q by a 5% multiplicative step and wheel down decreases Q
  by the reciprocal step;
- Q is canonicalized to 3 decimals after every wheel step and constrained to
  the schema-v1 range, with a minimum canonical Q of 0.001 and maximum 100;
- high-resolution/partial wheel deltas are accumulated until a standard
  `WHEEL_DELTA` step is reached;
- frequency, gain and filter type are preserved exactly;
- table, numeric editors, preset dirty state, response curve and headroom refresh
  immediately after each accepted Q step;
- this remains GUI-local and performs no live-preset publication or ASIO work.

It adds deterministic numeric editor normalization without changing the frozen
v0.25 visual design:

- Frequency is canonicalized to 1 decimal place;
- Gain is canonicalized to 1 decimal place;
- Q is canonicalized to 3 decimal places;
- Preamp is canonicalized to 1 decimal place;
- valid alternate spellings such as `-1`, `-0.70`, `2`, or scientific
  notation are reformatted on edit focus loss without committing the preset;
- Update band / Update preamp commit the same canonical numeric value that the
  editor displays, preventing hidden extra precision from being serialized;
- normalization rounds to the canonical precision but never silently clamps an
  out-of-range value;
- raw and normalized values must both satisfy the existing schema-v1 bounds.

It unifies selection presentation across the editor's data controls:

- remove Windows accent-blue selection from the filter table and combo popup lists;
- use the same inverse monochrome selection language as the EQ plot handle:
  near-white selection with dark text in dark mode, and charcoal selection with
  white text in light mode;
- apply that behavior consistently to the filter table, ASIO Device dropdown,
  EQ Preset dropdown and filter Type dropdown;
- keep collapsed combo surfaces, focus borders, button focus behavior and all
  editor semantics unchanged.

It adds a restrained light-mode interaction palette while preserving the
accepted dark-mode palette unchanged:

- introduce a muted slate-blue accent family only for light-mode interaction;
- custom-paint light-mode buttons so enabled buttons remain neutral at rest,
  while hover/focus/press states use a soft slate tint and muted slate border
  instead of the bright Windows accent-blue treatment;
- change selected filter-table/combo items from near-black to a pale slate-blue
  selection surface with dark text;
- change the light-mode response curve and selected EQ handle from near-black to
  the same muted slate-blue accent;
- keep the plot grid, axes, background, unselected handle fill and all dark-mode
  colors unchanged.

It closes the remaining control-metrics inconsistencies:

- custom-paint the collapsed surfaces of all three editor combo boxes in both
  light and dark modes so focus never falls back to the Windows accent-blue
  frame;
- subclass each combo's popup-list window and repaint its non-client frame with
  the neutral InlineEQ/system-shadow border instead of the Windows accent color;
- custom-paint the static text bands with DPI-scaled 6-DIP horizontal inset and
  true single-line vertical centering;
- preserve centered notices, path ellipsis and the existing light/dark surface
  colors while regularizing text metrics across title, labels, backend state,
  preset summary/path, plot label and preset status.

It also removes the last status/presentation clutter:

- suppress the native focused list-view selection state so the filter table never
  falls back to Windows accent blue after a click;
- remove the redundant textual plot-range strip under the response graph; the
  graph axes remain the authoritative range display;
- replace implementation-oriented status wording with audio-engineering terms:
  `Preset`, `Sample Rate`, `Headroom`, and `Recommended Preamp`;
- replace the previous "published to audio" notice with the direct operational
  statement: `Preset editing only - changes are not applied to playback.`

- dynamically follow the documented Windows app light/dark preference;
- keep the accepted v0.19 Common Controls v6 rendering unchanged in light mode;
- render the complete control-panel client area with a restrained neutral dark palette in dark mode;
- use documented `DWMWA_USE_IMMERSIVE_DARK_MODE` for the standard title bar;
- repaint Direct2D response geometry, static/edit/list surfaces, buttons, combos and the filter-table header without private `uxtheme.dll` dark-mode hooks;
- re-read the app color preference on `WM_SETTINGCHANGE` and `WM_THEMECHANGED` so an open panel follows Windows mode changes.

- center the numeric Nyquist label on the exact right-edge boundary line, matching the left-edge label geometry;
- use the normal arrow over inert plot background and the standard 2D move cursor only over draggable band handles / during drag;

- stock Win32 controls opt into Microsoft.Windows.Common-Controls v6 visual styles through the executable manifest dependency, so disabled captions use the themed renderer instead of the legacy classic/GDI disabled-text path;
- the right-edge Nyquist frequency label is numeric-only (for example `48k` at 96 kHz) and no longer appends the redundant `Nq` suffix;

- Direct2D response geometry is now computed in DIPs from the render target;
- Win32 physical-pixel mouse coordinates are converted to DIPs before plot
  hit-testing and dragging;
- plot labels/curve/handles therefore inherit the actual resized child surface
  on DPI-scaled Windows desktops;
- user-facing wording is updated to:
  `ASIO Device`, `Apply`, `EQ Preset`, `Open`, `Reset`, `Save`;
- EQ Preset controls are ordered:
  `[dropdown] [Open] [Reset] [Save]`;
- Save is a real local schema-v1 operation backed by the reusable preset
  service and a Windows Save dialog;
- successful Save reloads the file as the new clean baseline;
- Reset remains separate and restores the current baseline in memory.

The reusable preset service adds deterministic JSON serialization and an
atomic same-directory temporary-file replacement path.

The control-services self-test now emits:

```text
PRESET_JSON_WRITE_TESTS=PASS
```

The inherited v0.31 Apply action remains the committed publication path. v0.33
adds requested/applied bypass UI and transient Listen preview; hardware
control-panel launch remains a later Phase 3 step.

The corrected v0.33 proxy is now the registered validation candidate after the
clean-build and canonical-registration gates passed. The validated v0.12 proxy
remains the deterministic emergency rollback target. Do not treat v0.33 as
runtime-approved until its fresh baseline, Listen-rate and rollback gates pass.


## Canonical ASIO identity migration

Before the first v0.33 live registration, the provisional public identity was
removed from this successor.

v0.33 now registers and reports exactly:

```text
InlineEQ ASIO
```

This applies to:

- the HKLM `SOFTWARE\ASIO` key name;
- the ASIO registry Description;
- the COM class description;
- `IASIO::getDriverName()`.

Registration uses the existing stable InlineEQ CLSID, writes the canonical
identity first, then removes the legacy:

```text
InlineEQ ASIO Phase1
```

If the legacy key cannot be removed, `DllRegisterServer` fails. The
PowerShell registration wrapper independently verifies that the canonical key
exists and the legacy key does not.

`unregister-proxy.ps1` removes both canonical and legacy ASIO keys.

`rollback-to-v0.12.ps1` is intentionally an emergency compatibility rollback:
it removes the canonical key and restores the validated v0.12 binary and its
historical `InlineEQ ASIO Phase1` identity.

The earlier successful v0.33 build with proxy SHA256
`EBE6A3E88FC3D618BD4987BAB60F4F978CCAD2E7DC9C76653D3FAD29186DD7B4`
predates this identity migration and **must not be registered**.

A fresh build is mandatory. The build emits
`InlineEqBuildIdentity.txt`; registration refuses to proceed unless that
manifest says `CANONICAL_ASIO_NAME=InlineEQ ASIO` and its proxy SHA256 matches
the DLL being registered.


## Listen duplicate-publication hardening

The first live Listen-on observation preserved committed state but showed
excess preview generation churn. v0.33 source now suppresses an identical
preview payload when the same preview is already active, and backend/status
refresh no longer marks the EQ model dirty.

The preview build probe additionally reports:

```text
PREVIEW_DUPLICATE_SUPPRESSION=PASS
```

Further Listen validation requires a fresh build of this corrected source.


## Live hardware-panel successor

The first step-7 build safely disabled hardware-panel launch while an InlineEQ
backend was allocated. Owner validation rejected that UX requirement.

The current source instead routes `Hardware Panel` to the backend instance
already owned by the live proxy, using a message-only dispatcher created on the
backend initialization thread. When no InlineEQ runtime exists, the standalone
helper remains the fallback.

Build acceptance adds:

```text
BACKEND_PANEL_LIVE_CONTROL_TESTS=PASS
```

The realtime EQ and buffer-forwarding bodies are unchanged.

Current DSP capability is still exactly 96 kHz. Live panel validation must not
change sample rate or buffer size until the later runtime-generalization work.


### Live-instance successor build identity

The clean owner build passed
`BACKEND_PANEL_LIVE_CONTROL_TESTS=PASS` and every inherited gate.

```text
PROXY_SHA256=83EC24F5F305C797D78D7DC9144E7E1DC26E734AFE6348259E833B1F90FF7E59
PROXY_BYTES=252928
```

Do not treat step 7 as accepted until this exact binary is registered and the
Yamaha hardware panel opens from the live backend while 96 kHz / 64-sample
playback remains clean.


## Phase 3 accepted runtime milestone

The final Phase 3 Yamaha control-panel/runtime acceptance is pinned to:

```text
source build commit 493a383f39a9bd7499bf5ff56d4271919a00da63
InlineEqAsioProxy.dll SHA256 83EC24F5F305C797D78D7DC9144E7E1DC26E734AFE6348259E833B1F90FF7E59
bytes 252928
```

At Yamaha 96 kHz / 64 samples, the standalone InlineEQ control panel and
repeated live Yamaha hardware-panel open/close remained audibly clean with
zero callback deadline misses. Callback count advanced continuously while all
bank-switch/bypass/state-reset counters stayed unchanged.

This is the frozen runtime baseline for subsequent UI-only refinement. Any UI
successor must preserve the accepted DSP, callback, Apply/Listen/bypass,
hardware-panel and routing semantics unless explicitly reopened.


## Post-acceptance UI refinement v1

The accepted proxy/runtime remains frozen at:

```text
SHA256 83EC24F5F305C797D78D7DC9144E7E1DC26E734AFE6348259E833B1F90FF7E59
```

The current source contains an owner-requested UI-only successor documented in
`docs/phase3-ui-refinement-v1.md`.

Use `build-ui.ps1` for this inspection pass. It builds the panel into
`build-ui-x64`, runs UI/model presentation probes and fails if a proxy DLL is
produced. The registered accepted ASIO proxy does not need to be unregistered or
replaced.

The UI successor removes visible development-status bands, simplifies and
rebalances layout, normalizes sample-rate text, moves the hardware-panel and
Listen/Apply controls, aligns editor fields, renames the graph caption, and
removes persistent click focus outlines.


### UI-only build result

The isolated UI successor build passed all presentation/model gates and
confirmed no proxy DLL was generated.

```text
UI_ONLY_BUILD=PASS
UI_ONLY_PROXY_ARTIFACT=ABSENT
InlineEqControlPanel.exe SHA256 35E9D624BD597C90F81E556AA0DAB9E744F40382F742206A1F77E302A380FB61
```

The accepted ASIO runtime remains unchanged and registered at
`83EC24F5...7E59`. Launch the panel from `build-ui-x64\Release` for visual
inspection; do not register anything from the UI-only build.


### UI visual balance pass 2

After owner inspection of the first UI-only candidate, the current panel source
adds a second UI-only balance pass:

- list/graph/editor block shifted upward as one unit;
- EQ Graph and Sample Rate/Headroom bands use matching heights;
- numeric edit controls use native-height fields centered in their rows;
- bottom spacing around Listen/Apply is increased;
- live Yamaha hardware-panel windows are promoted to the foreground after a
  user-initiated Hardware Panel request.

These changes are shared across light and dark themes and do not modify the
accepted proxy/runtime.

Re-run `build-ui.ps1`; do not unregister or replace the accepted ASIO proxy.


### UI visual balance pass 2 build result

```text
UI_ONLY_BUILD=PASS
UI_ONLY_PROXY_ARTIFACT=ABSENT
InlineEqControlPanel.exe SHA256 144E5D3F2411A4A36F5ADEC5FCB3339FDE2D72813408FA67E3B8C8A7130EE596
```

This candidate is ready for dark/light visual inspection and Yamaha foreground
verification against the already accepted live proxy.


### UI micro-polish pass 3

The current UI-only source lowers the ASIO Device, EQ Preset and Type dropdown
surfaces by a shared 3-DIP inset so they align with neighboring native-height
fields/buttons.

The filter-list header is now 24 DIPs high in both Light and Dark mode, with
vertically centered labels, to visually match the EQ Graph title band.

Only the control-panel source changed. Re-run `build-ui.ps1`; do not
unregister or replace the accepted ASIO proxy.


### Final UI acceptance

Final UI-only source HEAD:

```text
ae9c5121a77ac5e2a38fb942ce9e3afe749a2417
```

Accepted panel artifact:

```text
InlineEqControlPanel.exe
bytes 349184
SHA256 32FCDEE4666A63B9BBC1B61DEF1EDFBDAA1B83A4046290C2C56A2803FCFF2325
```

All UI-only build/model gates passed and
`UI_ONLY_PROXY_ARTIFACT=ABSENT`.

Owner live-tested both Light and Dark modes, every UI element, and every
implemented control-panel behavior and accepted the panel as stable.

The accepted proxy remains independently frozen at:

```text
InlineEqAsioProxy.dll
SHA256 83EC24F5F305C797D78D7DC9144E7E1DC26E734AFE6348259E833B1F90FF7E59
```

Phase 3 is complete. The repository frontier moves to Phase 4 installer /
lifecycle design.
