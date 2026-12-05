# Third-party dependency policy

## Steinberg ASIO SDK

The prototype needs ASIO SDK headers/source available locally at build time. Do not commit a locally downloaded SDK bundle into this repository by default.

Steinberg moved ASIO to a dual proprietary / GPLv3 licensing model in
October 2025. This repository's project-authored source is intended for
GPL-3.0-or-later distribution, so the open-source ASIO licensing path is the
preferred release model.

Before public release, verify that the exact ASIO SDK package used for the
release contains the expected GPLv3 licensing text and preserve the applicable
copyright/license/trademark notices. Do not copy the SDK bundle into the
InlineEQ installer merely because the application is GPL-licensed.

If the project is ever relicensed/distributed as proprietary closed-source
software, re-evaluate Steinberg's then-current proprietary ASIO licensing
agreement before distribution.

## Yamaha Steinberg USB Driver

The Yamaha production driver is an external runtime dependency.

Do not:

- commit Yamaha driver DLL/SYS/CPL binaries;
- commit Yamaha installers;
- patch Yamaha production binaries;
- redistribute a derivative Yamaha driver as part of this project.

The proxy should discover and instantiate an already-installed Yamaha ASIO backend by registry identity/CLSID.

## Equalizer APO / Mixomo fork

Equalizer APO and the Mixomo fork were used as behavioral/reference material for filter semantics and to isolate the Voicemeeter Remote callback problem. Do not copy third-party source into the production tree without preserving its license and attribution obligations.


## Installer authoring tooling

Release v1 uses NSIS 3.13 + Modern UI 2 for a standalone unsigned setup EXE.

NSIS core is distributed under the zlib/libpng license, which permits use for
commercial and non-commercial applications. No mandatory paid signing/service
dependency is introduced.

Do not commit the NSIS binary distribution into this repository. The canonical
release build uses `tools/Bootstrap-Nsis.ps1` to download the official NSIS
3.13 portable ZIP, verify its pinned SHA256, and extract it into ignored
repo-local `.tools/` storage. This preserves provenance without making a
machine-wide NSIS installation a prerequisite.

Do not commit the NSIS binary distribution into this repository. The canonical
release build uses `tools/Bootstrap-Nsis.ps1` to download the official NSIS
3.13 portable ZIP, verify its pinned SHA256, and extract it into ignored
repo-local `.tools/` storage. This preserves provenance without making a
machine-wide NSIS installation a prerequisite.

Canonical lifecycle design:
`docs/installer-lifecycle-v1.md`.
