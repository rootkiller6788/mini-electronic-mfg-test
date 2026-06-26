# Course Tree — mini-smt-assembly

## Pre-Requisite Knowledge Dependencies

This module depends on knowledge from several prerequisite domains.
The tree below shows the dependency structure.

```
mini-smt-assembly (SMT Assembly)
├── mini-circuit-analysis (1)
│   └── Ohm's law, impedance (for PCB trace design)
├── mini-analog-electronics (2)
│   └── Thermal considerations in semiconductor packaging
├── mini-digital-electronics (3)
│   └── IC packaging types, pin counts, BGA ball maps
├── mini-mcu-embedded-sys (4)
│   └── PCB design for MCU, component selection
├── mini-electromagnetic-wave (7)
│   └── Signal integrity, crosstalk (adjacent trace defects)
├── mini-sensor-measurement (8)
│   └── Thermocouple profiling, SPI/AOI measurement principles
├── mini-control-automation (9)
│   └── PID control for reflow oven, conveyor speed control
├── mini-power-electronics (10)
│   └── Thermal management, heat dissipation
├── mini-emc-signal-integrity (18)
│   └── Via design, pad geometry, impedance
└── Mathematics prerequisites
    ├── Calculus (∫ for thermal integrals, diffusion, FAI)
    ├── Statistics (normal/binomial/neg-binomial, Cp/Cpk, ROC)
    ├── Linear Algebra (bivariate normal placement errors)
    └── Differential Equations (lumped capacitance ODE, Fick's laws)
```

## Downstream Dependencies

Modules that depend on mini-smt-assembly knowledge:

```
mini-smt-assembly (This module)
├── mini-electronic-packaging (same parent)
│   └── Solder joint reliability → packaging design rules
├── mini-failure-analysis (same parent)
│   └── Defect Pareto → root cause analysis
├── mini-quality-control (same parent)
│   └── DPMO/Cpk → SPC for SMT lines
├── mini-reliability-test (same parent)
│   └── IMC Coffin-Manson → ALT planning for solder joints
├── 23. mini-smt-soldering-assembly (practice sibling)
│   └── Hands-on SMT assembly lab
└── 24. mini-signal-integrity-measurement
    └── PCB pad geometry effects on SI
```

## Knowledge Threads

### Thread 1: Solder Paste → Stencil → Printing
```
smt_paste.h: SolderPasteComposition → SolderPasteRheology → StencilSpec
→ StencilAperture → PastePrintResult
```

### Thread 2: Thermal → Reflow → Joint
```
smt_reflow.h: ThermalMass → ReflowProfile → TAL → Flux Activation
→ Cooling Rate → IMC Growth (smt_intermetallic.c)
```

### Thread 3: Placement → Accuracy → Yield
```
smt_placement.h: PlacementOffset → PlacementAccuracy → PlacementProgram
→ VisionCorrection → Cpk → Defect Rate
```

### Thread 4: Quality → Defects → Inspection
```
smt_quality.h: SmtDefect → SmtDefectStats → DefectDisposition
→ AoiResult → ROC → AQL → Escape Probability
```

### Thread 5: Core → Metrics → Process Capability
```
smt_core.h: SmtRunStats → DPMO/DPU/FPY → Sigma Level
→ Process Window → Cp/Cpk → Poisson Yield → RTY
```
