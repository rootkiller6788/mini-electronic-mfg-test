# Knowledge Graph — mini-ate-test

## L1: Definitions (Complete ✅)

| Definition | Type | Location |
|-----------|------|----------|
| Test Result (Pass/Fail/Marginal) | `AteResult` enum | `ate_core.h` |
| Bin Classification | `AteBin` enum | `ate_core.h` |
| Guard Band / Test Limits | `AteTestLimits` struct | `ate_core.h` |
| DUT Identification | `AteDutId` struct | `ate_core.h` |
| Measurement Record | `AteMeasurement` struct | `ate_core.h` |
| Pin Record | `AtePinRecord` struct | `ate_core.h` |
| ATE System State | `AteSystem` struct | `ate_core.h` |
| PMU Mode (FVMI/FCMV/FVMV/FCMI) | `AtePmuMode` enum | `ate_pmu.h` |
| PMU Range | `AtePmuRange` enum | `ate_pmu.h` |
| PMU Channel | `AtePmuChannel` struct | `ate_pmu.h` |
| Drive Format (NRZ/RZ/RO/SBC) | `AteDriveFormat` enum | `ate_digital.h` |
| Drive State / Compare State | `AteDriveState`, `AteCompareState` | `ate_digital.h` |
| Timing Set | `AteTimingSet` struct | `ate_digital.h` |
| Digital Vector / Pattern | `AteVector`, `AteDigitalPattern` | `ate_digital.h` |
| Digital Pin | `AteDigitalPin` struct | `ate_digital.h` |
| Fault Model Types | `AteFaultType` enum | `ate_fault.h` |
| Fault Descriptor / List | `AteFault`, `AteFaultList` | `ate_fault.h` |
| SCOAP Metrics | `AteScoapMetrics` struct | `ate_fault.h` |
| JTAG Cell / Chain | `AteJtagCell`, `AteJtagChain` | `ate_fault.h` |
| Calibration Models (Linear/Poly/MultiRange) | `AteCalLinear`, etc. | `ate_calibration.h` |
| Yield Models | `AteYieldModel` enum | `ate_yield.h` |
| ADC/DAC/ PLL/ RF Results | `AteAdcResult`, etc. | `ate_mixed_signal.h` |
| ENOB, SINAD, SNR, SFDR, THD, INL, DNL | Functions + structs | `ate_mixed_signal.h` |
| EVM, Noise Figure, IIP3, Phase Noise | Functions | `ate_mixed_signal.h` |
| Lean definitions | `TestResult`, `TestBin`, `PmuMode`, `FaultType` | `ate_formal.lean` |

## L2: Core Concepts (Complete ✅)

| Concept | Implementation |
|---------|---------------|
| Guard band application (ISO 14253-1) | `ate_compute_guard_band()` |
| Result classification against limits | `ate_classify_result()` |
| Final bin resolution (priority order) | `ate_resolve_final_bin()` |
| Test time estimation model | `ate_estimate_test_time()` |
| Multi-site throughput efficiency | `ate_multisite_throughput()` |
| PMU modes: FVMI, FCMV, FVMV, FCMI | `ate_pmu_configure()` |
| DC parametric tests (continuity, leakage, VOH/VOL, IDD) | `ate_pmu_*.c` |
| Kelvin 4-wire sensing | `ate_pmu_kelvin_resistance()` |
| Digital pattern execution / functional test | `ate_digital_execute()` |
| Timing closure verification | `ate_digital_timing_closure()` |
| Fault equivalence and collapsing | `ate_fault_collapse()` |
| Fault coverage computation | `ate_fault_compute_coverage()` |
| 2-point / multi-point calibration | `ate_cal_two_point()`, `ate_cal_polynomial()` |
| Golden unit calibration | `ate_cal_golden_unit()` |
| Coherent ADC sampling | `ate_adc_histogram()` |
| FFT-based spectral analysis | SNR/SINAD/SFDR/THD functions |
| Y-factor noise figure measurement | `ate_rf_noise_figure_yfactor()` |
| Yield computation from bin counts | `ate_compute_yield()` |
| Wafer edge die detection | `ate_yield_is_edge_die()` |
| Calibration traceability chain | `ate_cal_uncertainty_chain()` |
| JTAG SAMPLE/PRELOAD/BYPASS | `ate_jtag_*()` |

## L3: Mathematical Structures (Complete ✅)

| Structure | Implementation |
|-----------|---------------|
| Normal distribution CDF/probit (guard band, escape prob) | `ate_escape_probability()`, `ate_sample_size_for_limits()` |
| Ohm's Law in PMU context | `ate_pmu_kelvin_resistance()` |
| Error propagation (delta method) | Kelvin resistance uncertainty |
| Poisson distribution (yield, redundant repair) | `ate_yield_poisson()`, `ate_yield_redundant_repair()` |
| Gamma distribution (NB yield) | `ate_yield_negative_binomial()` |
| Least-squares (calibration, sine fit) | `ate_cal_polynomial()`, `ate_adc_sine_fit_3param()` |
| Vandermonde matrix / normal equations | `ate_cal_polynomial()` |
| Cramer's rule (3x3) for sine fit | `ate_adc_sine_fit_3param()` |
| Boolean vector operations (pattern gen) | `ate_digital_generate_*()` |
| CDF rational approximations (Abramowitz & Stegun) | `ate_escape_probability()`, `ate_digital_q_factor()` |
| Moran's I spatial autocorrelation | `ate_yield_morans_i()` |
| Median/MAD robust statistics (SBL) | `ate_yield_sbl_limits()` |
| Welford's online algorithm (running stats) | `ate_dynamic_pat_update()` |
| Horner's method for polynomial evaluation | `ate_cal_apply_polynomial()` |
| Gaussian elimination with pivoting | `ate_cal_polynomial()` |
| Box-Muller / noise simulation | `ate_pmu_averaged_measurement()` |
| Exponential settling model (tau = RC) | `ate_pmu_wait_for_settling()` |
| Wright's learning curve | `ate_yield_ramp_curve()` |

## L4: Fundamental Laws (Complete ✅)

| Law / Theorem | Proof / Verification |
|---------------|---------------------|
| ISO 14253-1 Decision Rules (guard band) | `ate_compute_guard_band()` verified by test |
| Poisson Yield Law: Y = exp(-D0*A) | `ate_yield_poisson()` tested |
| Williams-Brown Defect-Yield Relation: DL = 1 - Y^(1-FC) | `ate_fault_min_coverage_for_dpm()` |
| GUM Measurement Uncertainty (ISO 98-3) | `ate_cal_expanded_uncertainty()` |
| CLT: Standard error = sigma/sqrt(N) | `ate_pmu_averaged_measurement()` |
| Nyquist: t_min = 0.35/BW | `ate_digital_min_pulse_width()` |
| IEEE 1241-2010 ADC ENOB: ENOB = (SINAD-1.76)/6.02 | `ate_adc_enob_from_sinad()` |
| Guard Band Monotonicity Theorem | `ate_formal.lean` (stated) |
| Poisson Yield Bounds [0,1] | `ate_formal.lean` (stated) |
| Kelvin Error Propagation Symmetry | `ate_formal.lean` (proved: `native_decide`) |

## L5: Algorithms/Methods (Complete ✅)

| Algorithm | Implementation |
|-----------|---------------|
| Autoranging with hysteresis | `ate_pmu_autorange_voltage/current()` |
| Kelvin resistance measurement | `ate_pmu_kelvin_resistance()` |
| Binary count pattern generation | `ate_digital_generate_count_pattern()` |
| Walking ones/zeros pattern generation | `ate_digital_generate_walking_ones/zeros()` |
| LFSR pseudo-random pattern generation | `ate_lfsr_next/generate_patterns()` |
| Schmoo plot 2D parameter search | `ate_digital_schmoo_search()` |
| 2-point linear calibration | `ate_cal_two_point()` |
| Multi-point polynomial calibration (LS) | `ate_cal_polynomial()` |
| Interleaved ADC gain/offset cal | `ate_cal_interleaved_adc()` |
| Golden unit calibration | `ate_cal_golden_unit()` |
| ADC histogram method (IEEE 1241) | `ate_adc_histogram()` |
| DNL/INL from histogram | `ate_adc_dnl/inl_from_histogram()` |
| 3-parameter sine-wave curve fit | `ate_adc_sine_fit_3param()` |
| SNR/SINAD/SFDR/THD from FFT | `ate_adc_*_from_fft()` |
| Fault collapsing (equivalence) | `ate_fault_collapse()` |
| Serial fault simulation | `ate_fault_serial_sim()` |
| SCOAP testability metrics | `ate_fault_scoap_compute()` |
| IDDQ limit computation | `ate_fault_iddq_limits()` |
| JTAG chain integrity test | `ate_jtag_chain_test()` |
| GDBN outlier detection | `ate_yield_gdbn_score()` |
| Pareto failure analysis | `ate_yield_pareto_analysis()` |
| SBL (Statistical Bin Limits) | `ate_yield_sbl_limits()` |
| Kalman drift compensation | `ate_cal_kalman_drift()` |
| Calibration interval estimation (NCSL RP-1) | `ate_cal_interval_days()` |
| Part Average Testing (PAT) | `ate_pat_limits()`, `ate_dynamic_pat_update()` |
| Test point selection (SCOAP-based) | `ate_test_point_select()` |

## L6: Canonical Problems (Complete ✅)

| Problem | Solution |
|---------|----------|
| Continuity/Shorts Test | `ex_continuity_test.c` + `ate_pmu_continuity_test()` |
| DC Parametric Test (VOH/VOL, IIH/IIL, IDD) | `ex_continuity_test.c` |
| Digital Functional Test (stuck-at detection) | `ex_digital_pattern.c` + walking 1/0 patterns |
| ADC Full Characterization (INL/DNL/ENOB) | `ex_mixed_signal_test.c` |
| RF Receiver Test (EVM, NF, IIP3, PN) | `ex_mixed_signal_test.c` |
| Wafer Yield Analysis & Defect Modeling | `ex_yield_analysis.c` |
| JTAG Boundary Scan Chain Test | `ate_jtag_chain_test()` |
| Fault Coverage vs DPM Trade-off | `ate_fault_min_coverage_for_dpm()` |
| PLL Lock Detection | `ate_pll_is_locked()` |
| Eye Diagram Analysis | `ate_digital_eye_opening()` |

## L7: Applications (Complete ✅)

| Application | Evidence |
|------------|----------|
| Automotive IC Test (AEC-Q100) | `ex_continuity_test.c` — Engine Control MCU (Toyota, Bosch suppliers) |
| Smartphone Consumer IC Test | `ex_digital_pattern.c` — GPIO bank testing for iPhone/consumer MCU |
| 5G NR Transceiver Test | `ex_mixed_signal_test.c` — n78 band (3.5 GHz), Qualcomm/Ericsson context |
| Foundry Yield Ramp (TSMC 5nm) | `ex_yield_analysis.c` — Tesla FSD, Apple A-series, ISO 26262 |
| Automotive GDBN Screening | `ate_yield_gdbn_score()` per AEC-Q100 |
| ISO 14253-1 Decision Rules | Guard band with k=3 for 99.7% consumer risk |
| AEC-Q001 PAT/SBL | `ate_pat_limits()`, `ate_yield_sbl_limits()` |
| 3GPP TS 38.104 EVM Compliance | `ate_rf_evm_percent()` with 64QAM 8% threshold |

## L8: Advanced Topics (Partial+ ✅)

| Topic | Implementation |
|-------|---------------|
| Kalman Filter Drift Compensation | `ate_cal_kalman_drift()` |
| Time-Varying Calibration | State estimation approach |
| Monte Carlo Yield Modeling | Multiple yield model framework (Poisson, Seeds, Murphy, NB) |
| Robust Statistics (MAD/SBL) | `ate_yield_sbl_limits()` |
| Adaptive Test (Dynamic PAT) | `ate_dynamic_pat_update()` |

## L9: Research Frontiers (Partial 📝)

| Topic | Status |
|-------|--------|
| AI-Driven Test Program Optimization | Documented in coverage report |
| 6G Sub-THz ATE Calibration | Documented |
| Quantum Dot Testing | Documented |
| Chiplet/D2D Interconnect Test (UCIe) | Documented |
| Digital Twin for Test | Documented |

## Lean 4 Formalization

`src/ate_formal.lean` contains:
- Inductive type definitions (TestResult, TestBin, PmuMode, FaultType)
- Formal theorem statements for guard band monotonicity, averaging noise reduction, Poisson yield bounds, NB yield limit, escape probability bounds, Kelvin error symmetry (proved), Williams-Brown defect level model, IDDQ false reject bound, walking-ones completeness, JTAG fault detection
