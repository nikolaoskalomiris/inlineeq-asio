# DT770 / Oratory1990 source-fidelity contract v1

Status: **source discrepancy identified; runtime behavior unchanged**

Date: 2026-12-05

## Source

Owner-provided source document:

~~~text
Beyerdynamic DT770 (250 Ohm)
oratory1990 Calculator App v2.12
dated 30.07.2025
~~~

The source lists ten filters:

~~~text
1  PEAK        47 Hz    -9.9 dB   Q 0.29
2  LOW_SHELF  105 Hz    5.5 dB   Q 0.71
3  PEAK       207 Hz    7.0 dB   Q 1.50
4  PEAK       970 Hz   -0.7 dB   Q 2.00
5  PEAK      2600 Hz   -2.6 dB   Q 1.70
6  HIGH_SHELF 3000 Hz   1.0 dB   Q 0.35
7  PEAK      3650 Hz    5.0 dB   Q 1.50
8  PEAK      6000 Hz   -4.5 dB   Q 1.40
9  PEAK     10000 Hz   -6.0 dB   Q 1.70
10 HIGH_SHELF10000 Hz   -4.0 dB   Q 0.71
~~~

These ten frequency/gain/Q values match
`presets/DT770-Oratory1990.json`.

## Preamp discrepancy

The 2025-07-30 source PDF specifies:

~~~text
preamp = -3.3 dB
~~~

The current validated InlineEQ preset stores:

~~~text
preampDb = -5.8
~~~

The difference is not a filter-coefficient mismatch.

Using the accepted `EQUALIZER_APO_RBJ_Q` equations for the ten-filter
cascade gives approximately:

~~~text
sample rate      maximum 20 Hz..20 kHz      frequency
44100 Hz         +3.30036 dB                 212.41 Hz
48000 Hz         +3.30031 dB                 212.41 Hz
96000 Hz         +3.30011 dB                 212.41 Hz
192000 Hz        +3.30006 dB                 212.41 Hz

DC endpoint      +5.5 dB
~~~

Thus the source PDF's -3.3 dB closely cancels the maximum response in the
conventional audible band.

InlineEQ's current headroom analyzer includes the mathematical DC endpoint.
The +5.5-dB low-shelf DC gain plus the current 0.3-dB recommendation margin
produces:

~~~text
recommendedPreampDb = -5.8 dB
~~~

## Required product distinction

Do not silently rewrite an Oratory preset's source preamp to the InlineEQ
recommendation while presenting it as an exact source transcription.

Future preset metadata/UI should distinguish at least:

~~~text
sourcePresetPreampDb
modeledHeadroomDb
recommendedPreampDb
~~~

The source preset value controls exact source reproduction. The recommendation
is advice and may be applied explicitly by the user.

The existing validated -5.8-dB preset remains unchanged until the preset schema
and migration behavior are deliberately revised.

## Q semantics

Oratory's published values use the Robert Bristow-Johnson Audio EQ Cookbook
Q convention. The owner's FabFilter converter sheet explicitly states that
Oratory Q is RBJ Q and converts to FabFilter's different numerical convention.

For bell filters the sheet uses:

~~~text
Q_FabFilter = Q_Oratory * sqrt(2)
~~~

Shelves use a separate nonlinear conversion.

Therefore the source PDF's Q values map directly to InlineEQ's existing
`EQUALIZER_APO_RBJ_Q` compatibility mode. They must not be interpreted as
FabFilter Q values.

## De-cramping boundary

Exact Oratory/Equalizer-APO reproduction and de-cramped analog matching are
different goals.

The compatibility mode remains:

~~~text
EQUALIZER_APO_RBJ_Q
~~~

An optional de-cramped mode may use the same user-visible source parameters only
after its Q/bandwidth semantics are explicitly defined and validated. It must
never replace compatibility mode silently.

FabFilter Pro-Q's own zero-latency/natural-phase designs may produce a more
analog-like high-frequency response than standard RBJ digital EQ after the
required Q conversion. Matching FabFilter exactly is not currently an InlineEQ
contract.

## Next decision

Before packaging:

1. preserve exact source preset values separately from safety recommendations;
2. complete the standalone de-cramped/Orfanidis reference probe;
3. decide whether a de-cramped mode belongs in release v1 or a later release.
