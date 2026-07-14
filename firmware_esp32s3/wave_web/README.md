# ESP32-S3 Wave Web Output

ESP32-S3 is used only as a Wi-Fi display gateway.

## Wiring

```text
MSPM0 PA17 UART1_TX -> ESP32-S3 GPIO17 RX
MSPM0 PB7  UART1_RX <- ESP32-S3 GPIO18 TX
MSPM0 GND           <-> ESP32-S3 GND
```

On LP-MSPM0G3507, PB7 is directly available on BoosterPack pin 14, labelled
`SPI_POCI`. No J14 change is required.

UART settings: `38400 8N1`.

Do not connect ESP32-S3 GPIO18 to MSPM0 PA18. PA18 is sampled as the MSPM0
BSL invoke pin during reset, while a UART TX idles high; that connection makes
the MSPM0 enter ROM BSL instead of starting this application.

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
