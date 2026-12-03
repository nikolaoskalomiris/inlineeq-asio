# Agent / contributor continuity rules

Before proposing or making changes, read in order:

1. `README.md`
2. `docs/roadmap.md`
3. `docs/continuity.md`
4. the current evidence document linked by the active roadmap task

The roadmap controls task order and acceptance gates. `docs/continuity.md` records closed work and the single active frontier.

Do not repeat closed experiments unless there is a named contradiction, changed artifact identity, or explicit reproducibility requirement.

Do not modify the frozen `prototype/yamaha-a1-inlineeq-v0.4/` snapshot in place. Production development should move into a separate implementation tree once the generic architecture is started. If the prototype needs a reproducibility fix, document it as a new snapshot/version.

Realtime rules:

- no allocation in the audio callback;
- no locks, waits, filesystem access, registry access, logging, GUI calls, or blocking IPC in the audio callback;
- no additional FIFO unless an acceptance test explicitly requires and measures it;
- coefficient calculation and preset parsing occur off the realtime thread;
- live changes use prepared immutable parameter banks and an atomic bank/index swap;
- fail closed on unsupported sample format/rate/channel layout rather than silently processing incorrectly.

Evidence labels:

- Confirmed
- Strongly supported
- Hypothesis
- Unknown

Do not commit Yamaha proprietary binaries, Yamaha installers, credentials, or locally downloaded SDK bundles. Do not modify or redistribute Yamaha's production driver.
