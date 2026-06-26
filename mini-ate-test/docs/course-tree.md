# Course Tree — mini-ate-test

## Prerequisite Dependency Tree

```
mini-ate-test (Electronic Manufacturing Test / ATE)
├── mini-communication-principle (RF concepts: EVM, NF, IIP3)
│   └── mini-digital-signal-process (FFT, spectral analysis)
├── mini-analog-electronics (DC parametric: VOH/VOL, IDD, leakage)
│   └── mini-circuit-analysis (Ohm's law, Kelvin sensing)
├── mini-digital-electronics (Digital test, fault models, JTAG)
│   └── mini-digital-signal-process (boolean algebra for ATPG)
├── mini-sensor-measurement (Measurement uncertainty, GUM)
│   └── mini-signal-system-theory (Noise, averaging)
├── mini-electromagnetic-wave (RF test: S-params, phase noise)
└── mini-control-automation (Kalman filter for drift compensation)
    └── mini-signal-system-theory (State-space models)
```

## Knowledge Dependency Graph

```
L1: Definitions
  ├──► L2: Core Concepts (test flow, calibration, DFT)
  │     ├──► L3: Mathematical Structures (probability, linear algebra)
  │     │     ├──► L4: Fundamental Laws (yield, uncertainty, Nyquist)
  │     │     │     ├──► L5: Algorithms (calibration, pattern gen)
  │     │     │     │     ├──► L6: Canonical Problems (ADC test, RF test)
  │     │     │     │     │     ├──► L7: Applications (AEC-Q100, 5G NR)
  │     │     │     │     │     │     ├──► L8: Advanced (Kalman, ML, 3DIC)
  │     │     │     │     │     │     │     └──► L9: Research Frontiers
```

## File Dependency Map

```
ate_core.h ──────────────────────────────────────────────────┐
  ├── ate_pmu.h → ate_pmu.c                                   │
  ├── ate_digital.h → ate_digital.c                           │
  ├── ate_calibration.h → ate_calibration.c                   │
  ├── ate_yield.h → ate_yield.c                               │
  ├── ate_fault.h → ate_fault.c                               │
  └── ate_mixed_signal.h → ate_mixed_signal.c                 │
                                                               │
src/ate_formal.lean (independent, Lean 4 only)                 │
                                                               │
tests/                                                        │
  ├── test_ate_core.c ────────── uses: ate_core                │
  ├── test_ate_pmu.c ─────────── uses: ate_core, ate_pmu       │
  ├── test_ate_digital.c ─────── uses: ate_core, ate_digital    │
  ├── test_ate_calibration.c ─── uses: ate_core, ate_calibration│
  ├── test_ate_yield.c ───────── uses: ate_core, ate_yield      │
  └── test_ate_fault.c ───────── uses: ate_core, ate_fault      │
                                                               │
examples/                                                     │
  ├── ex_continuity_test.c ───── uses: all modules             │
  ├── ex_digital_pattern.c ───── uses: ate_core, digital, fault│
  ├── ex_yield_analysis.c ────── uses: ate_core, yield, fault  │
  └── ex_mixed_signal_test.c ─── uses: ate_core, mixed_signal   │
```

## Build Tree

```
Makefile
  ├── all → test
  ├── test → run-tests
  │   └── for each test: compile .c + all src/*.o → .exe → run
  ├── run-examples
  │   └── for each example: compile .c + all src/*.o → .exe → run
  ├── build → compile all src/*.c → src/*.o
  └── clean → remove all .o and .exe
```
