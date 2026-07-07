# 21A-1 到 STM32F103VET6 轻量移植规划

## 1. 目标与原则

本工程目标是以 `references/21A-1` 为主参考，用 STM32F103VET6 复刻 2021 年电赛 A 题“信号失真度测量装置”的整体设计思想。当前优先级不是重新设计一套全新的软件架构，而是尽可能复用 21A-1 已有源码，在 STM32 上尽快形成可测量闭环。

核心原则：

- 优先复用 `empty.c`、`data_addr.c`、`uart.c`、`window.c/.h` 的文件组织、函数名和主要流程。
- 只替换与 TI MSPM0 强绑定的外设调用、初始化、中断和工程配置。
- 不把 `App/Bsp` 分层作为第一版强制架构；CMake 中已有的 `AppThd_*` 残留可以改掉，不必围绕它设计。
- 不伪造 `.ioc`，不手写 CubeMX 生成的 `Core`、`Drivers`、启动文件和链接脚本。
- 不直接复制 TI DriverLib/SysConfig 生成代码到 STM32 固件。

## 2. 资料与目录结构

`references/21A-1` 当前可分为三类资料：

- report：`大三2组-21A.pdf`、`大三2组-21A.docx`，说明系统方案、算法思路、测试结果。
- coding：`21A/21A`，TI CCS/SysConfig 工程，核心源码为 `empty.c`、`data_addr.c`、`uart.c`、`window.c`、`all.h`。
- hardware：未发现独立原理图工程文件，硬件信息主要来自报告文字和插图。报告中存在前端描述不一致：系统方案写 AD620，电路设计段落写 OPA843 放大 5 倍加 OPA27 抬升。

TI 工程中的 `Debug` 目录包含编译产物、生成的 `ti_msp_dl_config.*`、map/out/object 文件，可用于理解外设配置，但不作为 STM32 可移植源码。

## 3. 题目指标与 21A-1 架构摘要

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

## 4. 源文件复用策略

第一版移植按“原文件主干 + STM32 适配层”的方式推进。

| 21A-1 文件 | 复用方式 | STM32 需要改动 |
| --- | --- | --- |
| `window.c/.h` | 基本直接复用 | 只确认 `hanning_2048` 符号、Flash 占用和 CMake 编译路径 |
| `data_addr.c` | 高度复用算法主体 | 调整 include；确认 CMSIS-DSP 可用；整理全局变量声明；修正频点边界风险 |
| `uart.c/.h` | 保留协议函数和输出格式 | 将 `DL_UART_Main_transmitDataBlocking` 替换为 STM32 发送字节函数 |
| `all.h` | 可作为移植入口头文件继续使用 | 去掉 TI 头文件；只保留标准库、CMSIS-DSP、STM32 port 声明和共享全局变量 |
| `empty.c` | 复用测量流程，不原样复用外设代码 | 重写初始化、中断入口、ADC DMA 启停、TIM3 采样率设置、UART 接收触发 |

不建议做 TI DriverLib 兼容层，例如在 STM32 上伪造 `DL_ADC12_*`、`DL_DMA_*`、`DL_TimerA_*`。这样表面上改动少，但会把 MSPM0 的外设模型硬套到 STM32，后续采样率、DMA 触发、中断调试都会更难。

建议新增很薄的 STM32 port 层，只封装 21A-1 代码真正需要的少数动作：

- `port_adc_start_dma(uint16_t *buf, uint32_t len)`
- `port_adc_stop(void)`
- `port_timer_set_sample_rate(float sample_rate_hz)`
- `port_timer_start(void)`
- `port_timer_stop(void)`
- `port_uart0_write_byte(uint8_t data)`
- `port_uart1_write_byte(uint8_t data)`

这样 `uart.c` 和移植后的 `empty.c` 可以少量替换底层调用，同时保留 21A-1 的函数组织和测量逻辑。

## 5. STM32F103VET6 对应关系与迁移边界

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

当前 `firmware/cubemx_project_baseline` 已存在 `AppThd_*` 调用和 CMake 用户模块引用，但这些更像前一轮 scaffold 残留。后续可以改 `main.c` 和 `CMakeLists.txt` 的 USER CODE 区或用户可改区域，使其指向 21A-1 移植文件，而不是必须补齐原来的 `app_thd.c`、`thd_calc.c`、`adc_capture.c`、`bsp_log.c`。

## 6. STM32 轻量目录建议

为了既复用原文件，又避免污染 CubeMX 生成目录，建议新增：

```text
firmware/User/21a1_port/
  all.h
  empty_stm32.c
  data_addr.c
  uart.c
  uart.h
  window.c
  window.h
  stm32_port.c
  stm32_port.h
```

说明：

- `data_addr.c`、`uart.c`、`window.c/.h` 尽量从 `references/21A-1/21A/21A` 拷贝后小改。
- `empty_stm32.c` 承接原 `empty.c` 的测量流程，但不保留 TI 外设初始化和中断 API。
- `stm32_port.c/.h` 是唯一直接接触 STM32 HAL 的轻量适配层。
- `all.h` 保留原工程“共享头文件”的使用习惯，但内容改成 STM32 可编译版本。
- 如果后续发现 `empty_stm32.c` 过大，再拆分测量状态机；第一阶段不主动引入复杂抽象。

## 7. 分阶段实现计划

Phase 0：仓库与资料基线

- 初始化 Git 仓库。
- 提交当前未修改快照，提交信息为 `chore: import initial project snapshot`。
- 新增本设计规划文档，记录资料理解、迁移边界和后续实现路线。

预期效果：任何后续修改都能与原始资料和 CubeMX baseline 清楚对比。

Phase 1：建立 21A-1 源码移植骨架

- 新增 `firmware/User/21a1_port`。
- 拷贝并整理 `window.c/.h`、`data_addr.c`、`uart.c/.h`、`all.h`。
- 新建 `empty_stm32.c` 和 `stm32_port.c/.h`。
- 调整 `firmware/cubemx_project_baseline/CMakeLists.txt`，移除旧的 `AppThd_*` 残留引用，改为编译 21A-1 移植文件。
- 调整 `main.c` 的 USER CODE 区，使 CubeMX 初始化完成后进入 21A-1 移植入口。

预期效果：工程能编译到“外设适配函数存在，主流程可进入”的状态。

Phase 2：固定采样率 1 kHz 测量闭环

- 使用 TIM3 TRGO 触发 ADC1 DMA 采样 2048 点。
- 先固定采样率，例如 64 kHz，用于 1 kHz 基本要求验证。
- 保留 `data_addr.c` 的去直流、Hanning 加窗、FFT、谐波搜索和 THD 计算流程。
- 先用 USART1 输出文本日志，必要时同时保留 `SendNumF32()` 的二进制输出格式。

预期效果：能对 1 kHz、300 mV 到 600 mV、5% 到 50% THD 信号输出测量结果。

Phase 3：复刻首次估频与采样率调整

- 迁移原 `empty.c` 中 `sample_rate_flag`、`fft_flag`、`THD_LOAD[4]` 的测量组织。
- 将原 `TIMER_val` 计算逻辑移植到 STM32 TIM3 的采样率/ARR/PSC 设置函数中。
- 对 1 kHz、50 kHz、100 kHz 三档做验证记录。

预期效果：覆盖题目发挥部分 1 kHz 到 100 kHz 的核心范围。

Phase 4：复刻串口屏和蓝牙输出思想

- 保留 `uart.c` 中 `SendNumF32()`、`sendstring()`、`sendwave()`、`wave_rebuild()` 的函数名和协议结构。
- 若只有 USART1，先将屏幕帧和日志复用到同一路串口；若确认第二路串口硬件，再映射到 USART2/USART3。
- 输出 THD、基频、基波幅值、2 到 5 次谐波归一化幅值和一个周期波形。

预期效果：软件输出行为尽量接近 21A-1，硬件接口按 STM32 实际板卡调整。

Phase 5：硬件前端与校准

- 确认最终模拟前端是 AD620 方案，还是 OPA843 放大加 OPA27 抬升方案。
- 明确增益、偏置、输入保护、带宽、噪声和 ADC 满量程映射。
- 建立校准记录：零点、幅值、频率、THD 误差、低幅值稳定性。

预期效果：明确 STM32 复刻版本与 TI 参考版本的真实性能差异。

## 8. 需要确认的硬件方案

以下事项需要在进入高性能固件前确认：

- 模拟前端最终器件和拓扑：AD620，还是 OPA843 + OPA27。
- 输入范围是否按题目发挥部分完整支持 30 mV 到 600 mV。
- 放大倍数是否固定，是否需要量程切换。
- ADC 输入直流偏置目标值，建议接近 1.65 V。
- 前端带宽是否能覆盖 100 kHz 基波的 5 次谐波，即至少 500 kHz，且留有裕量。
- STM32 ADC 输入保护、电源噪声、参考电压稳定性。
- USART1 是否同时承担日志和外部蓝牙；若需要串口屏，是否增加第二路 USART。

## 9. 预期差异与风险

- STM32F103VET6 为 Cortex-M3，无 FPU；MSPM0G3507 报告称使用 Cortex-M4F。浮点 FFT 和实时性可能明显不同。
- STM32F103 片内 ADC 为 12 位，参考方案描述 MSPM0 ADC 为 14 位，低幅值 30 mV 测量精度更依赖前端增益、噪声和校准。
- 100 kHz 基波需要分析到 500 kHz 的 5 次谐波，STM32 ADC 采样率、前端带宽、采样保持时间都会成为限制。
- 2048 点浮点 FFT 在 STM32F103 上可能占用较多 RAM 和时间。若 CMSIS-DSP 集成成本或性能不满足要求，需要评估定点 FFT、Goertzel 或分段策略。
- 原 21A-1 使用串口屏和手机 App，本复刻第一版默认只做 USART1 日志输出，显示体验会先弱于参考设计。
- 原源码中谐波搜索窗口 `基波索引 * 倍数 - 10` 存在边界风险；移植时应加边界保护，但不改变算法意图。
- 原源码里 `uart.c` 的浮点拆包对 0、负数、指数符号有潜在除零/边界问题；第一版可先保持协议，调试中再做最小修正。
- 原 `empty.c` 在中断里直接做 FFT 和串口输出，这在 STM32 上可能导致实时性问题；第一版可先复刻，若卡顿再改为“中断置标志，主循环处理”。
- 参考源码中采样率调整公式带有经验参数，迁移时应先写测试和记录，不应机械复制。

## 10. Phase 2 实施记录

当前 Phase 2 目标是固定 64 kS/s 采样率下跑通 1 kHz 测量闭环，暂不做 1 kHz 到 100 kHz 的自适应采样率调整。

本阶段实现策略：

- 保留 21A-1 的 `fft()`、`THD_calculation()`、`gADCSamples`、`gFFTmaxValue`、`gFFTFreqIndex`、`harmonic_magnitude`、`THD` 等接口和全局变量。
- `data_addr.c` 暂不直接引入 `arm_cfft_f32`，因为当前 baseline 未纳入 CMSIS-DSP 源码；先用 Goertzel/bin 搜索替代完整 FFT，用于验证固定 1 kHz 场景。
- 每帧仍采 2048 点，先去直流，再乘 `hanning_2048`，搜索 1 kHz 预期频点附近的基波 bin。
- 2 到 5 次谐波按 `基波 bin * 倍数` 附近的小窗口搜索峰值，THD 仍按 `sqrt(U2^2 + U3^2 + U4^2 + U5^2) / U1` 计算。
- `empty_stm32.c` 在 DMA 完成后停止 TIM3，主循环完成计算和串口日志输出，再重新启动下一帧采样，避免处理期间覆盖采样缓冲区。
- USART1 文本输出字段包括：帧号、基频、基波 bin、基波幅值、2 到 5 次谐波归一化幅值、THD 百分比。

Phase 2 串口输出格式示例：

```text
[21a1] frame=1 f=1000.00Hz bin=32 amp=123.456adc h2=0.100 h3=0.000 h4=0.000 h5=0.000 THD=10.00%
```

本阶段限制：

- 频率搜索窗口围绕 1 kHz，不用于 50 kHz、100 kHz；高频覆盖留到 Phase 3。
- Goertzel 方案用于 bring-up 验证，后续若需要复刻 21A-1 的完整频谱输出，应补齐 CMSIS-DSP 或改用更合适的 FFT 实现。
- 当前日志避免依赖 newlib nano 的浮点 `printf`，用整数缩放输出定点文本。

Phase 2 首轮测试结论：

- 1 kHz 正弦、标准方波、三角波测试显示 THD 和 2 到 5 次谐波相对幅度基本正常。
- 方波结果约为 `h3=0.325`、`h5=0.202`、`THD=38.29%`，接近理想方波 3 次/5 次谐波比例和 2 到 5 次谐波 THD。
- 三角波结果约为 `h3=0.108`、`h5=0.040`、`THD=11.56%`，接近理想三角波 3 次/5 次谐波比例和 2 到 5 次谐波 THD。
- 频率输出固定为 `1031.25 Hz` 的根因是 Phase 2 早期 TIM3 配置先把计数时钟降到 1 MHz，再按整微秒周期取整；目标 64 kS/s 实际变成 62.5 kS/s，而算法仍按 64 kS/s 换算频率。
- 已调整 `port_timer_set_sample_rate()`，改为直接根据 TIM 时钟计算 PSC/ARR，并把实际采样率传给算法；在 72 MHz TIM 时钟下，64 kS/s 可由 `PSC=0`、`ARR=1124` 精确得到。
- `amp` 当前单位是 ADC 码值峰值，不是 Vpp 或 mV。600 mVpp、3.3 V 参考下理论峰值约为 372 ADC counts，实测约 369 ADC counts，偏差约 1%，暂不作为 Phase 2 阻塞项。

## 11. 验证计划

文档阶段：

- 人工检查本文档是否体现“尽可能复用 21A-1 代码”的路线。
- 确认 `App/Bsp` 不再是强制架构，CMake 可按移植文件调整。

固件结构阶段：

- 构建 `firmware/cubemx_project_baseline`。
- 确认 `Core`、`Drivers`、启动文件、链接脚本、`.ioc` 未被手写或伪造。
- 确认移植后的 `window.c`、`data_addr.c`、`uart.c`、`empty_stm32.c` 被 CMake 编译。

算法阶段：

- 使用合成采样数组测试纯正弦、已知 2 到 5 次谐波比例的信号。
- 验证 THD 与归一化幅值计算结果。
- 测试 1 kHz、50 kHz、100 kHz 对应的频率识别稳定性。

硬件阶段：

- 使用函数/任意波形发生器输出题目范围内信号。
- 记录 1 kHz、50 kHz、100 kHz 的 THD、误差、测量耗时。
- 重点测试 30 mV 小信号和 100 kHz 高频输入下的稳定性。
