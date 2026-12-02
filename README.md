# Guitar Analog Effect

A mono JUCE plugin (VST3 / Standalone) emulating a tube preamp circuit in real
time, built on the **Discrete K-Method (DK-Method)** for analog circuit
simulation. The circuit is a single 12AX7-style triode gain stage with a
300 V supply, modelled node by node and solved numerically every sample.

## How it works

Instead of waveshaping the signal with a static curve, the plugin describes
the whole circuit as a netlist (resistors, capacitors, one triode) and solves
the resulting state-space system per sample:

1. The netlist is assembled into nodal incidence matrices at `prepareToPlay`.
2. Per sample, the non-linear triode currents are found with a damped
   Newton-Raphson iteration, and the linear part is advanced as a discrete
   state-space system (trapezoidal integration of the capacitors).

Parameters: **Drive** (input gain, -36..+36 dB) and **Volume** (output gain,
-24..+24 dB), both smoothed to avoid zipper noise.

## Building

Requires CMake 3.22+, a C++17 compiler and an internet connection on the
first configure (JUCE and Armadillo are fetched automatically).

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

Artifacts end up in `build/GuitarAnalogEffect_artefacts/`.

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
