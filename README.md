# Mini Electronic Manufacturing & Test

A collection of **from-scratch, zero-dependency C implementations** of electronic manufacturing and semiconductor test methodologies. Each module maps to industry standards and top-tier university courses, bridging theory and practice by translating textbook formulas and IPC/JEDEC specifications into runnable C code.

## Sub-Modules

| Sub-Module | Topics | Key Courses |
|------------|--------|-------------|
| [mini-ate-test](mini-ate-test/) | ATE calibration, digital/mixed-signal test, multi-site testing, fault detection, binning, guard banding | MIT 6.002, Burns & Roberts, Bushnell & Agrawal |
| [mini-boundary-scan-jtag](mini-boundary-scan-jtag/) | Boundary-scan (IEEE 1149.1), JTAG TAP controller, BSR cells, chain topology, interconnect testing | MIT 6.004, IEEE 1149.1, Parker "Boundary-Scan Handbook" |
| [mini-electronic-packaging](mini-electronic-packaging/) | Package families (DIP, QFP, BGA, WLP), wire bonding, flip-chip, electrical parasitics, mechanical reliability | MIT 6.777J, Stanford MSE352, Tummala "Fundamentals of Microsystems Packaging" |
| [mini-failure-analysis](mini-failure-analysis/) | Failure modes, FMEA (AIAG), failure physics, root cause analysis, failure statistics | MIT 3.155J, JEDEC JEP122, IPC-SM-785 |
| [mini-pcb-design-fab](mini-pcb-design-fab/) | DRC, Gerber generation, impedance control, stackup design, DFM analysis, IPC-2221/6012 | IPC CID/CID+, MIT 6.002, Coombs "Printed Circuits Handbook" |
| [mini-quality-control](mini-quality-control/) | Gage R&R (MSA), SPC control charts, process capability (Cp/Cpk/Ppk), sampling plans, AIAG standards | MIT 2.830J, AIAG MSA/SPC, Montgomery "Statistical Quality Control" |
| [mini-reliability-test](mini-reliability-test/) | Accelerated Life Testing (ALT), Weibull distribution, life data analysis, RBD, bathtub curve | AEC-Q100, JEDEC JESD47/JESD91A, Nelson "Accelerated Testing" |
| [mini-smt-assembly](mini-smt-assembly/) | Solder paste rheology, pick-and-place optimization, reflow thermal profiling, SMD component models | IPC-A-610, IPC J-STD-001, Prasad "SMT: Principles and Practice" |

## Design Philosophy

- **Zero external dependencies** — pure C (C99/C11), only `libc` and `libm`
- **Self-contained modules** — each directory has its own `Makefile`, `include/`, `src/`, `examples/`, `demos/`, `tests/`
- **Standards-to-code mapping** — every module references IPC, JEDEC, AIAG, IEEE standards with direct formula implementations
- **Practical demos** — calibration routines, JTAG chain walkers, thermal profile simulators, SPC chart generators, and more

## Building

Each module is standalone. Navigate to a module directory and run:

```bash
cd mini-ate-test
make all    # build everything
make test   # run tests
```

Requires **GCC** and **GNU Make**.

## Project Structure

```
mini-electronic-mfg-test/
├── mini-ate-test/               # Automatic Test Equipment calibration & digital/mixed-signal test
├── mini-boundary-scan-jtag/     # Boundary-scan & JTAG (IEEE 1149.1) chain debugging
├── mini-electronic-packaging/   # IC package types, parasitics, wire bonding & flip-chip
├── mini-failure-analysis/       # FMEA, failure physics, root cause diagnostics & statistics
├── mini-pcb-design-fab/         # PCB design rules, Gerber output, impedance & DFM
├── mini-quality-control/        # SPC, Gage R&R, process capability & sampling plans
├── mini-reliability-test/       # ALT, Weibull analysis, life data & reliability block diagrams
└── mini-smt-assembly/           # Solder paste, pick-and-place, reflow profiling & SMD modeling
```

## License

MIT
