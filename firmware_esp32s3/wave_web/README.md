# ESP32-S3 Wave Web Output

ESP32-S3 is used only as a Wi-Fi display gateway.

## Wiring

```text
MSPM0 PA17 UART1_TX -> ESP32-S3 GPIO17 RX
MSPM0 PA18 UART1_RX <- ESP32-S3 GPIO18 TX
MSPM0 GND           <-> ESP32-S3 GND
```

UART settings: `38400 8N1`.

## Wi-Fi

```text
SSID: THD-Meter-S3
PASS: 12345678
URL : http://192.168.4.1
```

The page is blank before the first measurement result. Press `Measure` on the
page or send `X` to the MSPM0 log UART to start a measurement. After MSPM0
finishes, it sends one JSON line to ESP32-S3 and the page displays frequency,
THD, H1-H5 ratios, and one reconstructed waveform period.

## Arduino CLI

```powershell
cd D:\EContest\40_Projects\Training\2021_A_THD_Rebuild_21A1_STM32

& 'C:\Program Files\Arduino CLI\arduino-cli.exe' compile `
  --build-path .\.arduino_build\wave_web `
  --fqbn esp32:esp32:esp32s3 `
  .\firmware_esp32s3\wave_web

& 'C:\Program Files\Arduino CLI\arduino-cli.exe' upload `
  -p COM9 `
  --fqbn esp32:esp32:esp32s3 `
  --input-dir .\.arduino_build\wave_web
```
