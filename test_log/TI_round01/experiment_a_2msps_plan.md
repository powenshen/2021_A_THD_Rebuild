# Experiment A: 2 MS/s realtime sampling validation

Branch: `research/mspm0-realtime-sampling-algorithm`

## Purpose

`data2.md` showed that the 3 MS/s target was not trustworthy with the current
timer-triggered MEM0 DMA path. From 50 kHz upward, `final_f / set_f` was about
`1.48`, which implies the effective ADC sample rate was about 2 MS/s while the
software interpreted the data as about 2.9 MS/s.

This experiment rolls the measurement clamp back to 2 MS/s and checks whether
the measurement frequency becomes self-consistent again.

## Firmware setting

- Estimate sample rate: `500 kS/s`
- Measurement max sample rate: `2 MS/s`
- FFT algorithm: fractional-bin interpolation kept enabled

## Build

```powershell
cd D:\EContest\40_Projects\Training\2021_A_THD_Rebuild_21A1_STM32\firmware_mspm0\ti_project\ticlang
& 'C:\ti\ccs\ccs\utils\bin\gmake.exe' clean
& 'C:\ti\ccs\ccs\utils\bin\gmake.exe'
```

Flash with CCS 21.0.0 as before.

## Test set

Use square wave first, 600 mVpp, 1.65 V offset.

Recommended frequencies:

- 20 kHz
- 50 kHz
- 80 kHz
- 100 kHz

Run each point at least 3 times.

## Expected pass condition

For each run:

- `estimate f` should be close to the signal-generator frequency.
- `final f` should also be close to the signal-generator frequency.
- `final_f / estimate_f` should be near `1.0`, not near `1.48`.
- `fs` should be at or below `2000000 Hz`.

Expected THD trend for square wave:

- 20 kHz: close to 38.9%.
- 50 kHz: close to 38.9%.
- 80 kHz: may have about 1% error.
- 100 kHz: may still be high by several percent at 2 MS/s, because H5 is
  500 kHz and only has four samples per period.

If frequency consistency passes at 2 MS/s, the next step is a separate FIFO DMA
branch for 3-4 MS/s.

