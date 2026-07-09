# TI round01 offline algorithm analysis

Input log: `test_log/TI_round01/data.md`

## Observation

The first board test used square wave input, 600 mVpp, 1.65 V offset.

Measured results are very repeatable at each frequency, which means the ADC,
DMA, timer trigger and UART output path are basically stable. However, the
mean value has a frequency-dependent bias from the ideal square-wave result.

Ideal square wave harmonic ratios:

- H3/H1 = 1 / 3 = 0.3333
- H5/H1 = 1 / 5 = 0.2000
- THD from H2 to H5 = sqrt((1/3)^2 + (1/5)^2) = 38.87%

Board data summary:

| Input | THD range | Main observation |
| --- | ---: | --- |
| 1 kHz | 41.91% - 42.00% | Stable, high bias |
| 10 kHz | 39.00% - 39.09% | Stable, close |
| 20 kHz | 38.67% - 38.98% | Close |
| 50 kHz | 38.10% - 38.47% | Close |
| 80 kHz | 38.09% - 38.30% | Close |
| 100 kHz | 40.26% - 41.56% | Stable enough, high bias |
| 120 kHz | 32.36% - 33.02% | Out of valid range for H5 at 1 MS/s |

## Offline tests

The offline test used synthetic ADC arrays and reproduced the current firmware
algorithm:

1. Remove DC by subtracting the frame average.
2. Apply the firmware `hanning_2048` table.
3. Run 2048-point FFT.
4. Pick the largest positive-frequency bin as H1.
5. Search +/-10 bins around integer multiples of the H1 bin for H2-H5.
6. Compute `sqrt(H2^2 + H3^2 + H4^2 + H5^2) / H1`.

Key synthetic results:

| Case | Current style result | Notes |
| --- | ---: | --- |
| Coherent 1 kHz, synthetic 1+3+5 harmonics, rectangular bin read | 38.88% | Matches theory |
| Coherent 1 kHz, synthetic 1+3+5 harmonics, Hanning peak bin read | about 38.9%, phase range about +/-0.85% | Window + phase can add small bias |
| 10 kHz, non-integer bin, Hanning peak bin read | about 42.9% in one simulated timer case | Integer-bin amplitude read can bias THD |
| 10 kHz, same signal, interpolated fundamental center | about 39.1% | Frequency/interpolation reduces bias |
| 50 kHz, non-integer bin, Hanning peak bin read | about 43% to 46% depending on waveform model | Non-integer bin error becomes significant |
| 50 kHz, interpolated harmonic center | about 39% to 41% | Better but not perfect for hard-edge square wave |
| 100 kHz at 1 MS/s | H5 cannot be measured reliably | H5 is at 500 kHz, the Nyquist boundary |

## Cause analysis

The stable offset is mostly algorithmic, not random noise.

Main causes:

1. The current FFT algorithm reads amplitudes from integer bins. If the signal
   is not coherent with the 2048-point frame, energy spreads across bins. Taking
   only the maximum bin gives a stable but biased amplitude.
2. The algorithm uses `fundamental_bin * harmonic_order` as the harmonic center.
   If H1 is really at bin 32.64 but rounded to bin 32 or 33, H3 and H5 centers
   are also shifted. The error is systematic, so repeated measurements look
   stable.
3. Hanning window reduces leakage but changes the peak-bin amplitude. It is
   good for detection, but not enough for accurate harmonic amplitude unless
   interpolation or coherent-gain correction is added.
4. For square wave and triangle wave at high frequency, higher harmonics are
   close to Nyquist. At 100 kHz input with 1 MS/s sampling, H5 is at 500 kHz.
   This is a hard boundary for normal real-time sampling.
5. At 120 kHz input, H5 is 600 kHz and is outside the 1 MS/s Nyquist range.
   That test should be considered invalid for H2-H5 THD under the current
   real-time sampling method.

## Suggested next fixes

Short term:

- Add parabolic interpolation around H1 to estimate fractional bin frequency.
- Use the fractional H1 bin to predict H2-H5 centers.
- For each harmonic, estimate amplitude at the fractional center instead of
  taking only the largest integer bin.
- Keep the current algorithm as the detection path, then add an amplitude
  refinement path.

Medium term:

- For square/triangle testing, calculate whether H5 is inside a safe frequency
  range before reporting full H2-H5 THD. A practical rule is to treat 100 kHz at
  1 MS/s as a boundary case, not a comfortable accuracy point.
- Add an offline regression script with synthetic sine, square, triangle and
  known harmonic mixtures before changing firmware.

