# MSPM0G3507 TI 工程候选

本目录是 `21A-1` 迁移到 MSPM0G3507 的第一版 TI 工程骨架。

## 内容

```text
thd_measure.c          # main 入口
syscfg/thd_measure.syscfg
generated/             # SysConfig CLI 生成文件
ticlang/makefile       # TI Arm Clang 命令行构建入口
```

`syscfg/thd_measure.syscfg` 的引脚照搬 `references/21A-1`：

- ADC0 input：PA27
- UART0：TX PA10，RX PA11，115200
- UART1：TX PA17，RX PB7，38400（PB7 位于 BoosterPack pin 14，避开 PA18）
- TIMER：TIMA0
- DMA：DMA_CH0
- SWD：PA19/PA20

## 生成配置文件

```powershell
cd D:\EContest\40_Projects\Training\2021_A_THD_Rebuild_21A1_STM32
& 'C:\ti\sysconfig_1.28.0\sysconfig_cli.bat' `
  --compiler ticlang `
  --product 'C:\ti\mspm0_sdk_2_10_00_04\.metadata\product.json' `
  --output firmware_mspm0\ti_project\generated `
  firmware_mspm0\ti_project\syscfg\thd_measure.syscfg
```

## 编译命令

编译由用户在本机执行：

```powershell
cd D:\EContest\40_Projects\Training\2021_A_THD_Rebuild_21A1_STM32\firmware_mspm0\ti_project\ticlang
gmake
```

如果 `gmake` 不在 PATH，可使用 CCS 自带 make 或在 CCS 终端中执行。

## 运行方式

- 打开 UART0，115200 8N1。
- 上电后应看到 ready 日志。
- 发送字符 `X` 启动一次测量。
- 被测信号接 PA27。
