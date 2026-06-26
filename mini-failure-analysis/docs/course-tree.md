# Course Dependency Tree: mini-failure-analysis

## Prerequisites
```
mini-statistics-and-probability
  └── Probability distributions, MLE, hypothesis testing
mini-circuit-analysis
  └── Basic circuit failure modes (open/short/drift)
mini-analog-electronics / mini-digital-electronics
  └── Semiconductor device physics → failure mechanisms
mini-electromagnetic-wave
  └── EM principles for TDDB, ESD models
mini-communication-principle
  └── Signal integrity → timing violations, noise failures
```

## This Module Depends On
- Statistics: distribution fitting, MLE, confidence intervals
- Materials science: electromigration, corrosion, fatigue
- Semiconductor physics: TDDB, HCI, NBTI mechanisms
- Thermal management: Arrhenius acceleration, thermal runaway

## Downstream Modules That Depend on This
- mini-reliability-test (reliability testing and qualification)
- mini-quality-control (SPC, acceptance sampling based on reliability)
- mini-electronic-packaging (package-related failure mechanisms)
- mini-pcb-design-fab (DFR - Design for Reliability)
