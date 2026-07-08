# Phase 5 Bluetooth, Mobile App, and LCD Output

## Scope

This phase adds the output layer for:

- HC-05 Bluetooth SPP command/result communication.
- A minimal Android Bluetooth monitor app.
- Serial LCD/HMI text and waveform frames compatible with the reused `uart.c` protocol style from `21A-1`.

The currently connected LCD is the FSMC parallel LCD used by the legacy clock
project, so the active board display path is documented in
`docs/phase5_fsmc_lcd_display.md`. UART serial-screen output remains available
behind compile-time switches, but is disabled by default.

Accuracy, stability, and measurement-time tuning are intentionally deferred until all functional surfaces are present.

## Current UART Reality

The CubeMX baseline currently generates only `USART1` at `115200 8N1`.

`21A-1` used two UARTs:

- UART0, `115200`, Bluetooth/mobile command and numeric result.
- UART1, `38400`, serial screen.

Because this STM32 project must not modify or fabricate `.ioc`, this phase keeps the port abstraction:

- `port_uart0_write_byte()` is the command/log/mobile side.
- `port_uart1_write_byte()` is the LCD side.
- If `huart1 == NULL`, LCD output falls back to USART1.

This means a one-UART board can functionally test Bluetooth and LCD frames, but a real final build should prefer separate UART wiring if both HC-05 and LCD are installed.

## Firmware Output

Measurement still starts with byte `0x58`, ASCII `X`, decimal `88`.

After a final result, firmware now outputs:

1. Human-readable debug log, unchanged from earlier phases.
2. Mobile text frame:

```text
$A21,f,fs,amp,h2,h3,h4,h5,thd_percent
```

Example:

```text
$A21,100000.08,99173.56,480.952,0.019,0.347,0.041,0.182,39.37
```

3. Optional legacy 21A-1-style binary frame using seven `SendNumF32()` values:

```text
h2, h3, h4, h5, THD_percent, fundamental_magnitude, sample_rate_hz
```

This is disabled by default with `A21_ENABLE_PHONE_BINARY=0` because the original 35-byte payload has no frame header and cannot be reliably separated from LCD binary frames on a shared USART.

4. LCD text fields using reused `sendstring()` IDs:

| ID | Meaning |
| --- | --- |
| 10 | Valid/status flag, currently `"1"` |
| 11 | H2 normalized amplitude |
| 12 | H3 normalized amplitude |
| 13 | H4 normalized amplitude |
| 14 | H5 normalized amplitude |
| 20 | THD percent |
| 21 | Fundamental frequency |
| 22 | Actual sample rate |
| 23 | Fundamental magnitude in ADC units |

5. LCD waveform points using reused `sendwave()`.

The waveform is reconstructed from normalized H2 to H5 and a unit fundamental, matching the reference project style. It is intended for visual display, not as a precision waveform export.

## Android App

Source path:

```text
mobile/android_thd_monitor
```

The app is a minimal Android Classic Bluetooth SPP client:

- Lists paired Bluetooth devices.
- Connects to HC-05 using the standard SPP UUID.
- Sends `X` to start one measurement.
- Reads the serial stream and only parses lines starting with `$A21,`.
- Displays frequency, sample rate, amplitude, THD, and H2 to H5.

Pair HC-05 in Android system Bluetooth settings first, then open the app.

## Suggested Wiring

Single-UART bring-up:

- STM32 USART1 TX -> HC-05 RX and/or LCD RX.
- STM32 USART1 RX <- HC-05 TX.
- Common GND.
- HC-05 baud rate should be `115200`.

If the LCD is a 38400-baud serial screen and cannot be reconfigured to 115200, it needs a second UART. Do not edit `.ioc` manually; regenerate CubeMX and then map `huart1` in `Stm32PortConfig`.

## Test Plan

Firmware build and flash are still performed by the user:

```powershell
cd D:\EContest\40_Projects\Training\2021_A_THD_Rebuild_21A1_STM32\firmware\cubemx_project_baseline
cmake --fresh --preset Debug
cmake --build --preset Debug
STM32_Programmer_CLI -c port=SWD -w build\Debug\cubemx_project.elf -v -rst
```

Bluetooth/mobile test:

1. Pair HC-05 with Android.
2. Open `THD Monitor`.
3. Select HC-05 and connect.
4. Press `Measure`.
5. Expect one `$A21` result after the firmware measurement completes.

LCD test:

1. Confirm LCD serial baud matches the active UART.
2. Trigger one measurement.
3. Expect text fields 10, 11 to 14, 20 to 23 to update.
4. Expect waveform component 9 to receive 1024 points.

## Known Limitations

- One USART cannot cleanly support debug text, old headerless phone binary, and LCD binary frames at the same time. The new `$A21` text frame is the robust shared-port path.
- The Android project has no Gradle wrapper committed; open it in Android Studio or build with a local Gradle installation.
- LCD component IDs follow the reference code and may need adjustment to match the final screen project.
- The screen waveform is reconstructed from harmonics, not the raw ADC sequence.
