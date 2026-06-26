# Mini Electronic Manufacturing & Test（迷你电子制造与测试）

**从零开始、零依赖的 C 语言实现**，涵盖电子制造与半导体测试方法论。每个模块对标行业标准和顶尖大学课程，将教科书公式和 IPC/JEDEC 规范转化为可运行的 C 代码，实现理论与实践的桥接。

## 子模块总览

| 子模块 | 主题 | 参考课程/标准 |
|--------|------|--------------|
| [mini-ate-test](mini-ate-test/) | ATE 校准、数字/混合信号测试、多站点测试、故障检测、分 Bin、保护带 | MIT 6.002, Burns & Roberts, Bushnell & Agrawal |
| [mini-boundary-scan-jtag](mini-boundary-scan-jtag/) | 边界扫描（IEEE 1149.1）、JTAG TAP 控制器、BSR 单元、链拓扑、互连测试 | MIT 6.004, IEEE 1149.1, Parker《边界扫描手册》 |
| [mini-electronic-packaging](mini-electronic-packaging/) | 封装类型（DIP、QFP、BGA、WLP）、引线键合、倒装焊、电气寄生、机械可靠性 | MIT 6.777J, 斯坦福 MSE352, Tummala《微系统封装基础》 |
| [mini-failure-analysis](mini-failure-analysis/) | 失效模式、FMEA（AIAG）、失效物理、根因诊断、失效统计 | MIT 3.155J, JEDEC JEP122, IPC-SM-785 |
| [mini-pcb-design-fab](mini-pcb-design-fab/) | DRC 设计规则检查、Gerber 生成、阻抗控制、叠层设计、可制造性分析 | IPC CID/CID+, MIT 6.002, Coombs《印制电路手册》 |
| [mini-quality-control](mini-quality-control/) | 量具 R&R（MSA）、SPC 控制图、过程能力（Cp/Cpk/Ppk）、抽样方案 | MIT 2.830J, AIAG MSA/SPC, Montgomery《统计质量控制》 |
| [mini-reliability-test](mini-reliability-test/) | 加速寿命试验（ALT）、Weibull 分布、寿命数据分析、可靠性框图、浴盆曲线 | AEC-Q100, JEDEC JESD47/JESD91A, Nelson《加速试验》 |
| [mini-smt-assembly](mini-smt-assembly/) | 焊膏流变学、贴片优化、回流焊温度曲线、SMD 元件模型 | IPC-A-610, IPC J-STD-001, Prasad《SMT 原理与实践》 |

## 设计理念

- **零外部依赖** — 纯 C（C99/C11），仅使用 `libc` 和 `libm`
- **模块自包含** — 每个目录自带 `Makefile`、`include/`、`src/`、`examples/`、`demos/`、`tests/`
- **标准到代码的映射** — 每个模块引用 IPC、JEDEC、AIAG、IEEE 标准，直接实现对应公式
- **实用演示程序** — 校准例程、JTAG 链遍历器、热曲线模拟器、SPC 控制图生成器等

## 构建方式

每个模块相互独立。进入模块目录后运行：

```bash
cd mini-ate-test
make all    # 构建全部
make test   # 运行测试
```

需要 **GCC** 和 **GNU Make**。

## 项目结构

```
mini-electronic-mfg-test/
├── mini-ate-test/               # 自动化测试设备校准与数字/混合信号测试
├── mini-boundary-scan-jtag/     # 边界扫描与 JTAG（IEEE 1149.1）链调试
├── mini-electronic-packaging/   # IC 封装类型、寄生效应、引线键合与倒装焊
├── mini-failure-analysis/       # FMEA、失效物理、根因诊断与统计分析
├── mini-pcb-design-fab/         # PCB 设计规则、Gerber 输出、阻抗控制与可制造性分析
├── mini-quality-control/        # SPC 统计过程控制、量具 R&R、过程能力与抽样方案
├── mini-reliability-test/       # 加速寿命试验、Weibull 分析、寿命数据与可靠性框图
└── mini-smt-assembly/           # 焊膏涂覆、贴片、回流焊温度曲线与 SMD 建模
```

## 许可证

MIT
