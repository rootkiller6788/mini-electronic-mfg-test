# Course Tree — mini-reliability-test

## Prerequisite Dependency Tree

```
Probability & Statistics
├── Random Variables (L3)
│   ├── Weibull Distribution
│   ├── Exponential Distribution
│   ├── Lognormal Distribution
│   └── Gamma Distribution
├── Maximum Likelihood Estimation (L5)
│   ├── Complete Data MLE
│   ├── Censored Data MLE
│   └── Fisher Information
└── Bayesian Statistics (L8)
    ├── Conjugate Priors
    └── MCMC Sampling

Reliability Engineering
├── Core Definitions (L1)
│   ├── R(t), F(t), λ(t)
│   ├── MTTF, MTBF, MTTR
│   ├── FIT, Availability
│   └── Bathtub Curve
├── System Reliability (L2, L5)
│   ├── Series Systems
│   ├── Parallel Systems
│   ├── k-out-of-n Systems
│   └── Standby Systems
├── Life Data Analysis (L5)
│   ├── Kaplan-Meier Estimator
│   ├── Nelson-Aalen Estimator
│   ├── Life Tables
│   └── Cox PH Model
├── Accelerated Life Testing (L4, L7)
│   ├── Arrhenius Model
│   ├── Eyring Model
│   ├── Coffin-Manson Model
│   ├── Peck Humidity Model
│   └── Black's Electromigration
├── HALT/HASS (L6)
│   ├── Step Stress Analysis
│   ├── Operational/Destruct Margins
│   └── Screening Profile Design
└── Burn-in Optimization (L6)
    └── Cost-Minimizing Duration

Semiconductor Physics (L4, L7)
├── Temperature Acceleration (Arrhenius)
├── Electromigration (Black)
├── TDDB (E-model)
├── NBTI (Reaction-Diffusion)
└── Hot Carrier Injection (Lucky Electron)

Advanced Topics (L8)
├── Bayesian Reliability
│   ├── Gamma-Poisson Conjugate Model
│   ├── MCMC for Weibull
│   └── Hierarchical Shrinkage
└── Research Frontiers (L9)
    ├── AI-driven Reliability Prediction
    ├── Digital Twin for PHM
    └── Quantum Reliability

Standards Knowledge (L7)
├── MIL-HDBK-217F (Parts Stress)
├── MIL-HDBK-338B (System Reliability)
├── AEC-Q100 (Automotive IC Qualification)
├── JEDEC JESD22 (Stress Test Methods)
├── JEDEC JESD91A (Acceleration Models)
└── ISO 26262 (Functional Safety)
```

## Learning Path

### Path 1: Reliability Engineer (Beginner → Practitioner)
1. L1: Core definitions (R(t), MTTF, FIT, bathtub curve)
2. L3: Weibull distribution fundamentals (PDF, CDF, hazard)
3. L2: Series/parallel reliability, redundancy concepts
4. L4: Exponential law, Arrhenius model
5. L5: Weibull MLE, Kaplan-Meier, RBD analysis
6. L6: ALT data analysis example, burn-in optimization
7. L7: AEC-Q100/MIL-HDBK-217 context

### Path 2: Reliability Statistician (Statistical Depth First)
1. L3: All distribution structures (Weibull, lognormal, gamma, mixed)
2. L5: All estimation algorithms (MLE, rank regression, KM, Cox PH)
3. L4: Likelihood ratio test, confidence bounds
4. L8: Bayesian methods (conjugate, MCMC, hierarchical)

### Path 3: Test Engineer (Practical ALT/HALT Focus)
1. L2: ALT concept, HALT/HASS concepts
2. L4: All acceleration models (Arrhenius, Eyring, CM, Peck, Black)
3. L5: ALT test planning (sample size, duration)
4. L6: HALT knee detection, HASS profile derivation
5. L7: Standards context (AEC-Q100, JEDEC JESD22)
