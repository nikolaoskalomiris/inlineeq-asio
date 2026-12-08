<p align="center">
  <img
    src="resources/InlineEQ-readme-header-dark.png#gh-dark-mode-only"
    alt="InlineEQ - Clean parametric EQ for ASIO workflows"
    width="888">
  <img
    src="resources/InlineEQ-readme-header-light.png#gh-light-mode-only"
    alt="InlineEQ - Clean parametric EQ for ASIO workflows"
    width="888">
</p>

<p align="center">
  <img
    src="resources/InlineEQ-readme-panel.png"
    alt="InlineEQ ASIO Control Panel"
    width="887">
</p>

InlineEQ ASIO is a low-latency x64 ASIO parametric EQ proxy for Windows.

It appears to an audio application as an ASIO driver, opens the real ASIO
backend selected in **InlineEQ Control Panel**, and applies EQ to the selected
stereo output pair in the existing callback path. The design intentionally
avoids an extra audio FIFO, worker-audio transport thread, or deliberate block
of added latency.

## When to use it

- **ASIO-capable applications:** select **InlineEQ ASIO** directly as the ASIO
  driver.
- **Normal Windows/browser audio:** applications such as browsers do not
  normally output through ASIO directly, so an ASIO routing host is required.
  A validated route is:
  `Windows apps -> Voicemeeter -> InlineEQ ASIO -> hardware ASIO driver`.

InlineEQ is designed to work in front of many installed x64 ASIO drivers
without modifying them. Compatibility cannot be guaranteed for every vendor
driver. Validation has been performed most extensively with Yamaha Steinberg
USB ASIO and a Yamaha UR22mkII.

## Features

- selectable installed ASIO backend;
- selectable stereo output pair;
- 0 to 64 active PK / LSC / HSC parametric filters;
- preamp control;
- Equalizer APO-compatible RBJ/Q filter mode;
- response plot and editable preset table;
- **Listen** preview without committing changes;
- persistent EQ **Apply**;
- EQ bypass;
- live hardware-driver control-panel access;
- backend-driven sample-rate and buffer-size handling;
- multiple PCM ASIO sample formats;
- JSON preset format;
- Equalizer APO text import/export;
- neutral fail-closed startup behavior when no user preset exists.

## Requirements

- 64-bit Windows;
- a compatible x64 ASIO hardware driver, or an ASIO routing workflow such as
  Voicemeeter.

## Installation and first use

1. Download the current installer from
   [GitHub Releases](https://github.com/nikolaoskalomiris/inlineeq-asio/releases).
2. **Close Voicemeeter, DAWs, media players and other applications currently
   using ASIO.** Setup checks registered 64-bit ASIO drivers and blocks the
   installation before machine-state changes if one is already loaded by a
   running process.
3. Run the installer. Start Menu and Desktop shortcuts for **InlineEQ Control
   Panel** are both selected by default and can be disabled independently.
4. Open **InlineEQ Control Panel**.
5. Under **ASIO Device**, choose the real hardware ASIO backend and click its
   **Apply** button.
6. Fully close and restart the ASIO host after changing the backend, then select
   **InlineEQ ASIO** as the host's ASIO driver.
7. Start the audio stream. Live EQ controls such as **Listen**, EQ **Apply** and
   bypass become available when the InlineEQ runtime stream and control
   endpoints are active.
8. Select or edit a preset. Use **Listen** to audition local changes and EQ
   **Apply** to commit them.

If no backend has been configured, InlineEQ fails closed instead of silently
choosing a hardware driver.

## Presets and persistent state

The installer includes:

- `InlineEQ-Neutral.json`;
- `DT770-Oratory1990.json`, a validated DT770 / Oratory1990 example.

InlineEQ also supports user JSON presets and Equalizer APO text
import/export.

The last committed preset is stored in:

~~~text
%LOCALAPPDATA%\InlineEQ\CurrentPreset.json
~~~

That preset is loaded on startup. If it exactly matches a packaged preset, the
Control Panel selects the corresponding packaged preset entry. To return to a
neutral configuration, select `InlineEQ-Neutral.json` and click EQ **Apply**.

## Upgrade and uninstall behavior

Install and upgrade preserve InlineEQ-owned current-user configuration,
including the last committed preset.

Setup refuses to proceed while a registered third-party ASIO backend is loaded
by a running application. This prevents an upgrade from replacing InlineEQ
state while an ASIO host still owns its hardware backend.

The uninstaller removes InlineEQ-owned state, including:

- `HKCU\Software\InlineEQ ASIO`;
- `%LOCALAPPDATA%\InlineEQ\CurrentPreset.json`;
- the internal `%LOCALAPPDATA%\InlineEQ\Staging` directory;
- installer-owned Start Menu and Desktop shortcuts, when present.

It does not recursively delete the whole `%LOCALAPPDATA%\InlineEQ` directory,
so unknown or user-added files there are preserved. Presets saved or downloaded
to other user-selected locations are also left untouched.

## Building from source

Build requirements:

- Windows x64;
- Windows PowerShell 5.1 or later;
- Visual Studio 2022 / Build Tools with the MSVC x64 C++ workload;
- CMake and Git on `PATH`;
- a local Steinberg ASIO SDK checkout containing `common\asio.h`.

Clone the default `main` branch and run:

~~~powershell
.\build.ps1
~~~

or from Command Prompt:

~~~text
build.cmd
~~~

On first use, the build asks for the local ASIO SDK path unless
`ASIO_SDK_DIR` is already set. The SDK is not downloaded automatically.

The release build requires a clean Git checkout, builds and tests the runtime,
stages the release payload, bootstraps the pinned repo-local NSIS toolchain,
builds the x64 installer, and prints the resulting paths, byte counts and
SHA256 hashes.

The build is non-destructive: it does not register or install the generated
binaries. If InlineEQ backend ownership is active, it fails closed rather than
disturbing an active ASIO stream.

Use a Git clone rather than GitHub's source ZIP for a full verified installer
build because release gates depend on tracked Git object identities.

## License

Project-authored source is distributed under
[GPL-3.0-or-later](LICENSE).

The Steinberg ASIO SDK is available under Steinberg's licensing terms,
including a GPLv3 open-source option. Yamaha/Steinberg hardware drivers remain
external dependencies and are not redistributed by this project.

See [third_party/README.md](third_party/README.md) for dependency and
attribution policy. Detailed architecture and validation notes are available
under [docs/](docs/).
