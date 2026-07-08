# firmware_mspm0

MSPM0G3507 重构工程入口。

当前目录只保存第一阶段骨架，不包含可编译 TI 工程。后续应从 TI MSPM0 SDK 示例或 SysConfig 工程开始，逐步接入 `user/` 下的应用、算法、平台和输出模块。

## 目录约定

```text
ti_project/
  TI SysConfig、SDK 生成文件、启动文件、链接脚本和工程元数据。

user/app/
  测量流程和状态机。

user/algorithm/
  FFT、频率估计、谐波提取、THD 和窗函数。

user/drivers/
  外部芯片或模块驱动，例如 LCD、蓝牙、外置 ADC、Flash。

user/bsp/
  板级支持包，描述 PCB 硬件连接、引脚别名和控制路径。

user/platform/mspm0g3507/
  ADC、Timer、DMA、UART、GPIO 等 MSPM0G3507 平台适配。

user/output/
  串口、LCD、手机协议和结果格式化。

tests/offline/
  不依赖硬件的算法测试。
```

## 当前阶段

Phase 0：只建立骨架和文档，不迁移 STM32 固件代码，不生成 TI 工程。
