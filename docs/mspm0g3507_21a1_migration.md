# 21A-1 到 MSPM0G3507 迁移设计

## 目标

在 `firmware_mspm0` 中重构 2021 电赛 A 题“信号失真度测量装置”的 MSPM0G3507 版本。第一版尽量复用 `references/21A-1` 的成熟测量流程和算法思想，但按照当前固件架构拆分模块，避免继续使用 `all.h` 式全局混合结构。

目标板 ADC、UART、显示/通信引脚尚未最终确认；当前先按 `21A-1` 引脚编订 `thd_measure.syscfg`，作为第一版上板验证基准。若目标板接线不同，后续只改 SysConfig 和板级文档，不改算法层。

## 21A-1 文件迁移关系

| 21A-1 文件 | 当前职责 | MSPM0 重构去向 |
| --- | --- | --- |
| `empty.c` | `main`、SysConfig 初始化、DMA 地址设置、ADC 中断、UART 命令入口、测量轮次控制 | 拆到 `user/app` 和 `user/platform/mspm0g3507`。测量状态机保留，DriverLib 操作下沉到平台层 |
| `data_addr.c` | 去直流、Hanning 窗、CMSIS FFT、基波搜索、谐波搜索、THD 计算 | 迁移到 `user/algorithm`，改成纯算法接口，不包含 DriverLib、UART、SysConfig 头文件 |
| `window.c/.h` | 2048 点 Hanning 窗表 | 直接迁移到 `user/algorithm` |
| `uart.c/.h` | 手机浮点数编码、串口屏字符串、波形发送和重建 | 拆到 `user/output`，底层发送统一走 `platform_uart_write` |
| `all.h` | 聚合所有 TI、CMSIS、算法、输出头文件和全局变量声明 | 不整体迁移。改为小头文件按模块暴露接口 |
| `empty.syscfg` | ADC0 + DMA、TIMA0 触发、UART0/1、CMSIS 生成配置 | 已按 SDK 2.10 / SysConfig 1.28 重新编订为 `firmware_mspm0/ti_project/syscfg/thd_measure.syscfg` |

## 推荐模块划分

```text
firmware_mspm0/
  ti_project/
    syscfg/       # thd_measure.syscfg，当前按 21A-1 引脚编订
    generated/    # ti_msp_dl_config.c/.h、device.opt 等生成物
    linker/       # SDK/生成链接脚本
    startup/      # SDK/生成启动文件
  user/
    app/          # 测量状态机
    algorithm/    # FFT、频率、谐波、THD、窗函数
    platform/mspm0g3507/
                  # ADC/Timer/DMA/UART/GPIO DriverLib 适配
    output/       # 串口日志、LCD/蓝牙/串口屏协议
    bsp/          # 目标板引脚别名、外设连接、增益控制
    drivers/      # 外部屏幕、蓝牙、Flash 等器件驱动
  tests/offline/  # PC 端算法测试
```

依赖方向：

```text
app -> platform
app -> algorithm
app -> output
app -> bsp
output -> platform / drivers
bsp -> platform
drivers -> platform
algorithm -> no MCU dependency
```

## 测量流程迁移

保留 `21A-1` 的组织方式：

1. 上电后只初始化 SysConfig、平台层和 UART 接收，不自动连续测量。
2. 日志/命令 UART 收到字节 `88`，即字符 `X`，启动一轮测量。
3. 第一帧使用初始采样率估计基频，只找基波，不输出最终 THD。
4. 根据基频调整 Timer load value，使后续采样率适合当前输入。
5. 后续采集 4 帧有效数据，每帧计算 THD。
6. 若 THD 明显异常，可沿用 21A-1 的无效帧重采思想，但阈值后续需要用实测数据校准。
7. 4 帧结果求平均，输出 THD、基频、采样率、基波幅值、H2-H5 归一化幅值和一周期波形/重建波形。

## 算法接口方向

`algorithm` 层不依赖 MCU。建议第一版提供以下概念接口，具体命名实现时再统一：

```c
typedef struct {
    float sample_rate_hz;
    uint16_t sample_count;
} thd_calc_config_t;

typedef struct {
    float fundamental_hz;
    uint16_t fundamental_bin;
    float fundamental_amp;
    float harmonic_ratio[4];
    float thd;
    bool valid;
} thd_calc_result_t;
```

核心处理步骤：

- 对 ADC 采样去直流。
- 乘 2048 点 Hanning 窗。
- 使用 CMSIS-DSP FFT。
- 找基波峰值。
- 在 2 到 5 次谐波理论 bin 附近搜索局部峰值。
- 计算 `sqrt(U2^2 + U3^2 + U4^2 + U5^2) / U1`。

后续可从 `research/thd-error-reduction` 参考 lobe energy 修正，但第一版先保持接近 21A-1 的流程，降低迁移风险。

## 平台层职责

`platform/mspm0g3507` 是唯一允许直接包含 TI DriverLib 和 `ti_msp_dl_config.h` 的用户层。

建议平台层能力：

- 初始化 UART 接收中断。
- 启动/停止 ADC DMA 采样。
- 设置 Timer 触发采样率。
- 在 ADC DMA 完成中断中通知 `app`。
- 在 UART RX 中断中通知 `app`。
- 提供阻塞或非阻塞 UART 发送接口。

禁止事项：

- 平台层不计算 THD。
- 平台层不决定测几帧。
- 平台层不格式化 LCD 或手机协议。

## 输出层职责

`output` 层只消费统一测量结果，不重新读 ADC 缓冲，不重新计算算法。

第一版输出优先级：

1. UART 文本日志：便于调试和记录。
2. 串口屏/蓝牙二进制或文本协议：复用 `uart.c` 的格式思想。
3. LCD 显示：等目标硬件连接确认后接入 `drivers` 和 `bsp`。

## 工程基底

MSPM0 第一版不使用 STM32 CMake。推荐从 SDK 示例复制工程结构：

- `adc12_max_freq_dma/ticlang`：参考 makefile、DMA、最高速 ADC 采样。
- `adc12_triggered_by_timer_event`：参考 Timer event 触发 ADC。
- `cmsis_dsp_fft_q15`：参考 CMSIS-DSP 接入方式。

正式工程仍需要把启动文件、链接脚本和生成文件保留在 `ti_project` 下，不在用户层手写替代。
