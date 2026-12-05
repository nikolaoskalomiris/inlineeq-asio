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
2. Install InlineEQ ASIO.
3. Open **InlineEQ Control Panel**.
4. Choose the real ASIO backend and click the backend **Apply** button.
5. In your ASIO host, choose **InlineEQ ASIO** as the output driver.
6. Load or edit an EQ preset.
7. Use **Listen** to audition changes and **Apply** to commit them.

If no backend has been configured yet, InlineEQ fails closed instead of silently
choosing a driver.

## Presets

InlineEQ uses a portable JSON preset format. The repository currently includes:

- `InlineEQ-Neutral.json`;
- a validated DT770 / Oratory1990 example;
- a source-faithful Oratory1990 transcription used for provenance checks;
- the schema-v1 JSON definition.

A larger preset library is planned. Any bundled or downloadable preset catalog
must retain source attribution and compatible licensing.

## Current release state

The first public release is being promoted as **InlineEQ ASIO v1.0.0**. It
packages the already accepted **runtime revision v0.39** without changing its
DSP, ASIO callback, routing or persistence semantics.

Accepted runtime identity:

~~~text
InlineEqAsioProxy.dll
bytes 273920
SHA256 123C7D5AED33BC51C5A497AD3A108D28E0FF5D6FF236AD56947696E6AF0362F0
~~~

The root build performs a fresh compile and will only proceed to the v1.0.0
installer when the rebuilt proxy, control panel and backend-panel launcher
exactly reproduce their accepted identities. This prevents a public-version
rename from silently accepting a different runtime binary.

The previous `0.39.0` setup identity remains historical validation evidence;
it is not the public v1.0.0 release artifact. The new
`InlineEQ-ASIO-Setup-1.0.0-x64.exe` identity is established only after the
fresh-clone root build passes.

All runtime and v0.39-testable installer lifecycle paths passed live acceptance.
Real cross-version upgrade/rollback remains a successor-release gate, and the
zero-third-party-ASIO warning path remains a clean-environment gate.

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

The root build verifies prerequisites and a clean Git checkout, builds the
accepted v0.39 source, runs its deterministic production gates, stages the
release payload, bootstraps the pinned repo-local NSIS 3.13 toolchain, builds
the x64 installer, and prints exact output paths, byte counts and SHA256 hashes.

The build is deliberately non-destructive: it does not register the freshly
built proxy and does not install the generated setup. If InlineEQ backend
ownership is active, the existing v0.39 build gate fails closed rather than
disturbing an active ASIO stream.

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
