# Knowledge Graph — mini-boundary-scan-jtag

## L1: Definitions (Complete ✅)
- TAP pins: TDI, TDO, TMS, TCK, TRST (IEEE 1149.1 §3.2)
- TAP controller 16 states (Figure 6-1)
- Instruction Register (IR), BYPASS, Boundary-Scan Register (BSR), IDCODE
- Boundary-Scan Cell types: BC_1, BC_2, BC_4, BC_6, BC_7, BC_8, BC_0
- JTAG instructions: EXTEST, SAMPLE/PRELOAD, BYPASS, IDCODE, INTEST, RUNBIST, CLAMP, HIGHZ, USERCODE
- Pin directions: Input, Output2, Output3, Bidir, Internal
- IDCODE format: Version[31:28], Part[27:12], Mfr[11:1], LSB=1
- JTAG chain topology: TDI -> device[0] -> ... -> device[N-1] -> TDO
- Test patterns: Walking-1, Walking-0, Counting, Checkerboard, Pseudorandom
- Fault types: Stuck-at-0, Stuck-at-1, Open, Short/Bridge, Intermittent

## L2: Core Concepts (Complete ✅)
- TAP state machine transitions (32 transitions for 16 states with TMS=0/1)
- Capture-DR/Shift-DR/Update-DR pipeline
- Capture-IR/Shift-IR/Update-IR pipeline
- IR encoding/decoding and DR selection
- Multi-device chain: serial concatenation of registers
- BYPASS optimization: 1-bit per device vs full BSR
- Chain integrity verification via IDCODE reading
- Board-level interconnect test: EXTEST + SAMPLE
- IEEE 1149.1 mandatory vs optional instructions
- Shift-DR/Shift-IR self-loop property

## L3: Mathematical Structures (Complete ✅)
- 16-state Moore machine (deterministic finite automaton)
- Floyd-Warshall all-pairs shortest path on TAP state graph
- Boolean matrix algebra for test vectors
- Syndrome decoding for fault diagnosis
- Shift register algebra (serial-to-parallel conversion)
- LFSR pseudorandom sequence generation (x^16+x^14+x^13+x^11+1)
- Fault dictionary: mapping faults to detection vectors

## L4: Fundamental Laws (Complete ✅)
- IEEE 1149.1-2013 §6.1.1: 5 TMS=1 guarantees TLR
- IEEE 1149.1 §8.1.1: IR captures "01" in LSBs
- IEEE 1149.1 §9.4: IDCODE LSB = 1 invariant
- IEEE 1149.1 §7.1: BYPASS register = 1 bit
- Fault coverage: C = 1 - 2^(-V) (Bushnell & Agrawal)
- 4 stable states: TLR, RTI, Pause-DR, Pause-IR
- DR/IR path disjointness (mutual exclusion)
- TAP determinism: unique next-state per (state, TMS)

## L5: Algorithms (Complete ✅)
- TAP state machine simulation (jtag_device_clock)
- TMS sequence generation via Floyd-Warshall (jtag_tap_tms_sequence)
- Walking-1 pattern generation (O(N) vectors, O(N^2) fault detection)
- Walking-0 pattern generation (O(N) vectors, complementary)
- Binary counting pattern (O(log N) vectors)
- Checkerboard pattern (2 vectors)
- LFSR pseudorandom pattern (constant vector count)
- Chain BYPASS optimization: greedy BSR-size sorting
- Fault dictionary construction
- Fault diagnosis by expected/actual comparison
- IDCODE encode/decode
- JTAG timing analysis (T_min, F_max, chain latency)
- IEEE 1149.6 AC edge-detect configuration
- IEEE 1149.7 cJTAG class configuration (T0-T5)
- IEEE 1687 IJTAG SIB network path opening
- Adaptive pattern recommendation (net count heuristic)

## L6: Canonical Problems (Complete ✅)
- Board-level interconnect test: open/short/bridge detection
- JTAG chain integrity verification (IDCODE scan)
- Multi-device chain management with BYPASS
- EXTEST/SAMPLE/PRELOAD test sequence
- In-system programming (ISP) via JTAG
- Chain topology optimization for minimum scan time
- AC-coupled board test (IEEE 1149.6)

## L7: Applications (Complete ✅)
- Automotive ECU test: AEC-Q100 Grade 2 (ex_interconnect_test.c)
- Smartphone SoC chain: Qualcomm Snapdragon 888 (ex_chain_test.c)
- MCU firmware ISP: STM32F407 programming (ex_in_system_programming.c)
- ISO 26262 ASIL-B functional safety JTAG constraints
- OpenOCD-compatible debug port access

## L8: Advanced Topics (Partial+ ✅)
- IEEE 1149.6: AC-coupled boundary scan (jtag_1149_6_configure_ac_test)
- IEEE 1149.7: Compact JTAG cJTAG 2-wire mode (jtag_1149_7_configure_cjtag)
- IEEE 1687: IJTAG SIB network (jtag_1687_init_network, open_path, read/write)
- JTAG security: chain locking, authentication
- Multi-drop star topology (cJTAG T1-T5)

## L9: Research Frontiers (Partial 📝)
- 3D IC test access (TSV-based JTAG)
- JTAG side-channel security vulnerabilities (documented)
- AI-driven pattern generation (documented)
- High-speed JTAG (>100MHz) for wafer-level test
- IEEE P1687.1 (IJTAG extensions, documented)
