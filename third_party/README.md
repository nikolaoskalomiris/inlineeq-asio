# Third-party dependency policy

## Steinberg ASIO SDK

The prototype needs ASIO SDK headers/source available locally at build time. Do not commit a locally downloaded SDK bundle into this repository by default.

The project should remain compatible with an open-source/GPL distribution path. Before any public binary release, verify the current Steinberg ASIO licensing terms for the exact SDK version used and preserve required notices.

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


## WiX Toolset

Phase 4 selects WiX Toolset v7 as the preferred MSI authoring stack.

At the 2026-12-05 design review, WiX v7.0.1 is the current release. WiX v7 uses
the Open Source Maintenance Fee/EULA v1.1 and requires an explicit acceptance
gesture before use. Do not download or invoke the WiX v7 build tooling in this
repository until the owner explicitly accepts the current terms.

The installer source may be GPL-compatible project source, but release-tool
terms are a separate obligation and must be reviewed again if the WiX version
or usage model changes.

References:

- https://docs.firegiant.com/wix/
- https://docs.firegiant.com/wix/whatsnew/releasenotes/
- https://docs.firegiant.com/wix/using-wix/
