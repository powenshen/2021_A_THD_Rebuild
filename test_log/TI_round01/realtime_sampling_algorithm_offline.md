# Realtime sampling and interpolated FFT offline test

Branch: `research/mspm0-realtime-sampling-algorithm`

## Firmware changes under test

- Estimate frame sample rate: `200 kS/s` -> `500 kS/s`.
- Measurement sample-rate clamp: `1 MS/s` -> `3 MS/s`.
- FFT amplitude extraction:
  - old: integer peak bin for H1, integer-multiple bin search for H2-H5.
  - new: log-parabolic interpolation around H1 peak, then fractional-bin
    harmonic centers for H2-H5.

## Offline command

```powershell
python firmware_mspm0\tests\offline\thd_realtime_sampling_regression.py
```

## Result

```text
wave,freq,fs_old,old_peak_thd,fs_new,new_interp_thd,new_err,h3,h5
harmonic135,1000,64000.00,38.91,64000.00,38.92,+0.04,0.333,0.200
harmonic135,10000,637500.00,35.03,640625.00,38.90,+0.03,0.333,0.200
harmonic135,20000,1000000.00,38.26,1281250.00,38.90,+0.03,0.333,0.200
harmonic135,50000,1000000.00,43.42,3000000.00,38.17,-0.70,0.326,0.198
harmonic135,80000,1000000.00,34.29,3000000.00,39.65,+0.78,0.340,0.204
harmonic135,100000,1000000.00,30.13,3000000.00,38.91,+0.04,0.335,0.199
square,1000,64000.00,39.10,64000.00,39.10,+0.23,0.334,0.202
square,10000,637500.00,35.05,640625.00,38.94,+0.07,0.334,0.200
square,20000,1000000.00,38.55,1281250.00,38.94,+0.07,0.334,0.200
square,50000,1000000.00,45.75,3000000.00,38.38,-0.49,0.327,0.200
square,80000,1000000.00,35.56,3000000.00,39.79,+0.92,0.340,0.204
square,100000,1000000.00,34.48,3000000.00,39.79,+0.92,0.339,0.208
triangle,1000,64000.00,11.92,64000.00,11.94,+0.14,0.111,0.040
triangle,10000,637500.00,10.75,640625.00,11.94,+0.13,0.111,0.040
triangle,20000,1000000.00,11.71,1281250.00,11.94,+0.13,0.111,0.040
triangle,50000,1000000.00,13.14,3000000.00,11.68,-0.13,0.109,0.040
triangle,80000,1000000.00,10.15,3000000.00,12.08,+0.27,0.113,0.041
triangle,100000,1000000.00,10.06,3000000.00,11.86,+0.05,0.112,0.040
```

## Interpretation

- The synthetic `1 + 3 + 5` harmonic mixture is close to theory across
  `1 kHz` to `100 kHz` after interpolation and `3 MS/s`.
- Triangle wave is also close across the full target range.
- Square wave improves strongly at `10 kHz` to `80 kHz`.
- Square wave at `100 kHz` improves from about `+2.9%` THD error at `2 MS/s`
  to about `+0.9%` at `3 MS/s` in the offline model. H5 is `500 kHz`, giving
  six samples per H5 period at `3 MS/s`.

Next hardware test should focus on whether the current timer-triggered ADC/DMA
path is stable at `3 MS/s`. If unstable, switch to the SDK `adc12_max_freq_dma`
style FIFO DMA path before trying `4 MS/s`.
