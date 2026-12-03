# Guitar Analog Effect

A mono JUCE plugin (VST3 / Standalone) emulating analog guitar circuits in
real time, built on the **Discrete K-Method (DK-Method)** for analog circuit
simulation. The circuit is modelled node by node and solved numerically on
every sample - no static waveshaping curves.

## How it works

The plugin describes each circuit as a netlist (resistors, capacitors, one
nonlinear device) and solves the resulting state-space system per sample:

1. The netlist is assembled into nodal incidence matrices at `prepareToPlay`.
2. Per sample, the nonlinear device currents are found with a damped
   Newton-Raphson iteration, and the linear part is advanced as a discrete
   state-space system (trapezoidal integration of the capacitors).

## Circuit schematics

Two circuit characters are modelled; the **Morph** control blends their
outputs sample by sample.

**warm** - 12AX7 common-cathode triode gain stage, 300 V supply
(soft, symmetric clipping):

```
                        +300 V (Vps, sagged)
                             |
                            R4 100k
                             |
 In --C1 20n--+              +---- C3 20n --+-- Out
        |     |        plate |              |
       R1 68k +-- grid --T1 12AX7           R5 1M
        |     |        cathode|              |
        v    R2 1M       +----+--+           v
       gnd    |          |       |         gnd
              v         R3 2k7  C2 20u
             gnd         |       |
                         v       v
                        gnd     gnd

 C4 2p between plate and grid (Miller capacitance)
```

**gritty** - single NPN common-emitter stage, 9 V supply
(harder, asymmetric clipping):

```
                 +9 V (Vps, sagged)
                    |
        R2 1M      R3 10k
 In --C1 100n--+-- base --Q1 NPN-- emitter -- R5 390 -- gnd
        |      |         collector
       R1 1M   |            |
        |      v            +-- C2 100n -- R6 100k -- Out
        v
       gnd
```

## Signal chain

```mermaid
flowchart LR
    In[Input] --> G[Gate]
    G --> D[Drive]
    D --> S[Envelope Sag]
    S --> OS{Oversampling}
    OS -->|off / 2x / 4x| W[warm circuit<br/>12AX7, 300 V]
    OS --> G2[gritty circuit<br/>NPN, 9 V]
    W --> M{Morph blend}
    G2 --> M
    M --> DC[DC blocker]
    DC --> SUB[Sub-octave mix]
    SUB --> T[Tone]
    T --> L[Output]
```

- **Gate** - noise gate on the input: peak envelope with soft-knee ducking
  below the threshold; 0 disables it.
- **Drive** - input gain (-36..+36 dB), smoothed.
- **Dynamic sag** - a peak envelope follower (5 ms attack / 250 ms release)
  drives the circuits' supply voltage sample by sample: loud attacks sag the
  supply, quiet playing keeps it at full voltage. Amount 0..1, max drop 50%.
- **Morph** - blends the warm (triode) and gritty (transistor) circuit
  outputs; a circuit fully blended out costs no CPU.
- **Sub** - filtered sub-octave square, tracked from the driven signal's
  zero crossings, mixed in front of the tone stage.
- **Oversampling** - off / 2x / 4x (half-band polyphase IIR) around the
  nonlinear stage, to keep aliasing down.
- **DC blocker** - first-order high-pass (~10 Hz) removing the offset
  created by asymmetric clipping.
- **Tone** - one-pole low-pass, 1-9 kHz, smoothed.
- **Output** - final level (-24..+24 dB), smoothed.

The DK-Method core runs in double precision; only the final output node is
converted to float. Matrix assembly and solver setup happen entirely off the
audio thread (in `prepare()`), so `processBlock()` performs no allocations.

## Building

Requires CMake 3.22+, a C++20 compiler and an internet connection on the
first configure (JUCE, Armadillo and GoogleTest are fetched automatically).

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

Artifacts:

- Plugin: `build/DkEffect_artefacts/Release/VST3/` (and Standalone)
- Headless CLI: `build/dk_cli_artefacts/Release/dk_cli.exe`
- Tests: `build/Release/dk_tests.exe`

## Testing

```sh
./build/Release/dk_tests.exe
```

GoogleTest suite covering the envelope follower, the DK wrapper (silence and
hot-input robustness, both circuit characters) and the full effect chain
(NaN/Inf safety under extreme parameters, silence behavior, all oversampling
modes, morph blend, sub-octave energy, gate ducking).

## Credits and licensing

This project is licensed under **GPL-3.0** because it builds on:

- [juce_dkmethod](https://github.com/joaorossi/dkmethod) - JUCE module for
  the DK-Method by Joao Rossi Filho and Jaromir Macak (vendored under
  `modules/juce_dkmethod`, GPLv3). Modified here to ship without
  LAPACK/BLAS: linear solves and the matrix inversion use a small built-in
  LU solver (`modules/juce_dkmethod/Model/LuSolve.h`).
- The Nodal DK-Method: M. Holters, U. Zolzer, *"Physical Modelling of a
  Wah-wah Effect Pedal as a Case Study for Application of the Nodal DK
  Method to Circuits with Variable Parts"*, DAFx-11.
- [Armadillo](https://arma.sourceforge.net) (Apache 2.0) for matrix types.
- [JUCE](https://juce.com) (AGPLv3/GPLv3/commercial, dual-licensed).

If you want to use this code in a closed-source product, you must comply
with GPL-3.0 or arrange separate licensing with the authors above.
