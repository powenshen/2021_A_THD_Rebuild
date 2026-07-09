# MSPM0G3507 SysConfig 配置指南

## 当前结论

当前已提交按 `21A-1` 引脚编订的 `firmware_mspm0/ti_project/syscfg/thd_measure.syscfg`，并已用 SysConfig 1.28 生成 `firmware_mspm0/ti_project/generated` 下的配置文件。

由于目标板实际接线仍未最终确认，如果 PA27、UART0 PA10/PA11 或 UART1 PA17/PA18 与硬件不一致，后续只需要修改 `.syscfg` 并重新生成配置文件。

## 基础参数

- Device：`MSPM0G3507`
- Package：`LQFP-64(PM)`
- SDK product：`C:\ti\mspm0_sdk_2_10_00_04\.metadata\product.json`
- SysConfig：`C:\ti\sysconfig_1.28.0\sysconfig_cli.bat`
- Compiler：`ticlang`
- RTOS：`nortos`

推荐 `.syscfg` 头部使用 SDK 2.10 风格：

```js
//@cliArgs --device "MSPM0G350X" --package "LQFP-64(PM)" --part "Default"
//@v2CliArgs --device "MSPM0G3507" --package "LQFP-64(PM)"
// @cliArgs --rtos nortos
```

## 外设配置

### ADC12

目标：

- 使用 `ADC0`。
- 单通道采样目标信号。
- DMA 搬运 2048 点采样数据。
- 使用 Timer event trigger，而不是软件循环触发。
- DMA 完成后产生 `DL_ADC12_INTERRUPT_DMA_DONE`。

参考 `21A-1` 配置思想：

```js
ADC121.$name = "ADC12_0";
ADC121.powerDownMode = "DL_ADC12_POWER_DOWN_MODE_MANUAL";
ADC121.configureDMA = true;
ADC121.repeatMode = true;
ADC121.sampleTime0 = "62.5 ns";
ADC121.enabledInterrupts = ["DL_ADC12_INTERRUPT_DMA_DONE"];
ADC121.trigSrc = "DL_ADC12_TRIG_SRC_EVENT";
ADC121.enabledDMATriggers = ["DL_ADC12_DMA_MEM0_RESULT_LOADED"];
ADC121.peripheral.$assign = "ADC0";
```

若目标板不沿用 `21A-1`，需要替换：

- `adcMem0chansel`
- `peripheral.adcPinX.$assign`
- DMA trigger 名称是否随 FIFO/MEM 配置变化

### DMA

目标：

- ADC 结果寄存器或 FIFO 到 `gADCSamples[2048]`。
- 源宽度 half word。
- 目标宽度 half word。
- 传输完成后触发 ADC DMA done 中断。

参考配置：

```js
ADC121.DMA_CHANNEL.$name = "ADC_DMA";
ADC121.DMA_CHANNEL.addressMode = "f2b";
ADC121.DMA_CHANNEL.configureTransferSize = true;
ADC121.DMA_CHANNEL.transferSize = 2048;
ADC121.DMA_CHANNEL.srcLength = "HALF_WORD";
ADC121.DMA_CHANNEL.dstLength = "HALF_WORD";
```

如果启用 ADC FIFO 且 2 个样本打包到 1 个 word，需要按 SDK 示例 `adc12_max_freq_dma` 调整缓冲区解释和 DMA transfer size。第一版为降低算法迁移风险，优先保持一个 `uint16_t` 对应一个采样点。

### TIMER

目标：

- Timer 周期事件触发 ADC 采样。
- 软件可动态修改 load value。
- 初始用于估频，后续按基频调整采样率。

参考配置：

```js
TIMER1.$name = "TIMER_0";
TIMER1.timerMode = "PERIODIC";
TIMER1.event1PublisherChannel = 1;
TIMER1.event1ControllerInterruptEn = ["ZERO_EVENT"];
```

`timerPeriod` 初值可先设为安全值，后续由 `platform_timer_set_sample_rate()` 修改。实际最高采样率需通过 MSPM0 SDK 示例和板上测试确认。

### UART

至少配置一个日志/命令 UART：

- 波特率：`115200`
- 格式：8N1
- RX interrupt enabled
- 收到字节 `88`，即字符 `X`，启动一次测量

第二 UART 预留：

- 串口屏、蓝牙或其他显示通信。
- 若硬件暂不接，可以先不启用，避免占用引脚。

`21A-1` 参考：

```js
UART1.$name = "UART_0";
UART1.targetBaudRate = 115200;
UART1.enabledInterrupts = ["RX"];
UART1.peripheral.$assign = "UART0";

UART2.$name = "UART_1";
UART2.targetBaudRate = 38400;
```

若目标板不沿用 `21A-1`，必须按目标板连接替换 UART 实例和 TX/RX 引脚。

### CMSIS-DSP

`21A-1` 使用：

```js
ProjectConfig.genLibCMSIS = true;
```

SDK 2.10 中应优先参考 `examples/nortos/LP_MSPM0G3507/cmsis_dsp/cmsis_dsp_fft_q15` 的 include、library 和编译选项。第一版可以继续使用 float FFT 思路；如性能不足，再评估定点化。

## 生成命令

列出将生成和引用的文件：

```powershell
& 'C:\ti\sysconfig_1.28.0\sysconfig_cli.bat' `
  --compiler ticlang `
  --product 'C:\ti\mspm0_sdk_2_10_00_04\.metadata\product.json' `
  --listGeneratedFiles `
  --listReferencedFiles `
  --output firmware_mspm0\ti_project\generated `
  firmware_mspm0\ti_project\syscfg\thd_measure.syscfg
```

正式生成：

```powershell
& 'C:\ti\sysconfig_1.28.0\sysconfig_cli.bat' `
  --compiler ticlang `
  --product 'C:\ti\mspm0_sdk_2_10_00_04\.metadata\product.json' `
  --output firmware_mspm0\ti_project\generated `
  firmware_mspm0\ti_project\syscfg\thd_measure.syscfg
```

## 生成后检查

预期生成或引用：

- `ti_msp_dl_config.c`
- `ti_msp_dl_config.h`
- `device.opt`
- `device_linker.cmd`
- CMSIS/DriverLib 相关引用文件

检查点：

- `ADC12_0_INST` 指向期望 ADC 实例。
- ADC 输入 pin 与目标板一致。
- DMA channel ID 与代码一致。
- `TIMER_0_INST` 支持软件修改 load value。
- UART 中断名与启动文件中断向量一致。
