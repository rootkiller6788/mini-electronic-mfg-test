# Knowledge Graph: mini-failure-analysis

## L1: Definitions (Complete)
- Failure modes: Open, Short, Parameter Drift, Intermittent, Functional Loss, ESD, Latch-up, Thermal Runaway, Corrosion, Migration, Mechanical Crack, Delamination, Whisker
- Failure mechanisms: Electromigration, TDDB, HCI, NBTI, Stress Migration, Corrosion, Fatigue, Creep, Bond Wire Liftoff, Solder Joint Fatigue, Dielectric Wearout, Radiation, SEU, Conductive Filament, Whisker Growth, Fretting
- Severity classification: Catastrophic, Critical, Marginal, Negligible (MIL-STD-882)
- Detection methods: Always, Likely, Moderate, Unlikely, Impossible
- Occurrence probability ratings: Remote through Very High
- FA techniques: Visual, X-ray, SEM, EDX, FIB, TEM, SAM, XPS, AES, Curve Trace, OBIRCH, Liquid Crystal, Emission Microscopy, Lock-in Thermography, Cross-section, Decapsulation, PIND, Leak Test
- Bathtub curve phases: Infant mortality, Useful life, Wearout
- Reliability metrics: MTTF, MTBF, MTTR, FIT, Availability, Hazard Rate
- FMEA ratings: Severity (1-10), Occurrence (1-10), Detection (1-10), RPN
- Weibull parameters: beta (shape), eta (scale), gamma (location)

## L2: Core Concepts (Complete)
- Bathtub curve model (three-region failure rate)
- Failure mode vs. failure mechanism distinction
- Accelerated life testing principles
- FMEA methodology (DFMEA, PFMEA, SFMEA)
- FMECA criticality analysis
- Fault tree analysis (gates: AND, OR, K-of-N, XOR)
- Event tree analysis (consequence analysis)
- Root cause analysis (5-Why, fishbone/Ishikawa)
- Competing risk model
- Degradation path modeling

## L3: Mathematical Structures (Complete)
- Weibull distribution (2P and 3P)
- Exponential distribution
- Log-Normal distribution
- Normal/Gaussian distribution
- Gamma function and special functions (digamma, trigamma)
- Toeplitz-like structure in reliability data
- Vector/matrix operations for reliability statistics
- Rank estimation structures

## L4: Fundamental Laws (Complete)
- Arrhenius equation: AF = exp[(Ea/k)(1/Tu - 1/Ts)]
- Eyring model: multi-stress acceleration
- Black's equation: MTTF = A/J^n * exp(Ea/kT)
- TDDB models: E-model, sqrt-E model, 1/E model
- HCI Hu model: MTTF proportional to (Isub/W)^(-m)
- NBTI power-law: delta_Vth = A * t^n * Vg^m
- Coffin-Manson fatigue: Nf = C * (delta_eps)^(-m)
- Miner's rule: D = sum(ni/Nfi)
- Peck's corrosion model
- Weibull CDF: F(t) = 1 - exp(-(t/eta)^beta)
- Wiener-Hopf type in reliability context

## L5: Algorithms/Methods (Complete)
- Weibull MLE via Newton-Raphson
- Weibull rank regression (RRX)
- 3-parameter Weibull MLE (grid search)
- Exponential MLE
- Log-normal MLE
- Kaplan-Meier product-limit estimator
- Nelson-Aalen cumulative hazard estimator
- Log-rank test for two-sample comparison
- FMEA RPN computation and ranking
- FMECA criticality analysis
- Fault tree evaluation (AND/OR/K-of-N/XOR gates)
- Minimal cut set identification
- Birnbaum/ Criticality/ Fussell-Vesely importance measures
- Event tree consequence evaluation
- 5-Why analysis chain generation
- Bayesian diagnostic classification
- Miner's damage accumulation
- Degradation path analysis (Wiener process)
- Bathtub curve phase segmentation

## L6: Canonical Problems (Complete)
- Weibull 2-parameter fit to censored lifetime data
- FMEA of DC-DC power supply (example)
- FTA of Li-ion battery failure (example)
- Weibull parameter estimation from field return data
- Accelerated life test MTTF projection
- Competing failure mechanism risk calculation
- Solder joint fatigue life prediction
- Gate oxide TDDB lifetime prediction

## L7: Applications (Partial - 3 applications)
- Automotive ECU failure analysis (ISO 26262 context)
- Aerospace component reliability (Arrhenius-Weibull ALT)
- Semiconductor failure mechanisms (EM, TDDB, HCI, NBTI)
- Field return/warranty analysis
- Demonstration test design
- Step-stress test analysis

## L8: Advanced Topics (Partial - 2 topics)
- Bayesian failure diagnostics (Naive Bayes classifier)
- Competing risk models
- Degradation path stochastic modeling (Wiener process)
- Time-varying failure rate modeling

## L9: Research Frontiers (Partial - documented)
- AI-driven failure prediction
- Digital twin for reliability
- Physics-informed machine learning for PoF
- 6G/THz device reliability challenges
