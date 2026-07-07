# Phase 2.5 CMSIS-DSP 引入记录

## 目标

在进入 Phase 3 的首次估频和采样率调整之前，先把 Phase 2 临时 Goertzel/bin-search 算法替换为 21A-1 参考工程同类的 CMSIS-DSP FFT 流程。

本阶段只替换算法内核，不改变 Phase 2 已验证的 STM32 采样、DMA、TIM3、USART1 日志主循环。

## DSP 来源

CMSIS-DSP 最小源码集复制自：

```text
C:\Users\powen\STM32Cube\Repository\STM32Cube_FW_F1_V1.8.7\Drivers\CMSIS\DSP
```

该目录属于 STM32Cube_FW_F1_V1.8.7 随包 CMSIS 组件，`arm_math.h` 标记为 CMSIS DSP V1.5.3，许可证为 Apache-2.0。

复制到工程内：

```text
firmware/cubemx_project_baseline/Drivers/CMSIS/DSP/
```

这样工程不依赖本机绝对路径，后续换电脑或提交归档时更容易复现。

## 当前引入文件

```text
Include/arm_math.h
Include/arm_common_tables.h
Include/arm_const_structs.h
Source/CommonTables/arm_common_tables.c
Source/CommonTables/arm_const_structs.c
Source/TransformFunctions/arm_cfft_f32.c
Source/TransformFunctions/arm_cfft_radix8_f32.c
Source/TransformFunctions/arm_bitreversal2.S
Source/ComplexMathFunctions/arm_cmplx_mag_f32.c
Source/StatisticsFunctions/arm_max_f32.c
```

`arm_cfft_f32.c` 依赖 `arm_bitreversal_32`，该符号由 `arm_bitreversal2.S` 提供，所以汇编文件必须一起编译。
`arm_cfft_f32.c` 还依赖 `arm_radix8_butterfly_f32`，该符号由 `arm_cfft_radix8_f32.c` 提供。

## CMake 接入

在 `firmware/cubemx_project_baseline/CMakeLists.txt` 中新增 `cmsis_dsp` object library，并定义：

```cmake
ARM_MATH_CM3
```

STM32F103VET6 是 Cortex-M3，无 FPU，因此不定义 `ARM_MATH_CM4`、`ARM_MATH_CM7` 或硬浮点相关宏。

## 算法变化

`firmware/User/21a1_port/data_addr.c` 保留原有外部接口：

```c
void fft(void);
void THD_calculation(void);
```

内部从 Phase 2 的 Goertzel/bin-search 改为 CMSIS-DSP FFT：

1. 计算 ADC 均值并去直流。
2. 乘以 `hanning_2048`。
3. 构造 2048 点复数输入，虚部为 0。
4. 调用 `arm_cfft_f32(&arm_cfft_sR_f32_len2048, ...)`。
5. 调用 `arm_cmplx_mag_f32()` 得到幅值谱。
6. 对幅值谱做与 21A-1 类似的归一化。
7. 在半谱范围内找基波最大峰。
8. 在 2 到 5 次谐波目标 bin 附近 +/-10 bin 内找最大峰。
9. 用 `sqrt(U2^2 + U3^2 + U4^2 + U5^2) / U1` 计算 THD。

相对 21A-1 的小差异：

- 对谐波搜索增加了边界保护，避免 `fundamental_bin * n - 10` 下溢或超过半谱。
- 基波搜索从 bin 1 到 Nyquist 前一 bin，不使用 Phase 2 固定 1 kHz 搜索窗口。
- FFT 工作缓冲改为静态全局数组，避免 Cortex-M3 栈空间不足。

## 验证要求

本阶段不在沙箱中执行 CMake 构建。由用户在本机执行构建、烧录和串口测试。

只有 Phase 2.5 通过测试后再提交 Git；若结果明显退化，优先回看 CMSIS-DSP 接入、FFT 缩放和频谱泄漏，不急于进入 Phase 3。

## 首轮测试记录

测试数据保存于：

```text
test_log/phase_2.5/data.md
```

首轮结论：

- 1 kHz 方波结果与理论值高度吻合：`h3` 约 `0.333`，`h5` 约 `0.200`，THD 约 `38.85%`。
- 1 kHz 三角波结果与理论值高度吻合：`h3` 约 `0.111`，`h5` 约 `0.040`，THD 约 `11.79%`。
- 1 kHz 正弦波 THD 明显高于 Phase 2 Goertzel 版本：600 mVpp 时约 `0.75%`，300 mVpp 时约 `1.43%`。

正弦波偏大的初步判断：

- 600 mVpp 时 `amp` 约 `191.6 adc`，`h2/h3` 约 `0.005`，对应绝对杂散幅值约 `0.96 adc`。
- 300 mVpp 时 `amp` 约 `95.7 adc`，`h2/h3` 约 `0.010`，对应绝对杂散幅值仍约 `0.96 adc`。
- 因此该 THD 偏大更像固定噪声/杂散底被谐波搜索窗口选中，而不是 THD 公式或 FFT 缩放错误。
- Phase 2.5 当前按 21A-1 思路在谐波目标 bin 附近 `+/-10 bin` 搜最大值；对方波和三角波强谐波有效，但对低失真正弦会捡到窗口内最大噪声峰。

暂不修改算法。后续进入下一轮优化前，建议先在串口日志中增加 `h2bin` 到 `h5bin`，确认正弦输入下谐波峰值 bin 是否在搜索窗口内跳动；若跳动，再评估缩小搜索窗口、增加噪声门限，或改为目标 bin 附近能量估计。
