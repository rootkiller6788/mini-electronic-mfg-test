# mini-quality-control — Quality Control for Electronics Manufacturing

Statistical quality control library implementing SPC control charts, acceptance sampling, process capability analysis, Gage R&R measurement system analysis, and Six Sigma metrics for electronics manufacturing.

## Module Status: COMPLETE ✅

| Level | Status | Details |
|-------|--------|---------|
| L1 Definitions | **Complete** | 15 core definitions with C struct/typedef |
| L2 Core Concepts | **Complete** | 13 concepts implemented |
| L3 Math Structures | **Complete** | 9 mathematical structures |
| L4 Fundamental Laws | **Complete** | 12 theorems with C verification + Lean |
| L5 Algorithms/Methods | **Complete** | 22 algorithms |
| L6 Canonical Problems | **Complete** | 3 end-to-end examples |
| L7 Applications | **Partial+** | 6 applications (≥2 required) |
| L8 Advanced Topics | **Partial+** | 4 advanced topics (≥1 required) |
| L9 Research Frontiers | **Partial** | Documented only |

**Score: 17/18** · All tests pass (42/42). L1-L6 Complete. L7-L9 Partial+.

## Line Count Verification

```
include/ + src/  =  4,676 lines  (≥ 3,000 ✓)
  include/: 1,610 lines (5 headers)
  src/:     3,066 lines (5 .c + 1 .lean)
```

## Core Definitions (L1)

| Term | Symbol | Definition |
|------|--------|------------|
| Process Capability | Cp | (USL-LSL)/(6σ_within) — potential |
| Actual Capability | Cpk | min((USL-μ)/(3σ), (μ-LSL)/(3σ)) |
| Performance | Pp/Ppk | Cp/Cpk with overall σ |
| Taguchi Index | Cpm | Penalizes off-target variation |
| AQL | — | Acceptable Quality Level (α risk) |
| LTPD | — | Lot Tolerance Percent Defective (β risk) |
| OC Curve | Pa(p) | Probability of lot acceptance |
| AOQ/AOQL | — | Average Outgoing Quality / Limit |
| ATI | — | Average Total Inspection |
| GR&R | — | Gage Repeatability & Reproducibility |
| NDC | — | Number of Distinct Categories |
| DPMO | — | Defects Per Million Opportunities |
| Six Sigma | — | 3.4 DPMO target with 1.5σ shift |

## Core Theorems (L4)

| Theorem | Formula | Verification |
|---------|---------|-------------|
| Shewhart Limits | UCL/LCL = μ ± 3σ/√n | C: `qc_shewhart_control_limits()` |
| Process Capability | Cp = (USL-LSL)/(6σ) | C: `qc_cp()` + `test_cp_centered()` |
| Cpk ≤ Cp | min(CPU, CPL) ≤ (USL-LSL)/(6σ) | C: `qc_cpk()` + Lean theorem |
| Cpm = Cp (on-target) | τ = σ when μ = T | C: `qc_cpm()` + Lean theorem |
| OC Curve | Σ C(n,i)·p^i·(1-p)^{n-i} | C: `qc_oc_curve()` + `test_oc_curve_binomial()` |
| AOQ | p·Pa·(N-n)/N | C: `qc_aoq()` |
| DPMO ↔ Sigma | σ = Φ⁻¹(1-DPMO/10⁶)+1.5 | C: `qc_dpmo_to_sigma()` |
| Rolled Yield | Y_RT = Π Y_FPi | C: `qc_rolled_throughput_yield()` |
| ANOVA Variance | σ²_total = Σσ²_components | C: `qc_grr_anova_method()` + Lean |

## Core Algorithms (L5)

| Algorithm | Method | Complexity |
|-----------|--------|------------|
| X-bar Chart | Shewhart with A2 factors | O(k) subgroups |
| R/S/p/np/c/u Charts | Distribution-specific limits | O(k) |
| I-MR Chart | Moving range of span m | O(n) |
| CUSUM | Two-sided tabular (Page, 1954) | O(n) |
| EWMA | Exponentially weighted (Roberts, 1959) | O(n) |
| Western Electric Rules | Sequential pattern detection | O(k·r) subgroups·rules |
| Sampling Plan Design | Iterate (c,n) with binomial verification | O(max_c · log(n_range)) |
| ISO 2859 Lookup | Table-based code letter + AQL mapping | O(1) |
| AOQL | Golden-section search on AOQ(p) | O(log(1/ε)) |
| Gage R&R Range | Operator range / d2 | O(no·np·nr) |
| Gage R&R ANOVA | Two-way ANOVA with interaction | O(no·np·nr) |
| Non-Normal Cp | Clements percentile method | O(n log n) |
| Box-Cox Capability | Grid search λ ∈ [-5,5] | O(n·grid_size) |
| ARL Shewhart | 1/(2Φ(-k)) | O(1) |
| ARL CUSUM | Siegmund approximation | O(1) |
| Pattern Detection | Stratification/Mixture/Systematic | O(n) |
| Six Sigma Assessment | DPMO + Yield + COPQ | O(1) |

## Classic Problems (L6)

1. **SPC Dashboard** — PCB solder paste thickness monitoring with X-bar/R charts, capability analysis, and Western Electric rule detection
2. **Sampling Plan Design** — Design single sampling plan for ECU resistor incoming inspection (AQL=1%, LTPD=5%) with OC curve analysis and ISO 2859 comparison
3. **Gage R&R Study** — Measurement System Analysis for DMM voltage measurement with 10 parts × 3 operators × 3 replicates using Range, X-bar&R, and ANOVA methods

## Nine-School Curriculum Mapping

| School | Key Course | Topic Match |
|--------|-----------|-------------|
| MIT | 2.830J/6.780J SQC | SPC, Shewhart, CUSUM, EWMA |
| Stanford | MS&E 324 Stochastic | OC Curves, Acceptance Sampling |
| Berkeley | IEOR 165 Stats | Process Capability, ANOVA |
| Illinois | IE 300 Data Analysis | Gage R&R, MSA |
| Michigan | IOE 466 SQC | Six Sigma, DMAIC, DPMO |
| Georgia Tech | ISyE 6402 Time Series | ARL, CUSUM pattern detection |
| TU Munich | MW 2249 Qualitätsmgmt | ISO 2859, AQL/LTPD |
| ETH | 227-0663 Qualitätskontrolle | SPC, MSA, Capability |
| Tsinghua | 70160303 质量管理 | Full coverage |

## Build & Run

```bash
make          # Build library + test
make test     # Run test suite (42 tests)
make examples # Build all 3 examples
./example_spc_dashboard   # SPC dashboard demo
./example_sampling_plan   # Sampling plan design demo
./example_grr_study       # Gage R&R study demo
make clean    # Remove build artifacts
```

## References

- Montgomery, "Introduction to Statistical Quality Control" (2020, 8th ed.)
- Juran & Godfrey, "Juran's Quality Handbook" (1999, 5th ed.)
- AIAG, "Measurement Systems Analysis" (MSA 4th ed., 2010)
- Schilling & Neubauer, "Acceptance Sampling in Quality Control" (2017, 3rd ed.)
- ISO 2859-1:1999 / ANSI/ASQ Z1.4-2008 Sampling by Attributes
- MIL-STD-1916 DoD Preferred Methods for Acceptance
- Shewhart, "Economic Control of Quality of Manufactured Product" (1931)
- Western Electric, "Statistical Quality Control Handbook" (1956)
- Kotz & Johnson, "Process Capability Indices" (1993)
- Dodge & Romig, "Sampling Inspection Tables" (1959)
