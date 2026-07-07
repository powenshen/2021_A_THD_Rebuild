# 21A-1 到 STM32F103VET6 复刻规划

## 1. 资料与目录结构

本工程目标是以 `references/21A-1` 为主参考，用 STM32F103VET6 复刻 2021 年电赛 A 题“信号失真度测量装置”的整体设计思想。STM32 底层工程以 `firmware/cubemx_project_baseline` 为基线，`Core`、`Drivers`、启动文件、链接脚本和 `.ioc` 保持 CubeMX/ST 官方生成来源。

`references/21A-1` 当前可分为三类资料：

- report：`大三2组-21A.pdf`、`大三2组-21A.docx`，说明系统方案、算法思路、测试结果。
- coding：`21A/21A`，TI CCS/SysConfig 工程，核心源码为 `empty.c`、`data_addr.c`、`uart.c`、`window.c`、`all.h`。
- hardware：未发现独立原理图工程文件，硬件信息主要来自报告文字和插图。报告中存在前端描述不一致：系统方案写 AD620，电路设计段落写 OPA843 放大 5 倍加 OPA27 抬升。

TI 工程中的 `Debug` 目录包含编译产物、生成的 `ti_msp_dl_config.*`、map/out/object 文件，可用于理解外设配置，但不应作为 STM32 代码迁移来源。

## 2. 题目指标与 21A-1 架构摘要

题目基本要求：

- 输入峰峰值：300 mV 到 600 mV。
- 输入基频：1 kHz。
- THD 范围：5% 到 50%。
- THD 测量误差绝对值不超过 5%。
- 显示 THD 测量值。
- 失真度测量与显示总用时不超过 10 秒。

题目发挥要求：

- 输入峰峰值扩展为 30 mV 到 600 mV。
- 输入基频扩展为 1 kHz 到 100 kHz。
- THD 测量误差绝对值不超过 3%。
- 显示一个周期波形。
- 显示基波与 2 到 5 次谐波归一化幅值。
- 在手机上显示 THD、一个周期波形、归一化幅值。

21A-1 总体硬件方案：

- 主控：MSPM0G3507。
- 采样：MCU 片内 ADC，经 DMA 搬运 2048 点。
- 前端：对 30 mV 到 600 mV 输入进行放大和直流抬升，使其进入 ADC 可采范围。
- 显示：广州大彩七寸串口屏。
- 手机通信：HC-05 蓝牙模块。

21A-1 软件信号流：

1. 手机或蓝牙串口发送启动字节 `88`。
2. MCU 启动定时器触发 ADC 采样，DMA 收满 2048 点后进入采样完成中断。
3. 第一次 FFT 用于找基波频点，并据此调整定时器装载值，让后续采样更适合 THD 计算。
4. 后续采样执行去直流、Hanning 加窗、2048 点复数 FFT、幅值谱计算。
5. 在基波频点附近找最大值作为基波幅值，在 2 到 5 倍基波频点附近找谐波幅值。
6. 使用 `sqrt(U2^2 + U3^2 + U4^2 + U5^2) / U1` 计算 THD，连续 4 次结果取平均后转成百分比。
7. 将谐波归一化幅值、THD、波形数据发送到串口屏和蓝牙端。

21A-1 源码模块关系：

- `empty.c`：程序入口、外设初始化、DMA 地址配置、ADC DMA 完成中断、UART 启动命令处理、测量轮次控制。
- `data_addr.c`：FFT、基波索引查找、谐波幅值查找、THD 计算。注释中保留过 Goertzel 方案，但实际未启用。
- `uart.c`：浮点数拆包发送、串口屏字符串命令、波形点发送、重建波形输出。
- `window.c` / `window.h`：Hanning 窗系数。
- `empty.syscfg` / `Debug/ti_msp_dl_config.*`：MSPM0 外设配置，包括 ADC12、DMA、TimerA、两路 UART。

## 3. STM32F103VET6 对应关系与迁移边界

可迁移的内容：

- 测量组织方式：启动命令、首次估频、后续多轮测量、平均 THD。
- 算法流程：去直流、窗函数、频谱峰值搜索、2 到 5 次谐波幅值、THD 公式。
- 输出内容思想：THD、基频、基波和谐波归一化幅值、一周期波形。
- 状态判断思想：采样完成后处理，异常 THD 可丢弃或重测，最终输出稳定结果。

不可直接迁移的内容：

- TI DriverLib API，例如 `DL_ADC12_*`、`DL_DMA_*`、`DL_TimerA_*`、`DL_UART_Main_*`。
- SysConfig/CCS 工程结构、TI 生成外设配置、MSPM0 启动文件和链接脚本。
- MSPM0 外设寄存器地址和 DMA FIFO 地址。

STM32 对应关系：

| 21A-1 / MSPM0 | STM32F103VET6 规划 |
| --- | --- |
| MSPM0G3507 | STM32F103VET6 |
| ADC12 + DMA | ADC1 + DMA1_Channel1 |
| TimerA event trigger | TIM3 TRGO update trigger |
| UART0 115200 蓝牙/命令 | USART1 115200 串口日志，后续可扩展蓝牙 |
| UART1 38400 串口屏 | 后续预留串口屏输出层 |
| CMSIS FFT 思路 | 优先补齐 CMSIS-DSP；若暂不可用，先用小型可测试算法闭环 |
| Hanning 2048 点窗 | 可保留同等窗函数，但需注意 Flash/RAM 占用 |

当前 `firmware/cubemx_project_baseline` 已存在重要线索：

- `main.c` 已包含 `AppThd_Init()`、`AppThd_RunForever()` 和 `HAL_ADC_ConvCpltCallback()` 对 `AppThd_OnAdcConvCplt()` 的调用。
- `CMakeLists.txt` 已引用 `../User/App/app_thd.c`、`../User/App/thd_calc.c`、`../User/Bsp/adc_capture.c`、`../User/Bsp/bsp_log.c`。
- 但当前仓库中未发现 `firmware/User` 目录，说明下一阶段要补齐这些用户模块，不能修改或伪造 `.ioc` 来绕过结构问题。

## 4. STM32 软件模块划分

第一版软件架构按“硬件抽象、采样、算法、测量流程、输出协议”分层：

- `firmware/User/Bsp/adc_capture`
  - 持有 ADC DMA 采样缓冲区。
  - 提供启动采样、停止采样、设置 TIM3 采样率、采样完成标志。
  - 只依赖 STM32 HAL 和 CubeMX 生成的 `adc.h`、`tim.h`。

- `firmware/User/App/thd_calc`
  - 输入原始 ADC 样本和采样率。
  - 完成去直流、窗函数、频率识别、基波幅值、2 到 5 次谐波幅值、THD。
  - 输出结构化结果：基频、THD 百分比、归一化幅值数组、可选一周期波形索引范围。
  - 算法层不直接调用 HAL、UART、GPIO。

- `firmware/User/App/app_thd`
  - 测量状态机：Idle、PrimeCapture、RetuneSampling、MeasureRounds、Report。
  - 管理启动命令、采样轮次、超时、错误状态。
  - 第一版可上电后自动测量或通过串口命令触发，默认采用串口日志输出。

- `firmware/User/Bsp/bsp_log`
  - 封装 USART1 文本输出。
  - 第一版输出人可读日志，例如 `freq=1000.0Hz thd=12.34% h2=0.10 h3=0.05 h4=0.02 h5=0.01`。
  - 后续扩展 `output_protocol` 时再加入串口屏帧格式和蓝牙浮点打包协议。

## 5. 分阶段实现计划

Phase 0：仓库与资料基线

- 初始化 Git 仓库。
- 提交当前未修改快照，提交信息为 `chore: import initial project snapshot`。
- 新增本设计规划文档，记录资料理解、迁移边界和后续实现路线。

预期效果：任何后续修改都能与原始资料和 CubeMX baseline 清楚对比。

Phase 1：最小 STM32 架构落地

- 补齐 `firmware/User/App` 和 `firmware/User/Bsp` 中 CMake 已引用的最小模块。
- 保持 `Core`、`Drivers`、启动文件、链接脚本、`.ioc` 不改。
- 让工程至少能通过 CMake 配置和编译，串口能输出启动日志。

预期效果：STM32 工程结构完整，用户代码与 CubeMX 生成代码分离。

Phase 2：固定采样率 1 kHz 测量闭环

- 使用 TIM3 TRGO 触发 ADC1 DMA 采样 2048 点。
- 先固定采样率，例如 64 kHz，用于 1 kHz 基本要求验证。
- 实现基本去直流、幅值估计、THD 计算和 USART1 日志输出。

预期效果：能对 1 kHz、300 mV 到 600 mV、5% 到 50% THD 信号输出测量结果。

Phase 3：基频识别与采样率调整

- 迁移 21A-1 的“首次采样估频，后续调整采样率”的测量组织思想。
- 根据识别到的基波频率选择采样率，保证 5 次谐波满足采样定理并兼顾 FFT 分辨率。
- 对 1 kHz、50 kHz、100 kHz 三档做验证记录。

预期效果：覆盖题目发挥部分 1 kHz 到 100 kHz 的核心范围。

Phase 4：显示与通信扩展

- 在串口日志中输出 THD、基频、基波和 2 到 5 次谐波归一化幅值。
- 输出一周期波形点，先用文本或二进制简单帧格式。
- 评估是否复刻 21A-1 的串口屏帧格式和蓝牙 5 字节浮点拆包格式。

预期效果：满足“测量信息可外部显示”的软件接口准备。

Phase 5：硬件前端与校准

- 确认最终模拟前端是 AD620 方案，还是 OPA843 放大加 OPA27 抬升方案。
- 明确增益、偏置、输入保护、带宽、噪声和 ADC 满量程映射。
- 建立校准记录：零点、幅值、频率、THD 误差、低幅值稳定性。

预期效果：明确 STM32 复刻版本与 TI 参考版本的真实性能差异。

## 6. 需要确认的硬件方案

以下事项需要在进入高性能固件前确认：

- 模拟前端最终器件和拓扑：AD620，还是 OPA843 + OPA27。
- 输入范围是否按题目发挥部分完整支持 30 mV 到 600 mV。
- 放大倍数是否固定，是否需要量程切换。
- ADC 输入直流偏置目标值，建议接近 1.65 V。
- 前端带宽是否能覆盖 100 kHz 基波的 5 次谐波，即至少 500 kHz，且留有裕量。
- STM32 ADC 输入保护、电源噪声、参考电压稳定性。
- USART1 是否同时承担日志和外部蓝牙；若需要串口屏，是否增加第二路 USART。

## 7. 预期差异与风险

- STM32F103VET6 为 Cortex-M3，无 FPU；MSPM0G3507 报告称使用 Cortex-M4F。浮点 FFT 和实时性可能明显不同。
- STM32F103 片内 ADC 为 12 位，参考方案描述 MSPM0 ADC 为 14 位，低幅值 30 mV 测量精度更依赖前端增益、噪声和校准。
- 100 kHz 基波需要分析到 500 kHz 的 5 次谐波，STM32 ADC 采样率、前端带宽、采样保持时间都会成为限制。
- 2048 点浮点 FFT 在 STM32F103 上可能占用较多 RAM 和时间。若 CMSIS-DSP 集成成本或性能不满足要求，需要评估定点 FFT、Goertzel 或分段策略。
- 原 21A-1 使用串口屏和手机 App，本复刻第一版默认只做 USART1 日志输出，显示体验会先弱于参考设计。
- 参考源码中谐波搜索窗口和采样率调整公式带有经验参数，迁移时应先写测试和记录，不应机械复制。

## 8. 验证计划

文档阶段：

- 人工检查本文档是否覆盖题目指标、21A-1 信号流、源码流程、STM32 对应关系、迁移边界。

固件结构阶段：

- 构建 `firmware/cubemx_project_baseline`。
- 确认 CMake 引用的 `firmware/User` 模块存在，且不修改 `.ioc`。
- 上电后 USART1 输出启动日志。

算法阶段：

- 使用合成采样数组测试纯正弦、已知 2 到 5 次谐波比例的信号。
- 验证 THD 与归一化幅值计算结果。
- 测试 1 kHz、50 kHz、100 kHz 对应的频率识别稳定性。

硬件阶段：

- 使用函数/任意波形发生器输出题目范围内信号。
- 记录 1 kHz、50 kHz、100 kHz 的 THD、误差、测量耗时。
- 重点测试 30 mV 小信号和 100 kHz 高频输入下的稳定性。

