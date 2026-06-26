# Course Alignment — mini-pcb-design-fab

## Nine-School Curriculum Mapping

| School | Course | Topics Covered | Implementation |
|--------|--------|---------------|---------------|
| **MIT** | 6.003 Signal Processing | Impedance, reflection, propagation | pcb_impedance, pcb_signal_integrity |
| **MIT** | 6.630 EM Waves | Transmission lines, stripline, microstrip | pcb_impedance: microstrip/stripline Z0 |
| **Stanford** | EE359 Wireless | RF PCB, impedance control, Rogers materials | pcb_stackup: rf_4layer, pcb_impedance |
| **Stanford** | EE247 Optical | High-speed digital design principles | pcb_signal_integrity: eye diagram, BER |
| **Berkeley** | EE117 EM | EM wave propagation, skin effect | pcb_signal_integrity: skin_depth, propagation |
| **Berkeley** | EE123 DSP | Digital signal processing on PCB | Signal integrity for high-speed digital |
| **Illinois** | ECE 451 EM | EM theory for PCB interconnects | Transmission line models |
| **Illinois** | ECE 459 Comm | Communication PCB design | Differential pairs, impedance control |
| **Michigan** | EECS 411 Microwave | Microwave PCB design | Rogers materials, Hammerstad model |
| **Georgia Tech** | ECE 6350 EM | Computational EM for packaging | Plane spreading resistance |
| **TU Munich** | High-Frequency Eng. | RF PCB, microstrip, CPW | All impedance calculations |
| **ETH** | 227-0455 EM | EM for electronic systems | Full transmission line theory |
| **清华** | 电磁场 | Maxwell → transmission line | Microstrip/stripline theory |
| **清华** | 信号与系统 | Transmission line impedance | Characteristic impedance, Γ |
| **清华** | 通信原理 | High-speed digital PCB | SI, crosstalk, eye diagrams |

## Key Textbooks
- Johnson & Graham, "High-Speed Digital Design" (1993) — Ch. 4-5: Transmission lines, crosstalk
- Bogatin, "Signal and Power Integrity — Simplified" (2009) — Ch. 7-13: SI analysis
- IPC-2221/2222 — PCB design standards
- IPC-2141 — Controlled impedance circuit boards
- IPC-2152 — Current-carrying capacity
- Coombs, "Printed Circuits Handbook" (7th Ed, 2016) — Manufacturing processes
