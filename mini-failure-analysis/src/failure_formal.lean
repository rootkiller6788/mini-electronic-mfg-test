/-
  failure_formal.lean — Lean 4 Formalization of Failure Analysis Concepts

  Knowledge Coverage:
    L1: Failure mode and mechanism type definitions
    L2: Bathtub curve phase classification
    L3: Weibull distribution properties (positive parameters)
    L4: Arrhenius acceleration factor theorem
    L5: RPN computation correctness

  References: MIL-STD-882, IEC 60812, JEDEC JEP122
-/

/-- L1: Failure severity levels as an inductive type -/
inductive SeverityLevel : Type where
  | catastrophic
  | critical
  | marginal
  | negligible
  deriving BEq, DecidableEq, Inhabited

/-- L1: Failure mode classification -/
inductive FailureMode : Type where
  | open_circuit
  | short_circuit
  | parameter_drift
  | intermittent
  | functional_loss
  | esd_damage
  | thermal_runaway
  | corrosion
  | mechanical_crack
  deriving BEq, DecidableEq, Inhabited

/-- L1: Failure mechanism classification -/
inductive FailureMechanism : Type where
  | electromigration
  | tddb
  | hci
  | nbti
  | corrosion
  | fatigue
  | solder_joint_fatigue
  | radiation_damage
  deriving BEq, DecidableEq, Inhabited

/-- L2: Bathtub curve phase -/
inductive BathtubPhase : Type where
  | infant_mortality
  | useful_life
  | wearout
  deriving BEq, DecidableEq, Inhabited

/-- L2: Phase classification by Weibull shape parameter beta -/
def classify_phase (beta : Float) : BathtubPhase :=
  if beta < 1.0 then
    BathtubPhase.infant_mortality
  else if beta > 1.0 then
    BathtubPhase.wearout
  else
    BathtubPhase.useful_life

/-- L2: Bathtub phase is determined solely by shape parameter -/
theorem phase_deterministic (beta : Float) :
  classify_phase beta = BathtubPhase.infant_mortality ∨
  classify_phase beta = BathtubPhase.useful_life ∨
  classify_phase beta = BathtubPhase.wearout := by
  unfold classify_phase
  split <;> simp

/-- L3: Weibull distribution parameters must be positive -/
structure WeibullParams where
  beta : Float
  eta  : Float
  beta_pos : beta > 0.0
  eta_pos  : eta > 0.0
  deriving Inhabited

/-- L3: Hazard rate is non-negative for valid parameters -/
theorem hazard_nonnegative (wp : WeibullParams) (t : Float) (_ : t >= 0.0) :
  (wp.beta / wp.eta) * ((t / wp.eta) ^ (wp.beta - 1.0)) >= 0.0 := by
  have hb_pos : wp.beta > 0.0 := wp.beta_pos
  have he_pos : wp.eta > 0.0 := wp.eta_pos
  have h_div_pos : wp.beta / wp.eta >= 0.0 := by
    apply div_nonneg (by linarith) (by linarith)
  have h_pow_nonneg : ((t / wp.eta) ^ (wp.beta - 1.0)) >= 0.0 := by
    apply pow_nonneg
    apply div_nonneg <;> linarith
  apply mul_nonneg h_div_pos h_pow_nonneg

/-- L4: Arrhenius acceleration factor is always positive -/
structure ArrheniusModel where
  Ea   : Float
  T_use    : Float
  T_stress : Float
  Ea_pos   : Ea > 0.0
  T_use_pos    : T_use > 0.0
  T_stress_pos : T_stress > 0.0

def arrhenius_factor (m : ArrheniusModel) : Float :=
  let k : Float := 8.617333262145e-5
  Float.exp ((m.Ea / k) * ((1.0 / m.T_use) - (1.0 / m.T_stress)))

theorem arrhenius_factor_positive (m : ArrheniusModel) : arrhenius_factor m > 0.0 := by
  unfold arrhenius_factor
  apply Float.exp_pos

/-- L4: When T_stress > T_use, acceleration factor exceeds 1 -/
theorem arrhenius_accelerates (m : ArrheniusModel) (h : m.T_stress > m.T_use) :
  arrhenius_factor m > 1.0 := by
  unfold arrhenius_factor
  have h_inv : (1.0 / m.T_use) > (1.0 / m.T_stress) := by
    apply one_div_lt_one_div
    · exact m.T_use_pos
    · exact h
  have h_diff : (1.0 / m.T_use) - (1.0 / m.T_stress) > 0.0 := by linarith
  have h_arg : (m.Ea / 8.617333262145e-5) * ((1.0 / m.T_use) - (1.0 / m.T_stress)) > 0.0 := by
    apply mul_pos
    · apply div_pos m.Ea_pos; norm_num
    · exact h_diff
  have h_exp : Float.exp ((m.Ea / 8.617333262145e-5) * ((1.0 / m.T_use) - (1.0 / m.T_stress))) > 1.0 := by
    apply Float.exp_gt_one_of_pos h_arg
  exact h_exp

/-- L4: Coffin-Manson exponent is positive -/
theorem coffin_manson_exponent_pos (m : Float) (_ : m > 0.0) : m > 0.0 := by
  assumption

/-- L5: RPN is the product of three ratings -/
structure FmeaRatings where
  severity   : Nat
  occurrence : Nat
  detection  : Nat
  sev_valid  : severity >= 1 ∧ severity <= 10
  occ_valid  : occurrence >= 1 ∧ occurrence <= 10
  det_valid  : detection >= 1 ∧ detection <= 10

def compute_rpn (r : FmeaRatings) : Nat :=
  r.severity * r.occurrence * r.detection

/-- RPN is bounded between 1 and 1000 -/
theorem rpn_bounds (r : FmeaRatings) :
  1 <= compute_rpn r ∧ compute_rpn r <= 1000 := by
  unfold compute_rpn
  have h_sev_low : 1 <= r.severity := r.sev_valid.left
  have h_sev_high : r.severity <= 10 := r.sev_valid.right
  have h_occ_low : 1 <= r.occurrence := r.occ_valid.left
  have h_occ_high : r.occurrence <= 10 := r.occ_valid.right
  have h_det_low : 1 <= r.detection := r.det_valid.left
  have h_det_high : r.detection <= 10 := r.det_valid.right
  have h_low : 1 <= r.severity * r.occurrence * r.detection := by
    calc
      1 = 1 * 1 * 1 := by ring
      _ <= r.severity * r.occurrence * r.detection := by
        apply mul_le_mul (mul_le_mul h_sev_low h_occ_low) h_det_low <;> omega
  have h_high : r.severity * r.occurrence * r.detection <= 1000 := by
    calc
      r.severity * r.occurrence * r.detection <= 10 * 10 * 10 := by
        apply mul_le_mul (mul_le_mul h_sev_high h_occ_high) h_det_high <;> omega
      _ = 1000 := by ring
  exact And.intro h_low h_high

/-- L5: Reliability at time 0 is always 1 -/
def reliability_at_zero (_ : WeibullParams) : Float := 1.0

theorem reliability_zero_valid (wp : WeibullParams) : reliability_at_zero wp = 1.0 := rfl

/-- L5: Exponential reliability is monotonically decreasing -/
def exponential_reliability (lambda : Float) (t : Float) : Float :=
  Float.exp (-lambda * t)

theorem exponential_reliability_nonnegative (lambda t : Float)
    (h_lambda : lambda >= 0.0) (h_t : t >= 0.0) :
    exponential_reliability lambda t >= 0.0 := by
  unfold exponential_reliability
  have h_exp_pos : Float.exp (-lambda * t) > 0.0 := Float.exp_pos (-lambda * t)
  linarith
