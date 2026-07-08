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
- The initial estimate sample rate is `750000 Hz`. After estimation:

```text
target_fs = clamp(fundamental_hz * 64, 64000, 750000)
```

The actual TIM3 rate returned by `port_timer_get_sample_rate()` is passed back
to the FFT frequency calculation.

This is an exploratory high-frequency setting for the research branch. With the
current 72 MHz clock tree, the ADC clock remains 12 MHz, and ADC1 channel 12 is
reconfigured to the shortest sampling time in user code. The expected effective
upper region for complete 2nd to 5th harmonic THD is therefore around:

```text
nyquist = fs / 2
complete 5th harmonic condition: fundamental_hz * 5 < nyquist
at fs ~= 750 kS/s: fundamental_hz < 75 kHz
```

The UART log now prints:

```text
hmax=<n> valid=full|partial
```

`hmax` is the highest harmonic order below Nyquist according to the measured
fundamental and actual timer sample rate. `valid=full` means `hmax >= 5`, so the
reported THD includes harmonics 2 to 5. `valid=partial` means at least one of
the required harmonics is outside the directly observable band; in that case the
THD number is useful as a partial diagnostic only, not as a complete contest THD
result.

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
| 10 kHz sine | Estimate and four-frame measurement complete; final sample rate near 640 kS/s. |
| 50 kHz square | `valid=full`; `h3` and `h5` should still be close to square-wave theory. |
| 60 kHz square | `valid=full`; `h3` should be close to `0.333`, `h5` may show more edge/front-end error. |
| 70 kHz square | `valid=full` is expected; judge by repeatability and harmonic trend. |
| 75 kHz square | Boundary case; expect `hmax` near `5`, and judge mainly by repeatability. |
| 80 kHz square | Expected `valid=partial` or unstable boundary behavior; complete THD should not be claimed. |

Each started measurement should print one `estimate` line, four `measure` lines,
and one `final` line.

## THD Accuracy Judgment

Use these checks before treating a THD number as accurate:

1. The final line must show `valid=full`. If it shows `valid=partial`, the 2nd to
   5th harmonic set is incomplete because one or more harmonic bins exceed
   Nyquist.
2. The actual logged `fs` should be stable across repeated measurements at the
   same input frequency.
3. The estimated `f` should match the signal generator within the FFT bin
   resolution:

```text
bin_resolution = fs / 2048
acceptable frequency quantization error is roughly within one bin
```

4. For square-wave validation, compare normalized harmonics against theory:

```text
h3 ~= 1/3 = 0.333
h5 ~= 1/5 = 0.200
THD(2..5 only) ~= sqrt((1/3)^2 + (1/5)^2) = 38.87%
```

5. For triangle-wave validation, compare:

```text
h3 ~= 1/9 = 0.111
h5 ~= 1/25 = 0.040
THD(2..5 only) ~= sqrt((1/9)^2 + (1/25)^2) = 11.81%
```

6. Pure sine is not a sufficient proof of high-frequency THD accuracy. The
   current algorithm searches around harmonic bins and may pick noise or
   front-end spurs as small harmonics. Use sine mainly to check frequency
   estimation, amplitude trend, clipping, and noise floor.

## Known Limits

- The previously recorded pure sine THD offset is intentionally not fixed in
  this phase.
- STM32F103 single ADC, front-end bandwidth, ADC input drive, and 12-bit noise
  floor may limit high-frequency and low-amplitude performance.
- For a 100 kHz fundamental, the 5th harmonic is 500 kHz. Phase 3 can exercise
  the adaptive flow, but meeting the full 100 kHz THD target still requires
  hardware and sampling validation.
- At the 750 kS/s research setting, 75 kHz is the theoretical boundary for full
  2nd to 5th harmonic THD. Results above that frequency must be treated as
  partial unless a different sampling architecture is introduced.
- Do not commit Phase 3 until the build and board behavior above are verified.
