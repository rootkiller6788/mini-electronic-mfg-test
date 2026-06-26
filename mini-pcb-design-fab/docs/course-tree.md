# Course Tree — mini-pcb-design-fab

## Prerequisites
```
mini-pcb-design-fab
├── mini-circuit-analysis (basic RLC, Kirchhoff laws)
├── mini-analog-electronics (amplifiers, feedback)
├── mini-digital-electronics (logic levels, rise time)
├── mini-communication-principle (bandwidth, SNR, BER)
├── mini-digital-signal-process (FFT, filters)
├── mini-electromagnetic-wave (Maxwell, transmission lines)
└── mini-emc-signal-integrity (EMC, shielding)
```

## Dependents
```
mini-pcb-design-fab
├── mini-electronic-mfg-test (uses fabrication data, DRC)
├── mini-wireless-mobile-comm (RF PCB design)
├── mini-radar-remote-sensing (microwave PCB)
├── mini-optical-fiber-comm (high-speed digital PCB)
└── mini-iot-edge-computing (embedded PCB design)
```

## Knowledge Dependency Graph
```
Geometry (L1) → Stackup (L2) → Impedance (L4)
                                   ↓
                              Signal Integrity (L3-L6)
                                   ↓
                              Thermal (L3-L6)
                                   ↓
                              DRC (L5-L6)
                                   ↓
                              Gerber/Manufacturing (L5-L7)
```

## Research Frontiers (L9)
- Additive PCB manufacturing (3D-printed electronics)
- Embedded passive/active components in substrate
- Stretchable/flexible hybrid electronics
- AI-driven PCB auto-routing and optimization
- 3D heterogeneous integration (chiplets on interposer)
- Graphene and CNT-based interconnects for THz
