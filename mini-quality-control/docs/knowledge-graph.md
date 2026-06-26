# Knowledge Graph — mini-quality-control

## L1: Definitions ✅ Complete
| ID | Definition | C Struct/Enum | File |
|----|-----------|---------------|------|
| L1.1 | Quality Characteristic Type | `qc_char_type_t` | quality_control.h |
| L1.2 | Defect Severity Classification | `qc_defect_class_t` | quality_control.h |
| L1.3 | Sampling Plan Type | `qc_sample_type_t` | quality_control.h |
| L1.4 | Control Chart Type | `qc_chart_type_t` | quality_control.h |
| L1.5 | Western Electric Rules | `qc_rule_type_t` | quality_control.h |
| L1.6 | Process Capability Indices | `qc_capability_t` | quality_control.h |
| L1.7 | Sampling Plan Parameters | `qc_sampling_plan_t` | quality_control.h |
| L1.8 | Lot Inspection Result | `qc_lot_result_t` | quality_control.h |
| L1.9 | Control Chart Subgroup | `qc_subgroup_t` | quality_control.h |
| L1.10 | Full Control Chart | `qc_control_chart_t` | quality_control.h |
| L1.11 | Gage R&R Result | `qc_grr_result_t` | quality_control.h |
| L1.12 | Six Sigma Metrics | `qc_sixsigma_metrics_t` | quality_control.h |
| L1.13 | Pareto Analysis Item | `qc_pareto_item_t` | quality_control.h |
| L1.14 | Gage R&R Trial | `qc_grr_trial_t` | gage_rr.h |
| L1.15 | Gage R&R Study | `qc_grr_study_t` | gage_rr.h |

## L2: Core Concepts ✅ Complete
| ID | Concept | Implementation | File |
|----|---------|---------------|------|
| L2.1 | Shewhart Control Limits | `qc_shewhart_control_limits()` | quality_core.c |
| L2.2 | Control Chart Constants (d2, c4, A2) | `QC_D2[]`, `QC_C4[]`, `QC_A2[]` | quality_core.c |
| L2.3 | Western Electric Rule Detection | `qc_apply_western_electric_rules()` | quality_core.c |
| L2.4 | Process Stability State | `qc_stability_state_t` | quality_control.h |
| L2.5 | Burn-in / Bathtub Analogy | SPC as monitoring tool | spc_charts.c |
| L2.6 | NDC (Number of Distinct Categories) | `qc_grr_ndc()` | gage_rr_analysis.c |
| L2.7 | Discrimination Ratio | `qc_grr_discrimination_ratio()` | gage_rr_analysis.c |
| L2.8 | Process Capability vs Performance | Cp/Cpk vs Pp/Ppk | process_capability.c |
| L2.9 | OC Curve Interpretation | `qc_oc_curve()` | quality_core.c |
| L2.10 | AOQ/AOQL Concept | `qc_aoq()`, `qc_find_aoql()` | quality_core.c, sampling_plan.c |
| L2.11 | ATI (Average Total Inspection) | `qc_ati()` | quality_core.c |
| L2.12 | Switching Rules (ISO 2859) | `qc_switching_normal_to_tightened()` | sampling_plan.c |
| L2.13 | Measurement Bias/Linearity/Stability | `qc_grr_bias_analysis()` etc. | gage_rr_analysis.c |

## L3: Mathematical Structures ✅ Complete
| ID | Structure | Implementation | File |
|----|-----------|---------------|------|
| L3.1 | Normal CDF (Phi) | `normcdf()` | quality_core.c |
| L3.2 | Inverse Normal CDF | `normsinv()` | quality_core.c |
| L3.3 | Binomial Distribution | `binom_pmf()` | sampling_plan.c |
| L3.4 | Poisson Distribution | `poisson_pmf()` | quality_core.c |
| L3.5 | Hypergeometric Distribution | `hypergeometric_pmf()` | quality_core.c |
| L3.6 | Chi-square Quantile (Wilson-Hilferty) | `chi2_quantile_approx()` | process_capability.c |
| L3.7 | Box-Cox Transformation | `boxcox_transform()` | process_capability.c |
| L3.8 | ANOVA Variance Decomposition | `qc_grr_anova_method()` | gage_rr_analysis.c |
| L3.9 | Subgroup Statistics | `qc_compute_subgroups()` | spc_charts.c |

## L4: Fundamental Laws ✅ Complete
| ID | Law/Theorem | C Implementation | File |
|----|------------|-----------------|------|
| L4.1 | Shewhart Control Limits: μ±3σ/√n | `qc_shewhart_control_limits()` | quality_core.c |
| L4.2 | Cp = (USL-LSL)/(6σ_within) | `qc_cp()` | quality_core.c |
| L4.3 | Cpk = min(CPU, CPL) | `qc_cpk()` | quality_core.c |
| L4.4 | Pp/Ppk with overall σ | `qc_pp_ppk()` | quality_core.c |
| L4.5 | Taguchi Cpm = (USL-LSL)/(6τ) | `qc_cpm()` | quality_core.c |
| L4.6 | OC Curve: Pa(p) = ΣC(n,i)p^i(1-p)^{n-i} | `qc_oc_curve()` | quality_core.c |
| L4.7 | AOQ = p·Pa·(N-n)/N | `qc_aoq()` | quality_core.c |
| L4.8 | ATI = n + (1-Pa)(N-n) | `qc_ati()` | quality_core.c |
| L4.9 | DPMO ↔ Sigma Level | `qc_dpmo_to_sigma()`, `qc_sigma_to_dpmo()` | quality_core.c |
| L4.10 | Yield = Φ(USL-μ/σ) - Φ(LSL-μ/σ) | `qc_yield_normal()` | quality_core.c |
| L4.11 | Y_RT = Π Y_FPi | `qc_rolled_throughput_yield()` | quality_core.c |
| L4.12 | Cpk ≤ Cp (centered equality) | `qc_cpk()` (verified by test) | quality_core.c |

## L5: Algorithms/Methods ✅ Complete
| ID | Algorithm | Implementation | File |
|----|-----------|---------------|------|
| L5.1 | X-bar Chart Construction | `qc_xbar_chart_init()` | spc_charts.c |
| L5.2 | R Chart Construction | `qc_r_chart_init()` | spc_charts.c |
| L5.3 | S Chart Construction | `qc_s_chart_init()` | spc_charts.c |
| L5.4 | p-Chart Construction | `qc_p_chart_init()` | spc_charts.c |
| L5.5 | np-Chart Construction | `qc_np_chart_init()` | spc_charts.c |
| L5.6 | c-Chart Construction | `qc_c_chart_init()` | spc_charts.c |
| L5.7 | u-Chart Construction | `qc_u_chart_init()` | spc_charts.c |
| L5.8 | I-MR Chart Construction | `qc_imr_chart_init()` | spc_charts.c |
| L5.9 | CUSUM Two-Sided Tabular | `qc_cusum_two_sided()` | spc_charts.c |
| L5.10 | EWMA Chart | `qc_ewma_chart()` | spc_charts.c |
| L5.11 | Single Sampling Plan Design | `qc_design_single_plan()` | sampling_plan.c |
| L5.12 | Double Sampling Plan Design | `qc_design_double_plan()` | sampling_plan.c |
| L5.13 | ISO 2859 Table Lookup | `qc_iso2859_code_letter()` etc. | sampling_plan.c |
| L5.14 | AOQL Golden-Section Search | `qc_find_aoql()` | sampling_plan.c |
| L5.15 | Gage R&R Range Method | `qc_grr_range_method()` | gage_rr_analysis.c |
| L5.16 | Gage R&R X-bar & R Method | `qc_grr_xbar_r_method()` | gage_rr_analysis.c |
| L5.17 | Gage R&R ANOVA Method | `qc_grr_anova_method()` | gage_rr_analysis.c |
| L5.18 | Process Capability Analysis | `qc_capability_analysis()` | spc_charts.c |
| L5.19 | Six Sigma Assessment | `qc_sixsigma_assessment()` | process_capability.c |
| L5.20 | ARL Computation (Shewhart, CUSUM, EWMA) | `qc_arl_shewhart()` etc. | spc_charts.c |
| L5.21 | Subgroup Statistics Computation | `qc_compute_subgroups()` | spc_charts.c |
| L5.22 | Confidence Intervals (Cp, Cpk) | `qc_cp_confidence_interval()` | process_capability.c |

## L6: Canonical Problems ✅ Complete
| ID | Problem | Example File |
|----|---------|-------------|
| L6.1 | SPC Dashboard for PCB Assembly | `example_spc_dashboard.c` |
| L6.2 | Sampling Plan Design for ECU Components | `example_sampling_plan.c` |
| L6.3 | Gage R&R Study for DMM Voltage Measurement | `example_grr_study.c` |

## L7: Applications ✅ Partial+ (6 ≥ 2 required)
| ID | Application | Implementation | Keywords |
|----|------------|---------------|----------|
| L7.1 | Automotive Gage R&R (AIAG MSA) | `qc_grr_anova_method()` | AIAG, MSA, automotive |
| L7.2 | Six Sigma DMAIC Metrics | `qc_sixsigma_assessment()` | Motorola, Six Sigma |
| L7.3 | ISO 2859/ANSI Z1.4 Sampling | `qc_iso2859_code_letter()` | ISO, ANSI |
| L7.4 | MIL-STD-1916 Zero c Plans | `qc_milstd1916_plan()` | MIL-STD, DoD |
| L7.5 | VDA 5 Measurement Capability | Lean formalization | VDA, German automotive |
| L7.6 | COPQ Estimation | `qc_estimate_copq()` | Juran, cost |

## L8: Advanced Topics ✅ Partial+ (4 ≥ 1 required)
| ID | Topic | Implementation | File |
|----|-------|---------------|------|
| L8.1 | Clements Non-Normal Capability | `qc_capability_clements()` | process_capability.c |
| L8.2 | Box-Cox Transformation Capability | `qc_capability_boxcox()` | process_capability.c |
| L8.3 | CUSUM/EWMA Advanced Charts | `qc_cusum_two_sided()`, `qc_ewma_chart()` | spc_charts.c |
| L8.4 | Pattern Recognition (Stratification/Mixture) | `qc_detect_stratification()` | spc_charts.c |

## L9: Research Frontiers ✅ Partial
| ID | Topic | Status |
|----|-------|--------|
| L9.1 | AI-based SPC (ML anomaly detection) | Documented only |
| L9.2 | Real-time Quality Digital Twin | Documented only |
