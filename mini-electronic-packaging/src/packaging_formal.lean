/-
  Formalization of Electronic Packaging Concepts in Lean 4
  L4: Fundamental Laws and Theorems
-/

inductive PackageFamily where
  | through_hole | surface_mount | array | chip_scale
  | multichip | three_d | leadframe | wafer_level
  deriving BEq, DecidableEq, Inhabited

inductive PackageType where
  | dip | qfp | bga | qfn | csp | wlp | fowlp
  | sop | plcc | pga | lga | mcm_l | sip | pop | pip
  | three_d_tsv | hbm | cowos | emib
  | to220 | dpak | power_qfn | ipm
  deriving BEq, DecidableEq, Inhabited

def package_type_to_family : PackageType -> PackageFamily
  | .dip | .pga => .through_hole
  | .qfp | .sop | .plcc => .surface_mount
  | .bga | .lga => .array
  | .csp | .wlp => .chip_scale
  | .mcm_l | .sip | .pop | .pip => .multichip
  | .three_d_tsv | .hbm | .cowos | .emib => .three_d
  | .qfn | .to220 | .dpak | .power_qfn | .ipm => .leadframe
  | .fowlp => .wafer_level

structure ThermalProps where
  thermal_conductivity : Float
  specific_heat : Float
  density : Float
  cte : Float
  glass_transition_temp : Float
  melting_point : Float

structure MechanicalProps where
  youngs_modulus : Float
  poisson_ratio : Float
  yield_strength : Float
  ultimate_strength : Float

structure PackagingMaterial where
  name : String
  thermal : ThermalProps
  mechanical : MechanicalProps
  cost_per_kg : Float
  rohs_compliant : Bool

structure ThermalNetwork (n : Nat) where
  conductances : Fin n -> Fin n -> Float
  symmetry : forall i j, conductances i j = conductances j i
  no_self_loop : forall i, conductances i i = 0.0

theorem thermal_network_symmetry (net : ThermalNetwork n) (i j : Fin n) : net.conductances i j = net.conductances j i := net.symmetry i j

theorem thermal_network_zero_diagonal (net : ThermalNetwork n) (i : Fin n) : net.conductances i i = 0.0 := net.no_self_loop i

structure BimaterialStrip where
  E1 E2 t1 t2 alpha1 alpha2 delta_T : Float

def bimaterial_curvature_sign (b : BimaterialStrip) : Float := (b.alpha2 - b.alpha1) * b.delta_T

theorem curvature_zero_same_cte (b : BimaterialStrip) (h : b.alpha1 = b.alpha2) : bimaterial_curvature_sign b = 0.0 := by
  unfold bimaterial_curvature_sign
  rw [h]
  simp

structure WeibullDist where
  shape scale location : Float
  shape_pos : shape > 0.0
  scale_pos : scale > 0.0

def weibull_cdf (w : WeibullDist) (x : Float) : Float :=
  if x <= w.location then 0.0 else 1.0 - Float.exp (-(((x - w.location) / w.scale) ^ w.shape))

def weibull_n50 (w : WeibullDist) : Float := w.location + w.scale * ((-Float.log 0.5) ^ (1.0 / w.shape))

theorem weibull_zero_below_location (w : WeibullDist) (x : Float) (hx : x <= w.location) : weibull_cdf w x = 0.0 := by
  unfold weibull_cdf
  simp [hx]

def material_fom (k cte E : Float) : Float :=
  if cte = 0.0 || E = 0.0 then 0.0 else k / (cte * E)

theorem fom_positive_for_valid (k cte E : Float) (hk : k > 0.0) (hcte : cte > 0.0) (hE : E > 0.0) : material_fom k cte E > 0.0 := by
  unfold material_fom
  have hden : cte * E > 0.0 := mul_pos hcte hE
  simp [hcte, hE, hk, hden]

def bga_junction_temp (p_diss theta_ja t_ambient : Float) : Float := t_ambient + p_diss * theta_ja

example : bga_junction_temp 5.0 20.0 25.0 = 125.0 := by
  unfold bga_junction_temp
  ring

inductive ProcessStep where
  | wire_bond | die_attach | molding | ball_attach | singulation | test
  deriving BEq, DecidableEq

def ProcessStep.duration : ProcessStep -> Float
  | .wire_bond => 2.5
  | .die_attach => 1.5
  | .molding => 60.0
  | .ball_attach => 3.0
  | .singulation => 1.0
  | .test => 5.0

theorem all_durations_positive (s : ProcessStep) : ProcessStep.duration s > 0.0 := by
  cases s; norm_num; norm_num; norm_num; norm_num; norm_num; norm_num

structure ReflowProfile where
  peak_temp time_above_liquidus cooling_rate : Float

def isValidReflow (p : ReflowProfile) (liquidus : Float) : Bool :=
  p.peak_temp >= liquidus && p.time_above_liquidus >= 30.0 && p.time_above_liquidus <= 150.0 && (-p.cooling_rate) >= 2.0 && (-p.cooling_rate) <= 6.0

example : isValidReflow { peak_temp := 245.0, time_above_liquidus := 60.0, cooling_rate := -3.0 } 217.0 := by
  unfold isValidReflow; simp

def isAutomotiveGrade (tg : Float) (temp_cycles : Nat) (msl : Float) : Bool := tg >= 180.0 && temp_cycles >= 1000 && msl <= 3.0

example : isAutomotiveGrade 200.0 1500 3.0 = true := rfl
example : isAutomotiveGrade 150.0 1000 3.0 = false := rfl
