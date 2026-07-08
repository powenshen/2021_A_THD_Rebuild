# MSPM0G3507 重构计划

## 目标

在 `MSPM0G3507` 上重构 2021 电赛 A 题“信号失真度测量装置”，复用当前 STM32 项目中已经验证过的测量组织、THD 算法思路、测试方法和输出格式，但不继承 STM32F103 的底层外设实现和高频性能补丁。

第一阶段只建立 MSPM0 工程骨架和迁移边界，不迁移大量代码，不实现 ADC/Timer/DMA/UART 外设。

## 分支策略

- `master`：作为 MSPM0 重构起点，保留 Phase3 命令触发测量流。
- `port/mspm0g3507-foundation`：MSPM0 工程骨架、文档、工具链方案。
- `research/thd-error-reduction`：参考 THD 误差修正、lobe energy 和测试数据。
- `research/sequential-sampling`：参考顺序采样实验结论，但不作为 MSPM0 第一版主线。
- `archive/stm32-bluetooth-lcd-ui-snapshot`：参考 LCD/手机输出格式，不继承 STM32 FSMC/LCD 底层。

## 推荐架构

```text
firmware_mspm0/
  ti_project/
    syscfg/
    generated/
    linker/
    startup/
  user/
    app/
    algorithm/
    drivers/
    bsp/
    platform/mspm0g3507/
    output/
  tests/offline/
```

模块职责：

- `app`：测量状态机、启动命令、估频流程、采样轮次组织。
- `algorithm`：FFT、频率估计、谐波提取、THD、窗函数、校准数学。
- `drivers`：LCD、蓝牙、外置 ADC、Flash 等外部芯片或模块协议。
- `bsp`：具体 PCB 硬件拓扑、引脚别名、模拟开关、增益选择、电源控制。
- `platform/mspm0g3507`：ADC、Timer、DMA、UART、GPIO、Clock 等 MCU 外设能力封装。
- `output`：串口、LCD、手机协议和结果格式化。
- `ti_project`：SysConfig、SDK 生成文件、启动文件、链接脚本和 TI 工程元数据。

依赖规则：

- `algorithm` 禁止依赖 TI DriverLib、SysConfig 生成头文件、UART、LCD 或硬件句柄。
- `app` 调用平台抽象接口，不直接操作 ADC/Timer/DMA 寄存器。
- `bsp` 可以调用 `platform`，但不包含应用状态机。
- `drivers` 通过 `platform` 或回调访问总线，不包含应用状态机。
- `output` 只消费统一结果结构体，不重新计算 THD。
- `platform/mspm0g3507` 是唯一允许调用 TI DriverLib 的用户层。

## 可复用内容

优先复用：

- `window.c/.h` 的窗函数数据和使用方式。
- `data_addr.c` 中 FFT、基波搜索、谐波搜索、THD 计算思路。
- `empty_stm32.c` 中命令触发、估频、采样轮次、最终输出的流程思想。
- `uart.c` 中串口文本帧和结果输出格式思想。
- `docs/` 和 `test_log/` 中的测试方法、误差分析和高频边界记录。

谨慎参考：

- `research/thd-error-reduction` 中的 lobe energy 思路可以迁移到 MSPM0 算法层。
- `research/sequential-sampling` 中的顺序采样只作为备选高频策略，不进入第一版主线。

不直接复用：

- `stm32_port.c`。
- STM32 CubeMX `Core`、`Drivers`、`.ioc`、启动文件、链接脚本。
- STM32F103 专用采样率参数、ADC 极限配置和 TIM 触发细节。
- `bsp_lcd.c` 中的 STM32 FSMC 总线配置。

## 阶段计划

### Phase 0：Foundation

- 建立 `firmware_mspm0` 目录骨架。
- 写明工具链安装方案和模块边界。
- 不生成 TI 工程，不迁移算法代码。
- 安装并记录 TI SDK、SysConfig、CCS 的实际状态。

预期结果：仓库中出现 MSPM0 重构入口和文档，后续工程师可以按文档安装工具并导入 TI 示例。

### Phase 1：TI 最小工程

- 使用 MSPM0 SDK 示例或 SysConfig 新建最小工程。
- 确认 LP-MSPM0G3507 或目标板能编译、烧录、串口输出 ready。
- 建立 `platform/mspm0g3507` 的最小 UART/GPIO 抽象。
- 推荐从 SDK 示例 `examples\nortos\LP_MSPM0G3507\driverlib\empty` 或 `uart_echo_interrupts_standby` 起步。

预期结果：MSPM0 工程可启动，具备基础日志能力。

### Phase 2：实时采样主链路

- 配置 ADC + Timer + DMA 固定采样率。
- 迁移窗函数、FFT/THD 核心算法到 `algorithm`。
- 对 1 kHz 正弦、方波、三角波做串口输出验证。
- 参考 SDK 示例 `adc12_triggered_by_timer_event` 和 `adc12_max_freq_dma`。

预期结果：低频 THD 和 H2-H5 结果接近 STM32 已验证表现。

### Phase 3：动态频率和高速能力

- 加入估频和动态采样率选择。
- 优先使用 MSPM0G3507 的高速实时 ADC 能力。
- 评估 1 kHz 到 100 kHz 下基波和 2 到 5 次谐波的可测范围。
- CMSIS-DSP 接入优先参考 `cmsis_dsp_fft_q15` 示例；第一版算法可先保持与 STM32 类似的 FFT/谐波搜索结构。

预期结果：明确 MSPM0 实时方案的稳定频率上限。

### Phase 4：显示和通信

- 根据实际硬件选择 LCD、蓝牙或串口屏。
- 复用结果格式思想，不复用 STM32 底层显示总线。

预期结果：完成题目要求的本地显示和手机/外部通信能力。

### Phase 5：校准和最终测试

- 完成幅值、偏置、频率、THD 误差校准。
- 固化测试集、误差表和最终性能边界。

预期结果：形成可交付版本和测试报告。

## 关键默认选择

- 第一版 MSPM0 主线走实时高速 ADC，不继承 STM32F103 顺序采样主路径。
- 算法先保持 float/CMSIS-DSP 思路；如性能不足，再评估 MSPM0 MATHACL 或定点化。
- 输出先用 UART 日志，再接 LCD/蓝牙。
- 所有 TI 生成文件保持生成属性，用户代码放在 `firmware_mspm0/user`。
