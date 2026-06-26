# Knowledge Graph — mini-smt-assembly

## L1: Definitions (`Complete`)

- SMD Package Types: CHIP, MELF, SOT, SOIC, QFP, QFN, BGA, LGA, PLCC, TSOP, SSOP, CSP, WLP
- SMD Chip Sizes: 01005 through 2512
- IPC Classification: Class 1 (General), Class 2 (Dedicated Service), Class 3 (High Performance)
- Solder Alloy Types: Sn63Pb37, SAC305 (Sn96.5Ag3.0Cu0.5), SN100C, Sn42Bi58, SAC387, Sn10Pb90, SAC405, Innolot
- Solder Paste Types: R (Rosin), RMA, RA, No-Clean, Water-Soluble
- Powder Size: Type 1 through Type 6 (per J-STD-005)
- Reflow Zones: Preheat, Soak, Reflow, Cooling
- Reflow Oven Types: Convection, IR, Vapor Phase, Induction
- SMT Process Stages: Stencil print, SPI, Placement, Pre-AOI, Reflow, Post-AOI, X-ray, ICT, FCT, Conformal Coat
- Defect Categories: Bridging, Tombstoning, Voiding, Insufficient Solder, Excess Solder, Solder Ball, Cold Joint, Open, HIP, Non-wetting, Dewetting, Skew, Lifted Pad, Cracked Joint, Popcorning, Contamination, Damaged Component, Wrong/Missing Component, Reversed Polarity
- IMC Types: Cu6Sn5 (η-phase), Cu3Sn (ε-phase), Ag3Sn, Ni3Sn4, Au-Sn compounds
- Stencil Parameters: Thickness, Aspect Ratio, Area Ratio, Nano-coating, Electro-polishing
- DPMO: Defects Per Million Opportunities
- DPU: Defects Per Unit
- FPY: First Pass Yield
- TAL: Time Above Liquidus

## L2: Core Concepts (`Complete`)

- SMT Process Flow: Linear sequence from stencil print → functional test
- Reflow Zone Ordering: Preheat → Soak → Reflow → Cooling (strict linear order)
- Solder Joint Formation: Wetting → IMC nucleation → IMC growth → solidification
- Thermal Profile Design: Balancing flux activation, TAL, peak temp, cooling rate
- Process Window: Target, LSL, USL, process σ
- IPC Acceptance Criteria: Class-dependent thresholds per defect type
- Stencil Release Physics: Area ratio controls paste transfer
- Paste Rheology: Shear-thinning (pseudoplastic) behavior
- Placement Accuracy: Bivariate normal error distribution
- Defect Origin Mapping: Printing ~65%, Placement ~25%, Reflow ~10% of defects
- Flux Activation: Time-temperature integral governs flux chemistry
- Wetting Angle: Contact angle determines solder spread

## L3: Mathematical Structures (`Complete`)

- Herschel-Bulkley Fluid Model: τ = τ₀ + K·γ̇ⁿ, η = τ₀/γ̇ + K·γ̇ⁿ⁻¹
- Fourier Heat Conduction (Lumped): m·cp·dT/dt = h·A·(T_amb - T)
- Fick's Second Law (Diffusion): ∂C/∂t = D·∂²C/∂x² → X(t) = X₀ + √(Kt)
- Arrhenius Kinetics: K(T) = K₀·exp(-Ea/RT)
- Newton's Law of Cooling: dT/dt ∝ (T_amb - T)
- Darcy's Law (Porous Flow): Q = (kA/η)·(ΔP/L)
- Bivariate Normal Distribution: P(defect) = 1 - [2Φ(spec_x/σ_x)-1]·[2Φ(spec_y/σ_y)-1]
- ROC Analysis: TPR, FPR, PPV, NPV for binary classification
- Coffin-Manson Fatigue: N_f = C·(Δε_p)^(-m)
- Young-Laplace Equation: ΔP = γ(1/R₁ + 1/R₂) (capillary pressure)
- Hooke's Law (Linear Elastic): σ = E·ε

## L4: Fundamental Laws (`Complete`)

- Poisson Yield Model: Y = exp(-DPU) ← from Poisson P(0 defects|DPU)
- DPMO Definition: DPMO = (defects/opp) × 10⁶ (Six Sigma)
- Newton's Cooling Law: Verified via thermal ramp rate function
- Fick's Parabolic Growth Law: Verified via IMC thickness function
- Arrhenius Rate Law: Verified via IMC growth rate function (85 kJ/mol activation)
- Herschel-Bulkley Constitutive Law: Verified via paste viscosity function
- Pareto Principle (80/20): Verified via Pareto analysis function
- Hooke's Law: Formally stated in Lean, numerically verified in C
- Coffin-Manson: Verified via IMC lifetime cycles function
- Conservation of Energy: Verified via reflow energy consumption function

## L5: Algorithms/Methods (`Complete`)

- Normal Quantile (Φ⁻¹): A&S 26.2.23 + Newton-Raphson iteration
- Sigma Level Conversion: Φ⁻¹(1-DPMO/1e6) + 1.5σ shift
- Welford's Online Variance: Single-pass mean/σ for placement accuracy
- TAL Calculation: Piecewise-linear integration above liquidus
- Flux Activation Index: Arrhenius time-temperature integral
- Stencil Area Ratio: Rectangular aperture = (W·L)/(2·t·(W+L))
- Paste Release Efficiency: Logistic sigmoid: η = η_max/(1+exp(-k·(AR-AR_crit)))
- Squeegee Pressure: Modified Darcy + Kozeny-Carman permeability
- Paste Open Time: Arrhenius solvent evaporation model
- Placement Sequence Optimization: Nearest-neighbor TSP heuristic
- Feeder Slot Assignment: Volume-based duplication rule
- Pareto Analysis: Selection sort + cumulative percentage
- AOI ROC Metrics: TP, FP, TN, FN → TPR, FPR, PPV, NPV
- AQL Sampling Plan: Normal approximation (ANSI/ASQ Z1.4)
- Defect Clustering: Negative binomial probability (variance > mean)
- IMC Void Acceleration: AF = 1 + α·void_fraction
- Cost Estimation: IPC-2221 area + joint-count model
- Joint Reliability Factor: k_alloy · ΔCTE · ΔT / baseline

## L6: Canonical Problems (`Complete`)

1. **Reflow Profile Design** (example_reflow_profile.c)
   - PCB thermal mass → τ → SAC305 profile → TAL + FAI → validation
2. **Stencil Aperture Optimization** (example_stencil_design.c)
   - Mixed-technology board → optimal thickness → area ratio check → slump assessment
3. **Defect Pareto + AOI Evaluation** (example_defect_analysis.c)
   - 10k-board run → Pareto → AOI ROC → AQL → escape chain

## L7: Applications (`Partial+` — 5 items, ≥2 required ✓)

- Board Cost Estimation (IPC-2221 model, ENIG/HASL premiums)
- Reflow Energy Consumption (power × time × duty cycle)
- Joint Reliability Factor (IPC-9701, CTE mismatch, SAC305 vs SnPb)
- Automotive IMC Reliability Index (Engelmaier thermal cycling model)
- Multi-Stage Inspection Escape Chain (AOI → ICT → FCT)

## L8: Advanced Topics (`Partial+` — 3 items, ≥1 required ✓)

- Void-Accelerated IMC Growth: AF = 1 + α·void_fraction, α ≈ 3.5
- Cooling Rate Microstructure Optimization: SAC305 optimal 3°C/s ±1°C
- Defect Clustering Negative Binomial: r-parameter governs spatial correlation

## L9: Research Frontiers (`Partial`)

Documented areas for future exploration:
- AI-driven adaptive reflow profile control (reinforcement learning for oven setpoints)
- Real-time inline SMT process optimization (digital twin of SMT line)
- Novel low-temperature solder alloys (Bi-Sn, In-based) for flexible electronics
- 3D AOI with deep learning defect classification (CNN for solder joint images)
- Vacuum reflow for zero-void BGA soldering
