# Course Tree — mini-quality-control

## Prerequisite Dependency Tree

```
mini-quality-control
├── mini-circuit-analysis (L1: basic statistics, normal distribution)
│   └── Basic math: mean, variance, standard deviation
├── mini-digital-signal-process (L3: sampling theory)
│   └── Sampling concepts → Acceptance sampling
├── mini-sensor-measurement (L7: measurement fundamentals)
│   └── Measurement concepts → Gage R&R
└── mini-control-automation (L2: process monitoring)
    └── Process control concepts → SPC

Required prior knowledge:
  1. Basic probability and statistics (normal distribution, CDF, mean, variance)
  2. Algebra (equation solving, function evaluation)
  3. Basic C programming (structs, pointers, arrays, dynamic allocation)
  4. Basic Lean 4 syntax (inductive types, theorems, pattern matching)

## Downstream Dependencies

Modules that depend on mini-quality-control:
  - mini-electronic-mfg-test (parent module)
  - mini-reliability-test (shares statistical methods)
  - mini-failure-analysis (uses defect classification)
  - mini-smt-assembly (uses process capability for SMT quality)
  - mini-pcb-design-fab (uses tolerancing concepts)

## Learning Pathway

1. **Start**: L1 Definitions → Understand quality vocabulary
2. **Core**: L4 Fundamental Laws → Shewhart limits, Cp/Cpk, OC curve
3. **Apply**: L5 Algorithms → Build control charts, design sampling plans
4. **Practice**: L6 Canonical Problems → Run examples with realistic data
5. **Extend**: L7 Applications → Automotive Gage R&R, Six Sigma metrics
6. **Advanced**: L8 Topics → Non-normal capability, CUSUM/EWMA
7. **Frontier**: L9 → AI-based quality, digital twin concepts
