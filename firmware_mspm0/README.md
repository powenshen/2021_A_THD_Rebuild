# firmware_mspm0

MSPM0G3507 重构工程入口。

当前目录保存 MSPM0G3507 重构骨架和第一版 TI 工程候选。SysConfig 当前按 `references/21A-1` 引脚编订；若目标板接线不同，后续只改 SysConfig 和板级文档。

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

Phase 1 candidate：迁移 `references/21A-1` 核心测量流程和算法，按 reference 引脚编订 SysConfig，生成 TI 配置文件并建立 `ticlang` 工程骨架；不迁移 STM32 固件代码。

相关文档：

- `docs/mspm0g3507_21a1_migration.md`
- `docs/mspm0g3507_sysconfig_guide.md`
- `ti_project/syscfg/board_pin_template.md`
