# MSPM0G3507 工具链安装方案

## 必装软件

推荐安装 TI 官方工具链：

- TI Code Composer Studio：`21.0.0`
- TI MSPM0 SDK：`2.10.00.04`
- TI SysConfig：`1.28.0.4712`
- XDS110 Debug Probe 驱动：通常随 CCS 安装

推荐安装路径：

```text
C:\ti\ccs
C:\ti\mspm0_sdk_2_10_00_04
C:\ti\sysconfig_1.28.0
```

## 安装顺序

1. 安装 Code Composer Studio。
2. 安装 MSPM0 SDK。
3. 安装 SysConfig 独立版本。
4. 插入 LP-MSPM0G3507 或目标板，确认 XDS110 驱动正常。
5. 在 CCS 中导入一个 MSPM0G3507 SDK 示例，确认能编译和连接调试器。

## 当前安装状态

已下载的安装包位于：

```text
D:\EContest\10_References\Downloads\CCS_21.0.0.00014_win.zip
D:\EContest\10_References\Downloads\mspm0_sdk_2_10_00_04.exe
D:\EContest\10_References\Downloads\sysconfig-1.28.0_4712-setup.exe
```

已完成：

```text
C:\ti\mspm0_sdk_2_10_00_04
C:\ti\sysconfig_1.28.0
C:\ti\ccs_21_installer\CCS_21.0.0.00014_win
C:\ti\ccs\ccs
C:\ti\ccs2100\ccs
```

已验证：

```powershell
& 'C:\ti\sysconfig_1.28.0\sysconfig_cli.bat' --version
& 'C:\ti\ccs\ccs\tools\compiler\ti-cgt-armllvm_5.1.1.LTS\bin\tiarmclang.exe' --version
```

输出：

```text
1.28.0+4712
TI Arm Clang Compiler 5.1.1.LTS
```

仓库提供检查脚本：

```powershell
powershell -ExecutionPolicy Bypass -File .\firmware_mspm0\tools\check_ti_toolchain.ps1
```

当前检查结果摘要：

```text
[OK] SysConfig
[OK] TI Arm Clang
[OK] MSPM0 SDK root
[OK] DSLite.exe / Debug Server
[OK] FlashMSPM0.dll
[pending] XDS110 Windows 驱动注册状态，需要插板后确认
```

CCS 状态：

- `tiarmclang.exe` 已找到并验证。
- `DSLite.exe`、Debug Server 和 `FlashMSPM0.dll` 已找到。
- XDS110 Windows 驱动是否已注册，需要插入调试器/开发板后在设备管理器中确认。
- `ccs_setup_21.0.0.00014.exe` 后台进程仍在运行，普通权限无法结束。
- 后续需要用户从任务管理器结束残留安装器，或直接运行 `C:\ti\ccs_21_installer\CCS_21.0.0.00014_win\ccs_setup_21.0.0.00014.exe` 完成图形安装，并确认选择 MSPM0、TI Arm Clang、Debug Server/XDS110 相关组件。

MSPM0 SDK 状态：

- 安装器已启动，实际安装路径为 `C:\ti\mspm0_sdk_2_10_00_04`。
- `examples\nortos\LP_MSPM0G3507` 一级目录已经可见。
- `adc12_max_freq_dma\ticlang` 已确认存在 `projectspec`、`device_linker.cmd` 和 `makefile`。

## 安装后验证

在 PowerShell 中检查安装目录：

```powershell
Get-ChildItem C:\ti
```

检查 SysConfig 命令行工具：

```powershell
Get-Command sysconfig_cli.bat -ErrorAction SilentlyContinue
```

检查 TI Arm Clang：

```powershell
Get-Command tiarmclang -ErrorAction SilentlyContinue
```

如果 PATH 未配置，可以直接搜索：

```powershell
Get-ChildItem C:\ti -Recurse -Filter tiarmclang.exe -ErrorAction SilentlyContinue
Get-ChildItem C:\ti -Recurse -Filter dslite.bat -ErrorAction SilentlyContinue
```

也可以运行仓库中的检查脚本：

```powershell
powershell -ExecutionPolicy Bypass -File .\firmware_mspm0\tools\check_ti_toolchain.ps1
```

如果命令不在 PATH，先找到实际安装路径，再临时加入环境变量。例如：

```powershell
$env:Path += ";C:\ti\sysconfig_1.28.0"
$env:Path += ";C:\ti\ccs\tools\compiler\ti-cgt-armllvm_<实际版本>\bin"
```

实际版本目录以本机安装结果为准。

## CCS 工程建议

第一版建议从 MSPM0 SDK 官方示例开始，而不是手写启动文件或链接脚本。

当前 SDK 根目录：

```text
C:\ti\mspm0_sdk_2_10_00_04
```

优先选择接近目标外设的示例：

- `examples\nortos\LP_MSPM0G3507\driverlib\empty`：验证启动、时钟和最小工程。
- `examples\nortos\LP_MSPM0G3507\driverlib\uart_echo_interrupts_standby`：建立日志和命令入口。
- `examples\nortos\LP_MSPM0G3507\driverlib\uart_rx_multibyte_fifo_dma_interrupts`：参考 UART DMA 接收。
- `examples\nortos\LP_MSPM0G3507\driverlib\adc12_triggered_by_timer_event`：参考 Timer 触发 ADC。
- `examples\nortos\LP_MSPM0G3507\driverlib\adc12_max_freq_dma`：参考高速 ADC + DMA 主链路。
- `examples\nortos\LP_MSPM0G3507\cmsis_dsp\cmsis_dsp_fft_q15`：参考 CMSIS-DSP 接入方式。

## 与 STM32 工程的区别

- STM32 的 CubeMX `.ioc` 不适用于 TI。
- TI 项目使用 SysConfig `.syscfg` 管理引脚、时钟和外设配置。
- STM32 HAL 替换为 TI DriverLib 或 TI Drivers。
- STM32 `Core/Drivers` 替换为 MSPM0 SDK 生成文件和 DriverLib。
- 当前 STM32 CMake 架构不作为 MSPM0 第一版工程约束。

## 当前环境记录

本机此前检查结果：

- 已安装并验证 SysConfig CLI。
- 已安装 MSPM0 SDK，实际路径为 `C:\ti\mspm0_sdk_2_10_00_04`。
- 已解压 CCS 离线安装包到 `C:\ti\ccs_21_installer`。
- CCS 图形/组件安装尚未完全确认，尚未找到 `tiarmclang`。
- 已发现 `arm-none-eabi-gcc`，但 MSPM0 第一版仍推荐使用 TI 官方 CCS/MSPM0 SDK 路线。

## 暂不自动安装的原因

当前阶段不自动下载或安装 TI 软件：

- TI 下载通常需要浏览器确认和出口合规流程。
- CCS 和 MSPM0 SDK 安装包体积较大。
- Windows 安装过程可能需要管理员权限和图形界面确认。

安装完成后，再将实际路径记录到本文档，并开始 Phase 1 最小工程。
