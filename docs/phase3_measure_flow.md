# Phase 3: command-triggered measurement flow

## Goal

Phase 3 moves the STM32 port from the Phase 2.5 fixed-rate loop to the measurement
organization used by `references/21A-1/21A/21A/empty.c`:

1. Wait for start byte `88` (`0x58`, ASCII `X`) on USART1.
2. Capture one frame at the estimate sample rate.
3. Use FFT peak bin to estimate the fundamental frequency.
4. Set TIM3 trigger sample rate from the estimated frequency.
5. Capture four measurement frames, calculate THD for each frame, and output the
   average THD plus normalized 2nd to 5th harmonic amplitudes.

This phase does not claim the full 100 kHz contest performance yet. It only
ports the 21A-1 measurement flow and makes the sampling rate adaptive.

## Implementation Notes

- `empty_stm32.c` now owns the 21A-1 style state machine:
  - idle after boot;
  - estimate frame;
  - four measurement frames;
  - final result and return to idle.
- `A21_OnUartRx()` only records the start request and re-arms one-byte UART
  reception. The main loop starts ADC/TIM work, so heavy HAL operations are not
  performed inside the UART interrupt.
- `data_addr.c` keeps the CMSIS-DSP FFT path from Phase 2.5. When
  `sample_rate_flag == 0`, `fft()` only estimates the fundamental. When
  `sample_rate_flag != 0`, it also searches harmonics 2 to 5.
- `stm32_port.c` reconfigures ADC1 channel 12 to `ADC_SAMPLETIME_1CYCLE_5`
  after CubeMX initialization. The `.ioc` and generated ADC init code are not
  edited.
- The initial estimate sample rate is `512000 Hz`. After estimation:

```text
target_fs = clamp(fundamental_hz * 64, 64000, 512000)
```

The actual TIM3 rate returned by `port_timer_get_sample_rate()` is passed back
to the FFT frequency calculation.

## Test Procedure

Build and flash from:

```powershell
cd D:\EContest\40_Projects\Training\2021_A_THD_Rebuild_21A1_STM32\firmware\cubemx_project_baseline
cmake --fresh --preset Debug
cmake --build --preset Debug
STM32_Programmer_CLI -c port=SWD -w build\Debug\cubemx_project.elf -v -rst
```

USART1 settings: `115200 8N1`.

In a normal text serial monitor, type uppercase `X`. In a HEX-send mode, send
`58`. Typing text `88` sends two ASCII bytes and will not start measurement.

Expected boot behavior:

- The board prints `STM32 phase3 ready`.
- It does not continuously capture or continuously print measurements.
- While idle, the LED toggles as a heartbeat. This is only a liveness check.
- Sending uppercase `X` in text mode, or byte `0x58` in HEX mode, starts
  exactly one measurement round.

Suggested signal tests:

| Input | Expected result |
| --- | --- |
| 1 kHz sine, 300 mVpp or 600 mVpp | Estimate near 1 kHz; final sample rate near 64 kS/s; THD similar to Phase 2.5. |
| 1 kHz square | `h3` near `0.333`, `h5` near `0.200`, THD near `38.9%`. |
| 1 kHz triangle | `h3` near `0.111`, `h5` near `0.040`, THD near `11.8%`. |
| 10 kHz sine | Estimate and four-frame measurement complete; final sample rate near 512 kS/s. |
| 50 kHz sine | Used for flow stability only; THD precision is not a Phase 3 pass condition. |

Each started measurement should print one `estimate` line, four `measure` lines,
and one `final` line.

## Known Limits

- The previously recorded pure sine THD offset is intentionally not fixed in
  this phase.
- STM32F103 single ADC, front-end bandwidth, ADC input drive, and 12-bit noise
  floor may limit high-frequency and low-amplitude performance.
- For a 100 kHz fundamental, the 5th harmonic is 500 kHz. Phase 3 can exercise
  the adaptive flow, but meeting the full 100 kHz THD target still requires
  hardware and sampling validation.
- Do not commit Phase 3 until the build and board behavior above are verified.
