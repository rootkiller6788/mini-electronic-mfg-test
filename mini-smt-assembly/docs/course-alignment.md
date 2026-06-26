# Course Alignment — mini-smt-assembly

## Nine-School Curriculum Mapping

### MIT — Massachusetts Institute of Technology

| Course | Chapters/Topics | Implemented In |
|--------|----------------|---------------|
| 2.875 Mechanical Assembly & Reliability | Solder joint mechanics, IMC growth, fatigue | `smt_intermetallic.c` |
| 6.780J Control of Manufacturing Processes | SPC, process capability, DPMO | `smt_core.c` |
| 2.008 Design & Manufacturing II | DFM for SMT, stencil design rules | `smt_paste.c` |

### Stanford University

| Course | Chapters/Topics | Implemented In |
|--------|----------------|---------------|
| ME 312 Advanced Manufacturing | Stencil printing, reflow, statistical control | `smt_paste.c`, `smt_reflow.c` |
| MSE 365 Kinetics of Materials | Diffusion, IMC growth, Arrhenius | `smt_intermetallic.c` |
| EE 292F Additive Manufacturing | Solder paste deposition, jetting | `smt_paste.c` |

### UC Berkeley

| Course | Chapters/Topics | Implemented In |
|--------|----------------|---------------|
| EECS 143 Microfabrication Technology | Thin film growth, diffusion, IMC | `smt_intermetallic.c` |
| IEOR 165 Engineering Statistics | SPC, Cp/Cpk, DPMO, yield models | `smt_core.c` |
| MSE 103 Phase Transformations | Solidification, IMC nucleation | `smt_intermetallic.c` |

### University of Illinois

| Course | Chapters/Topics | Implemented In |
|--------|----------------|---------------|
| ECE 340 Semiconductor Electronics | Packaging, thermal management | `smt_reflow.c` |
| ME 450 Modeling of Manufacturing | Process modeling, reflow simulation | `smt_reflow.c` |

### University of Michigan

| Course | Chapters/Topics | Implemented In |
|--------|----------------|---------------|
| MSE 565 Solder Reliability | Coffin-Manson, CTE mismatch, fatigue | `smt_intermetallic.c` |
| IOE 466 Statistical Quality Control | ANOVA for SMT, gauge R&R | `smt_core.c` |
| EECS 598-8 Electronic Packaging | IMC, thermal cycling, reliability | `smt_intermetallic.c` |

### Georgia Tech

| Course | Chapters/Topics | Implemented In |
|--------|----------------|---------------|
| ME 6222 Manufacturing Processes | SMT process optimization | `smt_core.c`, `smt_placement.c` |
| ECE 6455 Mechatronics | Pick-and-place, vision alignment | `smt_placement.c` |
| ISYE 6227 Reliability Engineering | Weibull for solder joints, ALT | `smt_intermetallic.c` (Coffin-Manson) |

### TU Munich

| Course | Chapters/Topics | Implemented In |
|--------|----------------|---------------|
| MW 2230 Fertigungstechnik | SMT processes, reflow profiling | `smt_reflow.c` |
| EI 78033 Aufbau- und Verbindungstechnik | Packaging, solder joining | `smt_core.c`, `smt_paste.c` |

### ETH Zurich

| Course | Chapters/Topics | Implemented In |
|--------|----------------|---------------|
| 151-0720 Production Engineering | SPC in electronics manufacturing | `smt_core.c`, `smt_quality.c` |
| 227-0662 Reliability Engineering | Solder joint fatigue, IPC-9701 | `smt_intermetallic.c` |

### Tsinghua University (清华)

| Course | Chapters/Topics | Implemented In |
|--------|----------------|---------------|
| 70168013 可靠性工程 | 焊点可靠性, Coffin-Manson, 热循环 | `smt_intermetallic.c` |
| 70128013 电子制造工程 | SMT工艺, 回流焊, 印刷, 贴片 | All core modules |
| 70158013 质量控制 | SPC, 六西格玛, 帕累托分析 | `smt_quality.c`, `smt_core.c` |

## Course Intersection Analysis

The strongest coverage overlap across all 9 schools is in:
1. **Solder joint reliability** (8/9 schools) — IMC growth, Coffin-Manson, thermal cycling
2. **Statistical process control** (7/9 schools) — Cp/Cpk, DPMO, yield models
3. **Reflow soldering** (6/9 schools) — thermal profiling, TAL, flux activation
4. **Stencil printing** (5/9 schools) — rheology, area ratio, release efficiency
