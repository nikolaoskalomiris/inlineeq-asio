# Device dossier template

## Identity and scope

- Device:
- Vendor:
- USB VID/PID:
- Investigation date:
- Owner test machine:
- Intended InlineEQ use:

## Current conclusion

Summarize what works, what does not, and the smallest next bounded test.

## Clean Windows baseline

Record behavior before vendor software is installed:

- composite/device instance IDs;
- interface numbers;
- Microsoft/vendor INF;
- service/driver name and version;
- signed status;
- render/capture endpoint behavior;
- sample formats/rates visible to Windows.

## Vendor package static analysis

Record exact installer identity and hashes. Inventory:

- ASIO DLLs by architecture;
- INF/CAT/SYS files;
- WinUSB/WDF components;
- control-panel binaries/resources;
- registry/COM registration;
- obsolete/unreferenced payload;
- signing state.

Never execute an old vendor installer merely to discover its contents.

## Minimal ASIO registration

Record:

- ASIO registry key;
- CLSID;
- InprocServer32 path;
- threading model;
- x64/x86 distinction;
- exact DLL hash;
- registration/unregistration behavior.

## ASIO capability probe

Record exact output for:

- driver name/version;
- input/output channels;
- getBufferSize min/max/preferred/granularity;
- canSampleRate;
- current rate;
- sample formats/channel information;
- getLatencies;
- createBuffers/start/stop when a live test is justified.

## Vendor control panel

Record:

- whether controlPanel() exists;
- whether it works standalone;
- controls and value ranges;
- persistence location;
- whether settings are global or per-host;
- whether changing/closing the panel emits reset/reconfiguration behavior;
- behavior while a stream is active.

## Host / InlineEQ matrix

Keep direct-host and proxied tests separate.

| Path | Rate / buffer | Result | Evidence |
| --- | --- | --- | --- |
| Host -> device ASIO | | | |
| Host -> InlineEQ -> device ASIO | | | |
| Standalone vendor panel | | | |
| Live vendor panel through InlineEQ | | | |

## Crash / stall evidence

For every failure record:

- exact time;
- host version;
- Windows Application Error / WER data;
- faulting module and exception code;
- InlineEQ log boundary;
- whether controlPanel/reconfigure/reset was active;
- whether the same behavior reproduces without InlineEQ.

Do not infer ownership from the faulting application name alone.

## Packaging / redistribution

Record the minimum technically required files separately from what may legally
be redistributed.

## Current frontier

### Confirmed

### Strongly supported

### Hypothesis

### Unknown

## Next bounded tests

List only tests that discriminate between current hypotheses. Avoid broad
"try everything" matrices.
