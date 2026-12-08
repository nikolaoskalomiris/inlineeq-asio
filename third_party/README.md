# Third-party dependency policy

## Steinberg ASIO SDK

The current production build requires Steinberg ASIO SDK headers/source to be
available locally. Do not commit a locally downloaded SDK bundle into this
repository by default.

Steinberg moved ASIO to a dual proprietary / GPLv3 licensing model in October
2025. InlineEQ project-authored source is distributed under
GPL-3.0-or-later, so releases built under the open-source ASIO licensing path
must use an SDK package whose applicable license and notices have been
reviewed.

The root build deliberately does not download an arbitrary ASIO SDK mirror.
Supply a reviewed local SDK checkout through `ASIO_SDK_DIR`, the
`-AsioSdkDir` argument, or the interactive build prompt.

Do not copy the SDK bundle into the InlineEQ installer merely because the
application is GPL-licensed. If InlineEQ is ever relicensed/distributed as
proprietary closed-source software, re-evaluate Steinberg's then-current ASIO
licensing agreement before distribution.

## Yamaha Steinberg USB Driver

Yamaha/Steinberg production drivers are external, user-installed runtime
backends. InlineEQ does not redistribute, patch or derive from their driver
binaries.

Do not:

- commit Yamaha driver DLL/SYS/CPL binaries;
- commit Yamaha installers;
- patch Yamaha production binaries;
- redistribute a derivative Yamaha driver as part of this project.

InlineEQ discovers and instantiates an already-installed ASIO backend through
its registered ASIO/COM identity.

## Equalizer APO compatibility reference

Equalizer APO is not bundled with InlineEQ. Its behavior/source has been used
as a compatibility reference for the explicitly named
`EQUALIZER_APO_RBJ_Q` filter-design mode and Equalizer APO text
import/export behavior.

Do not copy third-party source into the production tree without preserving any
applicable license and attribution obligations.

## Preset source material

InlineEQ does not bundle or mirror the Oratory1990 PDF preset collection.
Project-authored preset JSON files must retain reviewed provenance and
distribution basis. See the focused preset/source-policy documents under
`docs/` for the historical review record.

## Installer authoring tooling

Stable v1.x releases use NSIS 3.13 + Modern UI 2 for a standalone unsigned
x64 setup EXE.

NSIS core is distributed under the zlib/libpng license, which permits use for
commercial and non-commercial applications. No mandatory paid
signing/service dependency is introduced.

Do not commit the NSIS binary distribution into this repository. The canonical
release build uses `tools/Bootstrap-Nsis.ps1` to download the official NSIS
3.13 portable ZIP, verify its pinned SHA256, and extract it into ignored
repo-local `.tools/` storage.

Canonical lifecycle design: `docs/installer-lifecycle-v1.md`.
