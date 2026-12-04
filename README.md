# Guitar Analog Effect

[![CI](https://github.com/mikcik91/guitar_analog_effect/actions/workflows/ci.yml/badge.svg)](https://github.com/mikcik91/guitar_analog_effect/actions/workflows/ci.yml)
[![License: GPL v3](https://img.shields.io/badge/License-GPLv3-blue.svg)](LICENSE)
![C++20](https://img.shields.io/badge/C%2B%2B-20-00599C.svg)
![JUCE](https://img.shields.io/badge/JUCE-8.0.9-8A2BE2.svg)

A mono JUCE plugin (VST3 / Standalone) emulating analog guitar effect circuits in
real time, built on the **Discrete K-Method (DK-Method)** for analog circuit
simulation. Each circuit is modelled node by node and solved numerically on
every sample - no static waveshaping curves.

![DK Effect plugin UI](docs/screenshot.png)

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
       R1 1M  R4 100k      |
        |      |            +-- C2 100n -- R6 100k -- Out
        v      v
       gnd    gnd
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
  nonlinear stage, to keep aliasing down. The added filter latency is
  reported to the host (`AudioProcessor::setLatencySamples`), so PDC keeps
  the processed track in time with the dry one.
- **DC blocker** - first-order high-pass (~10 Hz) removing the offset
  created by asymmetric clipping.
- **Tone** - one-pole low-pass, 1-9 kHz, smoothed.
- **Output** - final level (-36..+6 dB), smoothed.

The DK-Method core runs in double precision; only the final output node is
converted to float. Matrix assembly and solver setup happen entirely off the
audio thread (in `prepare()`), so `processBlock()` performs no allocations.

## Parameters and state

| Parameter | Range | Default | Notes |
|-----------|-------|---------|-------|
| Drive | -36..+36 dB | +12 dB | input gain, smoothed |
| Sag | 0..1 | 0.5 | supply-sag depth (max drop 50%) |
| Morph | 0..1 | 0 | warm (triode) to gritty (transistor) blend |
| Sub | 0..1 | 0 | sub-octave mix |
| Gate | 0..1 | 0 | threshold; 0 disables the gate |
| Tone | 0..1 | 0.7 | low-pass 1-9 kHz, smoothed |
| Output | -36..+6 dB | -6 dB | output level, smoothed |
| Oversampling | Off / 2x / 4x | Off | latency reported to the host |

All parameters live in an `AudioProcessorValueTreeState`: the full state
(including oversampling mode) is serialized to XML and restored with the
session, and every parameter is automatable. The layout is shared between
the processor, the editor and the tests (`src/plugin/parameters.{hpp,cpp}`).

## Design decisions

- **Built-in LU solver instead of BLAS/LAPACK.** The DK-Method reference
  implementation pulls in a full BLAS/LAPACK stack for one matrix inverse
  per `prepare()`. A small templated LU solver removes the dependency, cuts
  binary size, and comfortably covers the small (7-node) circuit matrices
  involved.
- **Sample-and-hold on the sagged supply voltage.** The envelope follower
  runs at base rate and its value is held across each oversampled block;
  re-solving the nonlinear system for a smoothly varying Vps would cost
  several solver iterations per oversampled sample for an inaudible
  difference.
- **Atomic parameter handoff, no locks on the audio thread.** The APVTS raw
  parameter pointers are plain atomics read in `processBlock()`;
  smoothing lives in the DSP chain, so the audio thread never touches a
  mutex.
- **Morph skips work, not quality.** Blending fully to one circuit side
  bypasses the other solver entirely - the morph control costs CPU only in
  the middle of its range.
- **Hard clamp at the solver output.** A large-but-finite Newton result
  would overflow to Inf on the float cast and poison the downsampler and
  DC-blocker state; the clamp is the last line of defense after the
  NaN/Inf guards in the wrapper.
- **Offline latency compensation in the CLI.** The oversampling half-band
  filters delay the signal by a few samples; the CLI shifts the output
  back so A/B rendering against the dry file is phase-aligned.

## CLI

`dk_cli` runs the same DSP headless, for offline rendering and benchmarks:

```sh
# Render a test signal and process it (defaults: drive 12 dB, sag 0.5, ...)
dk_cli --generate sine --output in.wav --duration 2 --frequency 220
dk_cli --input in.wav --output out.wav --drive 18 --sag 0.7 --oversampling 2x
```

`--input/--output` reads any WAV (downmixed to mono), processes it in
64-sample blocks and compensates the oversampling latency so the output is
time-aligned with the input. `--generate` writes `sine`, `impulse` or
`silence` fixtures.

Benchmarks (`dk_cli --startup-benchmark`, `dk_cli --process-benchmark`)
measure instance-creation cost and real-time headroom:

| Mode | RTF | block avg (64 smp) | p99.9 |
|------|-----|--------------------|-------|
| OS off | 15.6x | 85 us | 261 us |
| OS 2x | 8.0x | 167 us | 401 us |
| OS 4x | 4.0x | 337 us | 872 us |

Measured on the development machine (48 kHz, 64 samples/block, 60 s of
audio): even 4x oversampling leaves ~4x real-time headroom on one core.

## Building

Requires CMake 3.22+, a C++20 compiler and an internet connection on the
first configure (JUCE, Armadillo and GoogleTest are fetched automatically).

CMake presets are provided:

```sh
cmake --preset default          # CMake's default generator (VS on Windows)
cmake --build --preset default  # Release
ctest --preset default          # unit + functional tests
```

The equivalent raw commands:

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

An `asan` preset builds the test target with MSVC AddressSanitizer
(`cmake --preset asan`, `cmake --build --preset asan --config Release`,
`ctest --preset asan`).

Artifacts:

- Plugin: `build/DkEffect_artefacts/Release/VST3/` (and Standalone)
- Headless CLI: `build/dk_cli_artefacts/Release/dk_cli.exe`
- Tests: `build/Release/dk_tests.exe`

## Testing

```sh
./build/Release/dk_tests.exe
```

GoogleTest suite (17 tests) covering the envelope follower, the DK wrapper
(silence and hot-input robustness, both circuit characters), the full effect
chain (NaN/Inf safety under extreme parameters, silence behavior, all
oversampling modes, morph blend, sub-octave energy, gate ducking, latency
reporting) and the plugin state (parameter defaults, XML roundtrip,
foreign-state rejection).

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
- [JUCE](https://juce.com) 8 (AGPLv3 or commercial license). Because this
  project's full source is public under GPL-3.0, the AGPLv3 obligations
  (making the corresponding source of the combined work available) are
  satisfied here; closed-source use requires a commercial JUCE license.
- [GoogleTest](https://github.com/google/googletest) (BSD-3-Clause), used
  by the test suite at build time.

If you want to use this code in a closed-source product, you must comply
with GPL-3.0 and AGPLv3 (for JUCE) or arrange separate licensing with the
authors above.
