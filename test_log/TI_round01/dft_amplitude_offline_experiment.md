# DFT amplitude offline experiment

Branch: `research/mspm0-dft-amplitude-offline`

## Purpose

`data3.md` shows that the 2 MS/s realtime path is stable. THD repeatability is
good, but square-wave THD at 20 kHz and 50 kHz is about 1% lower than the
ideal H2-H5 value:

```text
ideal square H2-H5 THD = sqrt((1/3)^2 + (1/5)^2) = 38.87%
```

This experiment compares the current interpolated peak-bin amplitude estimator
with a fixed-frequency DFT amplitude estimator:

```text
Hn = sum((x[i] - mean) * window[i] * exp(-j * 2*pi*n*k1*i/N))
amp = 2 * abs(Hn) / sum(window)
```

The FFT is still used to estimate `k1`; the DFT estimator only changes H1-H5
amplitude extraction.

## Command

```powershell
python firmware_mspm0\tests\offline\thd_realtime_sampling_regression.py
```

## Synthetic result

```text
wave,freq,fs_old,old_peak_thd,fs_new,interp_thd,interp_err,dft_thd,dft_err,dft_h3,dft_h5
harmonic135,1000,64000.00,38.91,64000.00,38.92,+0.04,38.86,-0.01,0.333,0.200
harmonic135,10000,637500.00,35.03,640625.00,38.90,+0.03,38.87,-0.01,0.333,0.200
harmonic135,20000,1000000.00,38.26,1281250.00,38.90,+0.03,38.87,-0.01,0.333,0.200
harmonic135,50000,1000000.00,43.42,2000000.00,38.34,-0.54,38.85,-0.03,0.333,0.200
harmonic135,80000,1000000.00,34.29,2000000.00,38.53,-0.34,38.87,-0.01,0.333,0.200
harmonic135,100000,1000000.00,30.13,2000000.00,39.71,+0.83,38.80,-0.07,0.333,0.199
square,1000,64000.00,39.10,64000.00,39.10,+0.23,39.05,+0.18,0.334,0.202
square,10000,637500.00,35.05,640625.00,38.94,+0.07,38.87,-0.00,0.333,0.200
square,20000,1000000.00,38.55,1281250.00,38.94,+0.07,38.87,-0.00,0.333,0.200
square,50000,1000000.00,45.75,2000000.00,38.83,-0.04,39.34,+0.47,0.336,0.205
square,80000,1000000.00,35.56,2000000.00,39.84,+0.97,40.18,+1.31,0.335,0.203
square,100000,1000000.00,34.48,2000000.00,41.80,+2.93,40.84,+1.97,0.344,0.220
triangle,1000,64000.00,11.92,64000.00,11.94,+0.14,11.88,+0.07,0.111,0.040
triangle,10000,637500.00,10.75,640625.00,11.94,+0.13,11.88,+0.07,0.111,0.040
triangle,20000,1000000.00,11.71,1281250.00,11.94,+0.13,11.88,+0.07,0.111,0.040
triangle,50000,1000000.00,13.14,2000000.00,11.65,-0.16,11.83,+0.02,0.111,0.040
triangle,80000,1000000.00,10.15,2000000.00,11.76,-0.05,11.82,+0.01,0.111,0.040
triangle,100000,1000000.00,10.06,2000000.00,12.07,+0.26,11.80,-0.01,0.111,0.040
```

## Data3-matched square model

Using the measured `data3.md` final frequency and sample rate:

```text
set_f,board_thd,interp_model_at_board_f,dft_model_at_board_f,dft_minus_board
20000,37.93,39.73,38.79,+0.86
50000,37.86,39.74,38.79,+0.93
80000,38.68,38.91,38.90,+0.22
100000,38.75,38.97,38.83,+0.08
```

## Interpretation

- DFT amplitude extraction is excellent for known harmonic mixtures and triangle
  wave.
- It likely fixes the low THD bias at 20 kHz and 50 kHz square-wave tests.
- At higher square-wave frequencies, ideal hard-edge square waves contain
  stronger high-order harmonics, and fixed-frequency DFT is more sensitive to
  leakage from harmonics outside H1-H5. It is still close to the board data at
  80 kHz and 100 kHz when using measured frequency and sample rate.

## Recommendation

Firmware implementation in this branch now uses DFT amplitude extraction for
final H1-H5 amplitudes:

- FFT/interpolated peak is still used for robust detection and frequency
  estimate.
- Fixed-frequency DFT is used for final H1-H5 amplitudes.
- DFT recomputes windowed samples from the original ADC buffer after FFT,
  because CMSIS `arm_cfft_f32` overwrites the FFT input buffer in place.
- This avoids adding another 2048-float time-domain buffer, keeping RAM usage
  close to the previous version.

Board validation is still required because DFT adds about five 2048-point
sin/cos accumulation passes per measurement frame.
