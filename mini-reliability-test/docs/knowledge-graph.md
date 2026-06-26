# Knowledge Graph — mini-reliability-test

## L1: Definitions ✅ Complete
| ID | Definition | C Struct | Lean Def | File |
|----|-----------|----------|----------|------|
| L1.1 | Reliability R(t) | `reliability_metrics_t` | — | reliability.h |
| L1.2 | Failure Rate λ(t) (Hazard) | `reliability_metrics_t.failure_rate` | — | reliability.h |
| L1.3 | MTTF, MTBF, MTTR | `reliability_metrics_t` | — | reliability.h |
| L1.4 | FIT (Failures In Time) | `reliability_metrics_t.fit_rate` | — | reliability.h |
| L1.5 | Availability A | `reliability_metrics_t.availability` | — | reliability.h |
| L1.6 | Bathtub Curve | `bathtub_curve_t` | — | reliability.h |
| L1.7 | Failure Mode/Severity | `failure_mode_t` | — | reliability.h |
| L1.8 | Weibull Distribution | `weibull_params_t` | — | weibull.h |
| L1.9 | B-life (B10, B1) | `weibull_b_life()` | — | weibull.h |
| L1.10 | Accelerated Life Test | `alt_profile_t` | — | alt.h |
| L1.11 | HALT/HASS | `halt_profile_t` | — | halt_hass.c |
| L1.12 | Censoring (Type I/II) | `censor_type_t` | — | life_data.h |
| L1.13 | Reliability Block Diagram | `rbd_system_t` | — | rbd.h |

## L2: Core Concepts ✅ Complete
| ID | Concept | Implementation | File |
|----|---------|---------------|------|
| L2.1 | Bathtub Curve Phases | `bathtub_hazard()` — piecewise model | reliability_core.c |
| L2.2 | Infant Mortality (β<1) | `conditional_reliability_burnin()` | reliability_core.c |
| L2.3 | Useful Life (β=1, exponential) | `reliability_exponential()` | reliability_core.c |
| L2.4 | Wearout (β>1) | `hazard_weibull()` | weibull_analysis.c |
| L2.5 | Series Reliability | `rbd_series_reliability()` | rbd_analysis.c |
| L2.6 | Parallel Redundancy | `rbd_parallel_reliability()` | rbd_analysis.c |
| L2.7 | k-out-of-n Voting | `rbd_k_of_n_reliability()` | rbd_analysis.c |
| L2.8 | Cold Standby | `rbd_cold_standby_reliability()` | rbd_analysis.c |
| L2.9 | Burn-in Optimization | `optimize_burnin_duration()` | reliability_core.c |
| L2.10 | ALT Concept | `arrhenius_af()` / multi-stress | alt_models.c |
| L2.11 | HALT (Highly Accelerated Life Test) | `halt_knee_detection()` | halt_hass.c |
| L2.12 | HASS (Highly Accelerated Stress Screen) | `hass_profile_from_halt()` | halt_hass.c |
| L2.13 | Stress-Strength Interference | `halt_operational_margin()` | halt_hass.c |

## L3: Mathematical Structures ✅ Complete
| ID | Structure | Implementation | File |
|----|-----------|---------------|------|
| L3.1 | Weibull PDF/CDF/Hazard | `weibull_pdf()`, `weibull_cdf()`, `weibull_hazard()` | weibull_analysis.c |
| L3.2 | Lognormal Reliability | `reliability_lognormal()` | reliability_core.c |
| L3.3 | Gamma Reliability | `reliability_gamma()` | reliability_core.c |
| L3.4 | Weibull Mean/Variance | `weibull_mean()`, `weibull_variance()` | weibull_analysis.c |
| L3.5 | Mixed Weibull | `weibull_mixed_cdf()` | weibull_analysis.c |
| L3.6 | Competing Risks | `weibull_competing_risk_reliability()` | weibull_analysis.c |
| L3.7 | Survival Function S(t) | `kaplan_meier_t` | life_data.h |
| L3.8 | Cumulative Hazard H(t) | `nelson_aalen_t` | life_data.h |
| L3.9 | Life Table | `life_table_t` | life_data.h |

## L4: Fundamental Laws ✅ Complete
| ID | Law/Theorem | C Implementation | File |
|----|------------|-----------------|------|
| L4.1 | Exponential Failure Law: R(t)=exp(-λt) | `reliability_exponential()` | reliability_core.c |
| L4.2 | Weibull Failure Law: F(t)=1-exp(-(t/η)^β) | `weibull_cdf()` | weibull_analysis.c |
| L4.3 | Arrhenius Equation: AF=exp[(Ea/k)(1/T1-1/T2)] | `arrhenius_af()` | alt_models.c |
| L4.4 | Eyring Model (T+V combined stress) | `eyring_af()` | alt_models.c |
| L4.5 | Coffin-Manson: AF=(ΔT1/ΔT2)^m | `coffin_manson_af()` | alt_models.c |
| L4.6 | Peck Humidity Model | `peck_af()` | alt_models.c |
| L4.7 | Black's Electromigration Eq | `black_electromigration_mttf()` | alt_models.c |
| L4.8 | MTTF via Integration: ∫R(t)dt | `compute_mttf()` | reliability_core.c |
| L4.9 | Cox PH Model | `cox_ph_fit()` | life_data_analysis.c |
| L4.10 | MIL-HDBK-217F: λ=λb·πT·πQ·πE | `mil_hdbk_217_failure_rate()` | reliability_core.c |
| L4.11 | Epstein-Sobel MTTF confidence | `mttf_confidence_bounds_exponential()` | reliability_core.c |
| L4.12 | Likelihood Ratio Test (Wilks) | `weibull_likelihood_ratio_test()` | weibull_analysis.c |

## L5: Algorithms/Methods ✅ Complete
| ID | Algorithm | Implementation | File |
|----|-----------|---------------|------|
| L5.1 | Weibull MLE (complete data) | `weibull_mle_complete()` — Newton-Raphson | weibull_analysis.c |
| L5.2 | Weibull MLE (censored data) | `weibull_mle_censored()` — 2D Newton | weibull_analysis.c |
| L5.3 | Median Rank Regression | `weibull_rank_regression()` — Benard | weibull_analysis.c |
| L5.4 | Fisher Information Matrix | `weibull_fisher_info()` | weibull_analysis.c |
| L5.5 | Wald Confidence Bounds | `weibull_confidence_bounds()` | weibull_analysis.c |
| L5.6 | Kaplan-Meier Estimator | `kaplan_meier_estimate()` | life_data_analysis.c |
| L5.7 | Nelson-Aalen Estimator | `nelson_aalen_estimate()` | life_data_analysis.c |
| L5.8 | Life Table (Actuarial) | `life_table_estimate()` | life_data_analysis.c |
| L5.9 | Log-Rank Test | `log_rank_test()` | life_data_analysis.c |
| L5.10 | Exponential MLE (censored) | `exponential_mle_censored()` | life_data_analysis.c |
| L5.11 | Golden-Section Search (burn-in) | `optimize_burnin_duration()` | reliability_core.c |
| L5.12 | RBD k-of-n (Barlow-Heidtmann) | `rbd_k_of_n_reliability()` | rbd_analysis.c |
| L5.13 | Minimal Cut Sets | `rbd_minimal_cut_sets()` | rbd_analysis.c |
| L5.14 | Birnbaum Importance | `rbd_birnbaum_importance()` | rbd_analysis.c |
| L5.15 | Cox PH (Newton-Raphson) | `cox_ph_fit()` | life_data_analysis.c |
| L5.16 | ALT Sample Size (binomial) | `alt_sample_size_success_testing()` | alt_models.c |
| L5.17 | ALT Duration (χ² method) | `alt_test_duration()` | alt_models.c |

## L6: Canonical Problems ✅ Complete
| ID | Problem | Example/Solution | File |
|----|---------|-----------------|------|
| L6.1 | ALT Data Analysis: Capacitor Life | `example_alt_analysis.c` | examples/ |
| L6.2 | System RBD: Automotive ECU | `example_system_rbd.c` | examples/ |
| L6.3 | Optimal Burn-in Time | `example_burnin_optimization.c` | examples/ |

## L7: Applications ⬜ Partial+ (6 covered)
| ID | Application | Implementation | Context |
|----|------------|---------------|---------|
| L7.1 | AEC-Q100 Automotive Qualification | `alt_profile_t` + Arrhenius/Coffin-Manson | alt_models.c |
| L7.2 | MIL-HDBK-217F Reliability Prediction | `mil_hdbk_217_failure_rate()` | reliability_core.c |
| L7.3 | Field Reliability Analysis (ISO 26262) | `empirical_reliability_metrics()`, `rbd_field_reliability_estimate()` | reliability_core.c, rbd_analysis.c |
| L7.4 | HALT/HASS Production Screening | `halt_profile_t`, `hass_profile_from_halt()` | halt_hass.c |
| L7.5 | JEDEC HAST Qualification | `peck_af()` per JESD22-A110 | alt_models.c |
| L7.6 | Automotive ECU System Reliability | `example_system_rbd.c` | examples/ |

## L8: Advanced Topics ⬜ Partial+ (3 covered)
| ID | Topic | Implementation | File |
|----|-------|---------------|------|
| L8.1 | Bayesian Gamma-Poisson Reliability | `bayes_update_gamma_poisson()`, `bayes_predictive_reliability()` | bayes_reliability.c |
| L8.2 | Bayesian Weibull via MCMC | `bayes_weibull_mcmc()` — Metropolis-Hastings | bayes_reliability.c |
| L8.3 | Empirical Bayes Shrinkage | `empirical_bayes_shrinkage()` | bayes_reliability.c |

## L9: Research Frontiers ⬜ Partial
| ID | Topic | Status |
|----|-------|--------|
| L9.1 | AI-driven Reliability Prediction | Documented only |
| L9.2 | Digital Twin for PHM | Documented only |
| L9.3 | Quantum Reliability Modeling | Documented only |
