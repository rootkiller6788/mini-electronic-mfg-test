# Knowledge Graph — mini-pcb-design-fab

## L1: Definitions ✓ Complete

| # | Term | C Definition | Header |
|---|------|-------------|--------|
| 1 | Point2D / LineSegment | `typedef struct { int32_t x, y; }` | pcb_geometry.h |
| 2 | Pad | `typedef struct { ... PadShape; int32_t drill; }` | pcb_geometry.h |
| 3 | Via | `typedef struct { ... ViaType; int32_t drill; }` | pcb_geometry.h |
| 4 | TraceSegment | `typedef struct { Point2D start, end; int32_t width; }` | pcb_geometry.h |
| 5 | BoardOutline / BoundingBox | Polygon and AABB types | pcb_geometry.h |
| 6 | Teardrop | Stress-relief geometry | pcb_geometry.h |
| 7 | StackupLayer | `typedef struct { LayerType; double thickness; double dk; }` | pcb_stackup.h |
| 8 | PCBStackup | Multi-layer cross-section | pcb_stackup.h |
| 9 | DielectricMaterial | εr, tanδ, Tg, CTE properties | pcb_stackup.h |
| 10 | CopperFoil | Weight, thickness, roughness | pcb_stackup.h |
| 11 | ImpedanceTarget / ImpedanceResult | Z0 specification | pcb_impedance.h |
| 12 | MicrostripGeometry / StriplineGeometry | TL cross-section | pcb_impedance.h |
| 13 | DiffPairMicrostripGeometry | Differential pair geometry | pcb_impedance.h |
| 14 | DRCRule / DRCViolation | Design rule and violation | pcb_drc.h |
| 15 | GerberAperture / GerberCommand | Fabrication data format | pcb_gerber.h |
| 16 | SIRiseTime / CrosstalkParams | Signal integrity params | pcb_signal_integrity.h |
| 17 | EyeDiagram | Eye opening measurement | pcb_signal_integrity.h |
| 18 | ThermalResistance / HeatSource | Thermal model | pcb_thermal.h |
| 19 | MfgTolerances | Process capability spec | pcb_manufacturing.h |
| 20 | SurfaceFinish / PCBQuoteParams | Fabrication spec & cost | pcb_manufacturing.h |

## L2: Core Concepts ✓ Complete

| # | Concept | Implementation |
|---|---------|---------------|
| 1 | Layer stackup design | stackup_create_2layer/4layer/6layer/RF/Flex |
| 2 | Impedance control | Microstrip/Stripline Z0 calculation |
| 3 | Differential pair routing | diffpair_microstrip_z0 / diffpair_stripline_z0 |
| 4 | Clearance vs creepage | ipc2221_clearance / creepage_distance |
| 5 | Annular ring | annular_ring() + DRC check |
| 6 | Via aspect ratio | via_aspect_ratio() + DRC check |
| 7 | Gerber format | Apertures, flashes, draws, regions |
| 8 | Solder mask / silkscreen | Gerber generation for mask/silk layers |
| 9 | Thermal relief pads | gerber_thermal_relief() |
| 10 | Crosstalk (NEXT/FEXT) | crosstalk_calculate() |
| 11 | Reflection & termination | reflection_lattice_diagram / series/thevenin |
| 12 | Heat spreading | plane_spreading_resistance / heat_spreading_area |

## L3: Mathematical Structures ✓ Complete

| # | Structure | Implementation |
|---|-----------|---------------|
| 1 | Euclidean geometry (2D) | point_distance, point_to_segment, segments_intersect |
| 2 | Polygon area (Shoelace) | polygon_area() |
| 3 | Point-in-polygon (ray-cast) | point_in_polygon() |
| 4 | Convex hull (Graham scan) | convex_hull() |
| 5 | Effective dielectric constant | microstrip_effective_dk / stackup_effective_dk |
| 6 | Propagation constant (γ = α + jβ) | propagation_constant_trace() |
| 7 | Fourier heat equation | board_temperature_estimate (lumped model) |
| 8 | Thermal resistance network | ThermalResistance struct + series/parallel |
| 9 | Skin effect | skin_depth_um / trace_ac_resistance |
| 10 | Telegrapher's equations | αc + αd calculation |

## L4: Fundamental Laws ✓ Complete

| # | Law/Theorem | Implementation |
|---|-------------|---------------|
| 1 | IPC-2221 trace width formula | ipc2221_trace_width_external/internal |
| 2 | IPC-2141 microstrip Z0 | microstrip_z0_ipc2141() |
| 3 | IPC-2141 stripline Z0 | stripline_z0_ipc2141() |
| 4 | IPC-2152 trace current | ipc2152_trace_current / ipc2152_trace_width_for_current |
| 5 | IPC-2221 electrical clearance | ipc2221_clearance() |
| 6 | IEC 60664 creepage | creepage_distance() |
| 7 | IPC-2141 differential Z0 | diffpair_microstrip_z0 / diffpair_stripline_z0 |
| 8 | Crosstalk saturation length | crosstalk_saturation_length |
| 9 | Hammerstad-Jensen microstrip model | microstrip_z0_hammerstad() |
| 10 | Reflection coefficient (Γ) | reflection_coefficient / return_loss_db / vswr_from_gamma |

## L5: Algorithms/Methods ✓ Complete

| # | Algorithm | Implementation |
|---|-----------|---------------|
| 1 | Graham scan convex hull | convex_hull() O(n log n) |
| 2 | Ray-casting point-in-polygon | point_in_polygon() O(n) |
| 3 | Secant method impedance solver | microstrip_solve_width / diffpair_solve_spacing |
| 4 | DRC clearance checking | drc_check_trace_width/spacing/pad_spacing |
| 5 | DRC annular ring check | drc_check_annular_ring() |
| 6 | DRC drill-to-copper | drc_check_drill_to_copper() |
| 7 | DRC netlist integrity | drc_check_netlist_integrity() |
| 8 | Gerber generation pipeline | gerber_generate_signal_layer/plane_layer |
| 9 | Excellon drill generation | drill_write() |
| 10 | Reflection lattice diagram | reflection_lattice_diagram() |
| 11 | Eye diagram estimation | eye_diagram_estimate() |
| 12 | BER from eye height (Q-factor) | ber_from_eye_height / ber_from_q_factor |
| 13 | Via array thermal resistance | via_array_thermal_resistance |
| 14 | Effective θja from copper area | effective_theta_ja |
| 15 | Process capability Cpk | process_capability_cpk() |
| 16 | DFM analysis | dfm_analyze / dfm_check_acid_traps / copper_balance |

## L6: Canonical Problems ✓ Complete

| # | Problem | Example/Solution |
|---|---------|-----------------|
| 1 | 2-layer stackup design | stackup_create_2layer + ex1 |
| 2 | 4-layer controlled-impedance stackup | stackup_create_4layer_standard + ex1 |
| 3 | 6-layer dense mixed-signal | stackup_create_6layer |
| 4 | 4-layer RF (Rogers) stackup | stackup_create_4layer_rf |
| 5 | Flex PCB stackup | stackup_create_flex_4layer |
| 6 | 50Ω microstrip width design | ex2 — solve and verify |
| 7 | Differential pair 100Ω design | ex2 — spacing sweep |
| 8 | PCB cost estimation | ex3 — prototype vs production |
| 9 | Junction temperature estimation | junction_temperature / max_power_dissipation |
| 10 | Thermal via array design | via_array_thermal_resistance |
| 11 | Stackup validation | stackup_validate + ex1 |
| 12 | DRC pass/fail report | drc_report_print + test |
| 13 | Gerber file generation | gerber_write / gerber_generate_signal_layer |

## L7: Applications ✓ Complete

| # | Application | Implementation |
|---|-------------|---------------|
| 1 | Prototype vs production cost comparison | ex3_manufacturing_cost.c |
| 2 | High-speed digital PCB (FR-4, 4-layer) | Standard 4-layer with impedance control |
| 3 | RF/microwave PCB (Rogers 4350B) | 4-layer RF stackup, Hammerstad-Jensen model |
| 4 | Flex PCB for wearables | stackup_create_flex_4layer |
| 5 | HDI with laser microvias | fab_recipe_hdi, cost estimation |
| 6 | Production yield estimation (Cpk) | process_capability_cpk + ex3 |
| 7 | Surface finish selection guide | surface_finish_spec database |

## L8: Advanced Topics ✓ Partial

| # | Topic | Implementation |
|---|-------|---------------|
| 1 | Hammerstad-Jensen dispersion model | microstrip_z0_hammerstad() |
| 2 | Frequency-dependent skin effect loss | propagation_constant_trace / skin_depth_um |
| 3 | Coupled transmission line crosstalk | crosstalk_calculate (NEXT/FEXT) |
| 4 | Eye diagram estimation from channel | eye_diagram_estimate |
| 5 | Multi-reflection lattice diagram | reflection_lattice_diagram |

## L9: Research Frontiers — Partial (Documented)

| # | Topic | Status |
|---|-------|--------|
| 1 | Additive PCB manufacturing | Documented in gap-report |
| 2 | Embedded passives | Documented, not implemented |
| 3 | Stretchable/flex hybrid PCB | Documented, flex stackup exists |
| 4 | AI-driven PCB routing | Documented only |
| 5 | 3D heterogeneous integration | Documented in course-tree |
