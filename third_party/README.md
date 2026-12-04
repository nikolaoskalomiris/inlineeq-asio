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


## Installer authoring tooling

The Phase 4 lifecycle contract is tool-independent. Installer implementation is
deferred until the release runtime is finalized.

WiX is one candidate, but current WiX v6/v7 binary releases participate in the
Open Source Maintenance Fee model. No paid-tooling assumption is allowed.

When packaging resumes, select an authoring tool whose current license is
acceptable for the owner's intended distribution model and does not introduce a
mandatory paid signing/service dependency.

Reference:
https://github.com/wixtoolset/wix/releases
