# InlineEQ ASIO

InlineEQ ASIO is a low-latency parametric EQ layer for Windows ASIO audio.

It appears to an audio application as an ASIO driver, then opens the real ASIO
driver selected in the InlineEQ control panel and processes the selected stereo
output pair in the same callback path. The design intentionally avoids an
extra audio FIFO, worker-audio transport thread, or deliberate block of added
latency.

## What it is for

InlineEQ ASIO is designed to be an almost-universal ASIO EQ proxy for Windows:
it can sit in front of many installed x64 ASIO drivers without modifying those
drivers.

Compatibility cannot be guaranteed for every vendor driver. The current
release candidate has been validated most extensively with Yamaha Steinberg USB
ASIO and a Yamaha UR22mkII, including 96 kHz / 64-sample operation.

### Do I need Voicemeeter?

Not always.

- **ASIO-capable applications:** select **InlineEQ ASIO** directly. Voicemeeter
  is not required.
- **Normal Windows/browser audio:** applications such as Chrome do not output
  through ASIO directly. The currently validated system-audio route uses
  Voicemeeter Potato as the ASIO host:
  `Windows apps -> Voicemeeter -> InlineEQ ASIO -> hardware ASIO driver`.

A separate Voicemeeter-free system-audio path is being researched, but it is
not part of the stable v0.39 runtime yet.

## Current feature set

- selectable installed ASIO backend;
- selectable stereo output pair;
- PK / LSC / HSC parametric filters;
- preamp control;
- 0 to 64 active EQ bands;
- Equalizer APO-compatible RBJ/Q filter mode;
- response plot and editable preset table;
- Listen preview without committing changes;
- Apply with durable startup persistence;
- EQ bypass;
- live hardware-driver control-panel access;
- backend-driven sample-rate and buffer-size handling;
- multiple PCM ASIO sample formats;
- callback timing/deadline telemetry;
- JSON preset format;
- Equalizer APO text import/export;
- neutral startup fallback when no user preset exists.

## Installation

The project currently ships as a public **unsigned** x64 installer.

1. Install the ASIO driver for your audio interface.
2. **Close Voicemeeter, DAWs and any other application currently using ASIO.**
   The next-patch installer source actively checks registered 64-bit ASIO driver
   DLLs and blocks installation if one is already loaded by a running process.
3. Install InlineEQ ASIO. Setup creates Start Menu and Desktop shortcuts for
   **InlineEQ Control Panel**.
4. Open **InlineEQ Control Panel**.
5. Choose the real ASIO backend and click the backend **Apply** button.
6. Fully close/restart the ASIO host after changing the backend, then choose
   **InlineEQ ASIO** as the host's output driver.
7. Load or edit an EQ preset.
8. Use **Listen** to audition changes and **Apply** to commit them.

Install/upgrade intentionally preserves existing InlineEQ user state. In
particular, the last applied preset in
`%LOCALAPPDATA%\InlineEQ\CurrentPreset.json` is loaded on startup and can
override the factory Neutral preset. To start clean, choose
`InlineEQ-Neutral.json` and Apply it, or remove that user-state file while
all InlineEQ/ASIO hosts are closed.

If no backend has been configured yet, InlineEQ fails closed instead of silently
choosing a driver.

The next-patch uninstaller removes InlineEQ-owned current-user state
automatically: `HKCU\Software\InlineEQ ASIO`,
`%LOCALAPPDATA%\InlineEQ\CurrentPreset.json`, and the internal
`%LOCALAPPDATA%\InlineEQ\Staging` directory. It does **not** recursively
delete the entire LocalAppData root, so unknown/user-added files there remain
outside installer ownership. Presets explicitly saved or downloaded to other
user-selected paths are not removed.

## Presets

InlineEQ uses a portable JSON preset format. The repository currently includes:

- `InlineEQ-Neutral.json`;
- a validated DT770 / Oratory1990 example;
- a source-faithful Oratory1990 transcription used for provenance checks;
- the schema-v1 JSON definition.

A larger preset library is planned. Any bundled or downloadable preset catalog
must retain source attribution and compatible licensing.

## Current release state

The current published release is **InlineEQ ASIO v1.0.0**. The
`installer-ux-v1.0.1` branch is now a genuine **v1.0.1 development
candidate**: runtime file/product metadata, proxy module identity, release
manifest, installer/ARP version and embedded ownership ledger all advance
together to 1.0.1. The published v1.0.0 tag/artifact remain immutable.

The proxy, control panel, backend-panel launcher and setup are now versioned as
v1.0.0 public binaries. The build-time proxy artifact is
`InlineEqAsioProxyV100.dll`; release staging installs it under the stable
canonical name `InlineEqAsioProxy.dll`. All three shipped runtime executables
must carry Windows file/product version `1.0.0.0`.

The already validated v0.39 runtime remains the **behavior baseline** for this
candidate: DSP, ASIO callback, sample-format, routing, preset-persistence and
backend-selection semantics were not intentionally changed by the version
promotion. The old v0.39 binary hashes remain historical acceptance evidence;
they are not the v1.0.0 binary identities.

The clean owner build has now passed from release-source commit
`43d8a9c690e750cb6df39a804ffded7a4a036b1e`. Exact candidate identities:

~~~text
Source commit:
43d8a9c690e750cb6df39a804ffded7a4a036b1e

InlineEqAsioProxyV100.dll
bytes 274944
SHA256 2E0329FCA0F837E9434A693092531CF0607E44C26F2DF9CBA986176A3557CA80

InlineEqControlPanel.exe
bytes 475136
SHA256 172E172ABB7D2AF0CCB0FAE1501C39BAC9000326A62FA2CDF255A715636975E2

InlineEqBackendPanelLauncher.exe
bytes 29696
SHA256 9AE23177C43CDA91AC102F1025DBBCBB5511E391BAAC478BC43D310898E24CA4

InlineEQ-ASIO-Setup-1.0.0-x64.exe
bytes 521389
SHA256 1D7969378CB768250A96D17E1199D044D5425392CD28D86B70601ECD24000E8C
~~~

The build passed the deterministic production gates, verified v1.0.0 Windows
version metadata on all three shipping runtime binaries, staged the exact
candidate bytes, embedded that generated manifest as the immutable
install/uninstall ownership ledger, and built the pinned NSIS 3.13 setup.

The v1.0.0 artifact above was published and installed successfully, and
canonical registration plus live audio were observed. Post-release use also
exposed installer UX/cleanup gaps now being addressed on
`installer-ux-v1.0.1`; the published v1.0.0 tag/artifact remain immutable.


## Building from source

Requirements:

- Windows x64;
- Windows PowerShell 5.1 or later;
- Visual Studio 2022 / Build Tools with the MSVC x64 C++ workload;
- CMake and Git on PATH;
- the Steinberg ASIO SDK available locally.

Clone the default `main` branch, then run either:

~~~powershell
.\build.ps1
~~~

or from Command Prompt / by double-clicking:

~~~text
build.cmd
~~~

On first use, the build asks for the local ASIO SDK path unless
`ASIO_SDK_DIR` is already set. The SDK is never downloaded from an unreviewed
mirror.

On the v1.0.1 development branch, the root build verifies prerequisites and a
clean Git checkout, builds the v1.0.1 candidate from the validated v0.39
behavior baseline, runs the deterministic production gates, verifies v1.0.1
binary metadata, stages the release payload, bootstraps the pinned repo-local
NSIS 3.13 toolchain, builds the x64 installer, and prints exact output paths,
byte counts and SHA256 hashes.

The build is deliberately non-destructive: it does not register the freshly
built proxy and does not install the generated setup. If InlineEQ backend
ownership is active, the build fails closed rather than disturbing an active
ASIO stream.

The verified installer gates depend on tracked Git object identities, so use a
Git clone rather than GitHub's source ZIP for a full installer build.

## Repository policy

`main` is the intended public/stable branch. Temporary development branches
exist only while a bounded change is being validated. Users should not need to
search for a special branch to obtain the stable source.

Historical experiments and validation evidence remain in the repository so the
low-latency realtime path can be reproduced without repeating failed designs.

## License

Project-authored source is distributed under GPL-3.0-or-later.

The Steinberg ASIO SDK is available under Steinberg's current licensing terms,
including a GPLv3 open-source option. Yamaha/Steinberg hardware drivers remain
external dependencies and are not redistributed by this project.

See `third_party/README.md` for dependency and attribution policy.

## Development documentation

Implementation history, acceptance evidence and future engineering work are
kept outside this user README:

- `AGENTS.md`
- `docs/roadmap.md`
- `docs/continuity.md`
- `docs/evidence/`
