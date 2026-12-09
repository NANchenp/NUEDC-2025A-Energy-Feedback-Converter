# NUEDC-2025A-Energy-Feedback-Converter

<p align="left">
  <img src="https://img.shields.io/badge/NUEDC%202025-National%202nd%20Prize%20(%E5%9B%BD%E5%AE%B6%E4%BA%8C%E7%AD%89%E5%A5%96)-gold" alt="National 2nd Prize">
  <img src="https://img.shields.io/badge/MCU-STM32G474RETx-blue" alt="STM32G474RETx">
  <img src="https://img.shields.io/badge/Toolchain-ARM%20GCC%20%7C%20Keil%20MDK-purple" alt="Toolchain">
  <img src="https://img.shields.io/badge/IDE-VS%20Code-007ACC" alt="VS Code">
  <img src="https://img.shields.io/badge/EDA-LCEDA%20Pro%20(%E5%98%89%E7%AB%8B%E5%88%9B)-green" alt="LCEDA">
  <img src="https://img.shields.io/badge/License-MIT-lightgrey" alt="MIT License">
</p>

**2025 年全国大学生电子设计竞赛 A 题《能量回馈的变流器负载试验装置》开源工程（全国二等奖 / 陕西赛区一等奖）**

本项目构建了一套基于 **STM32G474RETx** 的**“受试变流器 1（DC-AC 三相逆变）+ 变流器 2（AC-DC 能量回馈整流）”闭环试验系统**。仓库完整包含模块化数字控制固件（支持 VS Code + ARM GCC 与 Keil MDK 双工具链）、硬件原理图与 PCB 工程（嘉立创 EDA 专业版）以及 MATLAB/Simulink 闭环仿真模型。

---

## 一、赛题指标要求与系统实测表现

| 指标项 | 赛题要求（本科组 A 题） | 本项目设计 / 实测表现 |
| :--- | :--- | :--- |
| **额定输出交流电（变流器 1）** | $f_1 = 50\ \text{Hz}$，线电压 $U_1 = 32\ \text{V} \pm 0.25\ \text{V}$，额定线电流 $I_1 = 2\ \text{A}$ | 线电压有效值 PI 闭环稳压至 $32.0\ \text{V}$，满载 $2.0\ \text{A}$ 稳定运行 |
| **输出电压总谐波畸变率（THD）** | $\text{THD} \le 2\%$ | 高分辨率 HRTIM 20 kHz SPWM 调制 + LC 滤波，低谐波正弦输出 |
| **负载调整率 $S_{I1}$** | $I_1 \in [0\ \text{A}, 2\ \text{A}]$ 变化时 $S_{I1} \le 0.3\%$ | 闭环稳压结合全负载区间分段线性度采样校准，满足高精度稳压要求 |
| **输出变频范围** | $20\ \text{Hz} \sim 100\ \text{Hz}$，步进 $1\ \text{Hz}$ | 支持 $20\ \text{Hz} \sim 100\ \text{Hz}$ 在线 **1 Hz 步进调频** |
| **能量回馈与直流源输入功率 $P_d$** | $I_1 = 2\ \text{A}$ 回馈运行时 $P_d = I_d U_d$ 越小越好 | **回馈闭环状态下直流源输入功率仅 $6.6\ \text{W}$** |

---

## 二、项目核心技术亮点

* **闭环回馈拓扑与环流抑制**：针对两级共母线变流器能量闭环回馈中共模环流强、传统对称滤波高频损耗大的问题，构建“三相逆变 + 三相整流”能量回馈架构，串入 **2 mH 三相共模电感**有效抑制回馈环流并降低开关损耗。
* **高分辨率发波与确定性数字采样**：基于 **STM32G474（162 MHz Cortex-M4F + CMSIS-DSP）**，利用 **HRTIM1**（Master 定时器同步复位 Timer D/E/F）与 **TIM1**（中心对齐）分别产生两级三相 20 kHz PWM 驱动信号，结合 **ADC1/ADC2 + 循环 DMA** 与 **TIM2 20 kHz（$T_s = 50\ \mu\text{s}$）** 定时中断构建确定性采样与控制链路。
* **逆变 PI 稳压调频 + 整流准 PR 能量回馈**：
  * **逆变侧**：采用线电压有效值 **PI 闭环控制**（每 20 ms 更新一次调制度），支持 **20 Hz ~ 100 Hz** 范围内 **1 Hz 步进变频**与幅值调节；
  * **整流回馈侧**：采用双线性变换离散化的 **准比例谐振（Quasi-PR）电流控制器**结合电压前馈，实现交流电流相位精确跟踪与高效能量回馈。
* **优异能效表现**：在能量回馈闭环运行状态下，外部直流源仅需补充系统损耗，**实测直流源输入功率低至 6.6 W**。

---

## 三、系统总体架构

```mermaid
flowchart LR
    DC["直流稳压电源 Ud = 60V (回馈输入仅 6.6W)"] --> INV["受试变流器 1：DC-AC 三相逆变 (IR2104 + LC 滤波)"]
    INV -->|"U1 = 32V, I1 = 2A, 20~100Hz"| CM["连接单元：2mH 三相共模电感"]
    CM --> REC["变流器 2：AC-DC 能量回馈整流"]
    REC -->|"直流母线能量回馈"| DC

    MCU["STM32G474RETx 主控 (162MHz / FPU / DSP)"] -->|"HRTIM1 20kHz: 稳压 + 1Hz 调频"| INV
    MCU -->|"TIM1 20kHz: Quasi-PR + 电压前馈"| REC
    SENSE["差分线电压 & 两级相电流采样"] -->|"ADC1 / ADC2 + 循环 DMA"| MCU
    UI["OLED 状态屏 + 8 键交互"] <-->|"I2C1 / GPIO"| MCU
```

### 硬件装置实物图

<p align="center">
  <img src="Docs/images/hardware_prototype.jpg" alt="能量回馈变流器装置硬件实物图（未完整连线状态）" width="760">
  <br>
  <em>图：装置硬件实物整体布局（部分测试线束未连接状态）—— 包含中央 STM32G474 主控与信号转接底板（带 OLED 与按键）、上下两级三相全桥变流功率板（IR2104 驱动 + 铁硅铝磁环 LC 滤波）、辅助电源板、采样调理模块及保护断路器</em>
</p>

---

## 四、仓库目录结构

```text
NUEDC-2025A-Energy-Feedback-Converter/
├── .vscode/                                        # 仓库根目录 VS Code 配置 (打开根目录即可编译/烧录/调试)
├── Docs/
│   ├── images/
│   │   └── hardware_prototype.jpg                  # 硬件装置实物布局照片
│   └── 2025_A题_能量回馈的变流器负载试验装置.pdf    # 2025 电赛 A 题官方赛题要求
├── Firmware/
│   └── DAC_hrtim_PR_DQ/                            # STM32G474RETx 固件源码工程
│       ├── .vscode/                                # VS Code 编译(Make) / 烧录(OpenOCD) / 调试(Cortex-Debug)配置
│       ├── Core/
│       │   ├── Inc/                                # 核心头文件 (PID.h, PR.h, SPWM.h, Key.h 等)
│       │   └── Src/                                # 核心控制源码 (main.c, PID.c, PR.c, hrtim.c, adc.c 等)
│       ├── Drivers/                                # STM32G4xx HAL 驱动与 CMSIS / CMSIS-DSP 库
│       ├── MDK-ARM/
│       │   ├── user/                               # OLED 显示驱动与 CORDIC 辅助模块
│       │   └── DAC_hrtim_PR_DQ.uvprojx             # Keil MDK-ARM V5 工程文件
│       ├── build/                                  # GCC 编译输出目录 (本地生成, 已被 .gitignore 忽略)
│       ├── DAC_hrtim_PR_DQ.ioc                     # STM32CubeMX 硬件外设配置文件
│       ├── Makefile                                # ARM GCC 编译脚本
│       ├── STM32G474XX_FLASH.ld                    # STM32G474RETx 链接脚本 (512KB Flash / 128KB RAM)
│       └── startup_stm32g474xx.s                   # GCC 工具链启动汇编文件
├── Hardware/                                       # 模块化硬件设计工程 (嘉立创 EDA 专业版 .epro)
│   ├── ProPrj_stm32G474最小系统板.epro               # STM32G474RETx 主控最小系统板
│   ├── ProPrj_三相逆变器ir2104.epro                  # 基于 IR2104 驱动的三相变流功率板
│   ├── ProPrj_差分电压采样.epro                      # 交流线电压/母线电压差分采样调理模块
│   ├── ProPrj_交流电流采样.epro                      # 交流相电流采样与偏置调理模块
│   └── ProPrj_基于TPS5430的辅助电源.epro             # 基于 TPS5430 的辅助供电电源模块
├── Simulation/
│   └── DC_AC_DC.slx                                # MATLAB/Simulink 闭环能量回馈仿真模型
├── .gitignore
├── LICENSE                                         # MIT 开源许可证
└── README.md
```

---

## 五、控制算法与软硬件模块说明

### 1. 固件控制链路与仿真模型对应关系
固件 `Core/Src/main.c` 中的 **20 kHz（$T_s = 50\ \mu\text{s}$）确定性控制中断**与 `Simulation/DC_AC_DC.slx` 仿真模型严格对应：
* **`Sampling_AcquireAndCalcRMS()`**：采集差分线电压 $u_{AB}, u_{BC}$ 与两级相电流，执行无中线三相对称系统的线-相电压变换（对应仿真 **`2/3Trans`** 模块：$u_A = \frac{2u_{AB}+u_{BC}}{3},\ u_C = \frac{-u_{AB}-2u_{BC}}{3}$），并以 400 点/周期计算均方根有效值（RMS）驱动变流器 1 稳压环（`PID_CalcVoltageStep()`）。
* **`Conv1_InverterUpdatePWM()`**：实时计算三相调制波并更新 `HRTIM1` Timer D/E/F 比较寄存器，实现 $32\ \text{V}$ 稳压与 $20 \sim 100\ \text{Hz}$ 步进调频。
* **`Conv2_RectifierFeedbackControl()`**：对应仿真 **`PR电流内环`** 模块，调用双通道准 PR 控制器 `PR_Calc()` 跟踪同步参考电流，叠加相电压前馈并按 $U_d = 60\ \text{V}$ 直流母线归一化后利用 $d_B = -d_A - d_C$ 更新 `TIM1` 占空比。

### 2. 准 PR（Quasi-PR）谐振电流控制器（`Core/Src/PR.c`）
针对传统 PI 控制器在静止坐标系下跟踪正弦交流量存在稳态幅相误差的问题，变流器 2 采用 `PR_Controller_t` 准 PR 控制器，连续域传递函数为：

$$G_{\text{PR}}(s) = K_p + \frac{2 K_r \omega_c s}{s^2 + 2 \omega_c s + \omega_0^2}$$

工程中以 $f_s = 20\ \text{kHz}$（$T_s = 50\ \mu\text{s}$）采用**双线性变换（Tustin）**离散化为二阶差分方程实时求解：

$$y[n] = -A_1 y[n-1] - A_2 y[n-2] + B_0 x[n] + B_1 x[n-1] + B_2 x[n-2]$$

### 3. 按键与交互功能（`Core/Inc/Key.h` & `Core/Src/main.c`）
* **OLED 实时监测**：显示线电压有效值 $U_{AB}$、输出电流有效值 $I_1$、当前输出频率 `freq_hz`、调制度 `mod_index_a`、回馈设定电流 `ref_curr_rms` 以及 `PID / PR` 闭环使能状态位。
* **在线参数调节**：
  * `KEY_CURR_INC / KEY_CURR_DEC`（PC4 / PC5）：回馈电流给定值步进增减（`±0.1 A`）；
  * `KEY_FREQ_INC / KEY_FREQ_DEC`（PB15 / PA7）：变流器 1 输出频率在 **20 Hz ~ 100 Hz** 内 **1 Hz 步进调节**；
  * `KEY_PID_TOGGLE`（PC12）：变流器 1 电压闭环 / 开环一键切换；
  * `KEY_MOD_INC / KEY_MOD_DEC`（PC13 / PC9）：开环调制度微调（`±0.001`）；
  * `KEY_PR_TOGGLE`（PC7）：变流器 2 准 PR 能量回馈电流闭环使能切换。

---

## 六、快速使用指南

### 1. 固件编译、烧录与在线调试

#### 方式 A：VS Code + ARM GCC + OpenOCD（推荐）

**环境准备**：
* 工具链：`arm-none-eabi-gcc`（已验证 14.3.rel1）、`mingw32-make`、`openocd`，三者均需加入系统 `PATH`；
* VS Code 插件：`C/C++`（`ms-vscode.cpptools`）、`Cortex-Debug`（`marus25.cortex-debug`）；
* 下载器：ST-Link。

**操作**（打开仓库根目录或 `Firmware/DAC_hrtim_PR_DQ` 目录均可）：

| 操作 | 方法 | 对应任务 |
| :--- | :--- | :--- |
| 编译 | `Ctrl + Shift + B` | `Build (make -j4)` |
| 烧录 | `终端 → 运行任务 → Flash (OpenOCD)` | 先编译，再经 ST-Link 烧录、校验并复位 |
| 在线调试 | 连接 ST-Link 后按 `F5` | `Cortex Debug (ST-Link OpenOCD)` |
| 清理 | `终端 → 运行任务 → Clean (make clean)` | 删除 `build/` 目录 |

**编译输出**（位于 `Firmware/DAC_hrtim_PR_DQ/build/`）：

| 文件 | 用途 |
| :--- | :--- |
| `DAC_hrtim_PR_DQ.elf` | 带调试符号的可执行文件，OpenOCD 烧录与 Cortex-Debug 调试使用 |
| `DAC_hrtim_PR_DQ.hex` | Intel HEX 固件，可用 STM32CubeProgrammer 等工具烧录 |
| `DAC_hrtim_PR_DQ.bin` | 纯二进制固件，烧录起始地址 `0x08000000` |
| `DAC_hrtim_PR_DQ.map` | 链接映射文件，用于查看各函数/变量的地址与内存占用 |

当前版本（`-Og` 调试优化）资源占用约为 **Flash 31.4 KB / 512 KB（6%）**、**RAM 13.5 KB / 128 KB（10%）**。

> [!NOTE]
> * 源码未改动时再次按 `Ctrl + Shift + B`，`make` 会提示无需重新编译，`build/` 下文件时间戳不会更新；需要强制全量编译时，先执行 `Clean` 再编译。
> * 链接阶段出现的 `_close / _lseek / _read / _write is not implemented` 警告来自 `nano.specs + nosys` 的标准库桩函数，本工程未使用文件 I/O，可忽略。

#### 方式 B：Keil MDK-ARM
1. 安装 Keil MDK V5（ARMCC V5 编译器）及 `Keil.STM32G4xx_DFP` 芯片支持包；
2. 双击打开 `Firmware/DAC_hrtim_PR_DQ/MDK-ARM/DAC_hrtim_PR_DQ.uvprojx` 编译烧录（输出位于 `MDK-ARM/DAC_hrtim_PR_DQ/`）。

> [!IMPORTANT]
> 竞赛现场实测数据基于重构前的原始固件。开源版本在**不改变控制算法与标定参数**的前提下进行了模块化重构与命名规范化，已通过 ARM GCC 编译验证；复现硬件实验时建议先在低压、轻载条件下确认 PWM 输出与采样读数正常，再逐步升压带载。

### 2. Simulink 仿真运行
1. 打开 MATLAB，先将**当前工作文件夹（Current Folder）**切换至仓库下的 `Simulation/` 目录（确保 Rapid Accelerator 模式拥有本地写入缓存权限）；
2. 打开 `DC_AC_DC.slx` 点击运行即可查看两级变流器闭环波形。

### 3. 硬件图纸查看
1. 打开 **嘉立创 EDA 专业版（LCEDA Pro）**（网页版或桌面客户端）；
2. 选择 `文件 -> 导入 -> 嘉立创EDA专业版`，导入 `Hardware/` 目录下的 `.epro` 工程即可查看完整原理图与 PCB 布局。

---

## 七、开源协议与安全声明

* 本仓库采用 **[MIT License](LICENSE)** 开源协议，欢迎学习与交流。
* **高压实验安全提示**：电力电子变流器主回路涉及较高交直流母线电压与大电流能量流动，复现硬件实验时请务必做好隔离采样保护、辅助电源限流以及带载防炸机防护措施。
