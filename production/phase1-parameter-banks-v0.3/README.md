# InlineEQ ASIO Phase 1 parameter-banks v0.3

This snapshot implements **Phase 1 step 3 only**: prepared EQ parameters are
published to the realtime callback through two immutable parameter banks.

## Publication contract

Preset parsing and coefficient calculation remain off the realtime callback.

A non-realtime publisher:

1. prepares the complete preamp/coefficient set in local storage;
2. serializes writers with a non-realtime mutex;
3. chooses the inactive bank;
4. refuses to overwrite that bank while a callback still has it pinned;
5. copies the complete prepared set into the inactive bank;
6. release-publishes one atomic active-bank index.

The callback:

1. acquire-loads the active index;
2. pins that bank with a lock-free atomic reader count;
3. revalidates the active index before reading any bank data;
4. uses that same immutable bank for the complete audio block;
5. releases the reader count when the block is complete.

No mutex, wait, allocation, file access, registry access, logging, GUI call,
JSON parsing, or coefficient calculation occurs in the audio callback.

IIR history remains separate mutable stream state. This step does not implement
live preset editing; it establishes the safe publication primitive that later
control-protocol work can use.

## Preserved safety gates

The validated Phase-1 restrictions remain unchanged:

- external schema-1 preset beside the DLL;
- channels `[0,1]`;
- exactly 10 PK/LSC/HSC filters;
- exactly 96 kHz;
- `ASIOSTInt32LSB`;
- direct backend buffers and zero added FIFO/block delay.

## Build gate

`build.ps1` still runs `InlineEqPresetProbe.exe --reference` against the
copied preset. The build must report `REFERENCE_MATCH=PASS`.

After a successful build, capture artifact hashes before registration. Do not
replace the currently validated v0.2 registration until the v0.3 build identity
has been recorded.
