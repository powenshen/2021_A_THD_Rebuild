# MSPM0 与 ESP32-S3 UART 传输约定

## 连接参数

```text
MSPM0 PA17 / UART1_TX -> ESP32-S3 GPIO17 / RX
MSPM0 PB7  / UART1_RX <- ESP32-S3 GPIO18 / TX
MSPM0 GND             <-> ESP32-S3 GND
```

LP-MSPM0G3507 的 PB7 直接位于 BoosterPack pin 14，板上功能标签为
`SPI_POCI`，不需要调整 J14。把 ESP32-S3 GPIO18 直接接到该针脚。

禁止把 ESP32-S3 GPIO18 接到 MSPM0 PA18。PA18 在 MSPM0 复位期间是 BSL
Invoke 采样脚，而 UART TX 空闲态为高电平；两者相连会使 MSPM0 进入 ROM BSL，
表现为应用无 ready 日志、reset 后不运行且不响应 `X`。

串口格式为 `38400 8N1`。ESP32-S3 发送单字节 `X` 请求一次测量，MSPM0
完成后返回一行以换行符结束的 JSON。

成功帧示例：

```json
{"seq":1,"freq":1000,"vpp":1200,"thd_x100":123,"harm":[1000,10,5,2,1],"wave":[...]}
```

失败帧示例：

```json
{"seq":2,"error":"insufficient_valid_frames"}
```

`seq` 在成功帧和失败帧之间统一递增。ESP32-S3 在启动新测量时清除缓存帧，
网页只渲染序号发生变化的新帧，避免把上一次测量结果误认为本次结果。

## 内存决定

当前 TI 生成的链接脚本只保留 512 字节栈。JSON 帧缓冲区为 768 字节，日志
格式化缓冲区为 256 字节，因此两者必须位于静态存储区，不能作为函数局部数组。
这些接口只在主循环测量输出路径调用，不从中断上下文调用，所以共享静态缓冲区
不需要并发保护。

## 测量超时

一次测量需要累计 4 个有效帧。如果连续处理 32 个测量帧后仍不满足要求，MSPM0
停止本轮测量并发送 `insufficient_valid_frames`，避免 ESP32-S3 和网页无限等待。

## 上板验证顺序

1. ESP32-S3 USB 串口出现 `Start requested, sent X to MSPM0 UART1`。
2. MSPM0 UART0 出现 `[21a1-mspm0] start measurement`。
3. MSPM0 UART0 出现 `final` 或 `measurement failed`。
4. ESP32-S3 USB 串口出现以 `RX frame:` 开头的完整 JSON。
5. 浏览器页面显示新结果或明确的测量失败原因。
