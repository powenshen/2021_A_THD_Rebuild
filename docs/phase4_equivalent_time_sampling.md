# Phase 4 Equivalent-Time Sequential Sampling

## Goal

The direct real-time FFT path is limited by:

```text
complete 5th harmonic condition: f0 * 5 < fs / 2
```

At the current stable `fs ~= 750 kS/s`, the direct full-THD boundary is around
`74 kHz` to `75 kHz`. To cover the 100 kHz contest endpoint without changing the
real ADC sample-rate parameter again, Phase 4 investigates sequential sampling,
also called equivalent-time sampling.

This assumes the analog front-end output is an ideal stable periodic signal. The
algorithm is not intended for transient or drifting signals.

## Algorithm Model

For high-frequency inputs, reconstruct one dense period instead of treating one
real-time ADC frame as the full waveform.

Implemented first board-test configuration:

```text
frequency switch point: f0 > 70 kHz
ETS raw sample rate: 72 MHz / 97 ~= 742.268 kS/s
raw samples per ETS frame: 2048
phase points used by fixed-period helper: 64
```

The current board-test path does not require an external trigger. It samples one
detuned real-time frame, detects rising crossings in software, assigns each
sample a phase within its local period, and calculates H1 to H5 with a
non-uniform phase DFT. This is a practical software equivalent-time sampler for
smooth stable periodic waveforms.

At `f0 = 100 kHz`, the detuned raw frame contains roughly:

```text
frame time = 2048 / 742.268 kS/s ~= 2.76 ms
cycles in frame ~= 276
real samples per cycle ~= 7.42
```

Those samples land at different phases across repeated periods. The DFT uses the
phase assigned from neighboring rising crossings, so it is not limited by the
single-cycle real-time sample count.

The board-level acquisition flow is:

1. Estimate `f0` with the existing real-time FFT path.
2. If `f0 <= 70 kHz`, keep the direct FFT path.
3. If `f0 > 70 kHz`, set the ETS sample rate to `742.268 kS/s`.
4. Capture one 2048-point frame.
5. Detect rising crossings around the frame average.
6. Calculate sample phase inside each detected period.
7. Run non-uniform DFT at harmonic orders 1 to 5:

```text
H1 = DFT bin 1
H2 = DFT bin 2
H3 = DFT bin 3
H4 = DFT bin 4
H5 = DFT bin 5
THD = sqrt(H2^2 + H3^2 + H4^2 + H5^2) / H1
```

## Firmware Code Added

`firmware/User/21a1_port/ets_calc.c` and `.h` implement two primitives:

```c
bool ets_calc_period_thd(const float32_t *period_samples,
                         uint32_t sample_count,
                         EtsThdResult *result);

bool ets_calc_u16_crossing_fold_thd(const uint16_t *samples,
                                    uint32_t sample_count,
                                    uint32_t phase_points,
                                    EtsThdResult *result);
```

`ets_calc_period_thd()` is the ideal fixed-period helper. The board-test path
uses `ets_calc_u16_crossing_fold_thd()`, which accepts one raw ADC frame and
performs crossing-based phase assignment internally.

## Offline Test

The script `tools/ets_offline_test.py` generates ideal one-period phase samples,
simulates 72 MHz timer-delay quantization, and simulates the current raw-frame
crossing-fold path.

Command:

```powershell
python tools\ets_offline_test.py
```

Result summary with `phase_points = 64`, `raw fs = 742.268 kS/s`, and 2048 raw
samples:

```text
Theory square: h3=0.3333 h5=0.2000 THD=38.87%
Theory triangle: h3=0.1111 h5=0.0400 THD=11.81%

100 kHz sine raw-fold:     THD=0.03%
100 kHz triangle raw-fold: h3=0.1111 h5=0.0400 THD=11.81%
```

The raw crossing-fold path is suitable for smooth periodic waveforms and
distorted sine-like signals. It is not a good validation method for an ideal
square wave: with only about 7.4 real samples per 100 kHz period, the edge
location is too sparse and the recovered high harmonics are biased. Use sine,
triangle, or known distorted sine tests for this path.

## Expected Upper Bound

With the crossing-fold path, the practical target is the contest endpoint:

```text
f0 <= 100 kHz
H5 <= 500 kHz
```

The algorithm is not directly limited by the real-time Nyquist condition because
it measures phase over many repeated periods. It is still limited by crossing
stability, waveform smoothness near the trigger threshold, and frequency drift
during the 2048-point ETS frame.

The first expected upper bound is:

```text
100 kHz for sine-like or triangle-like periodic signals
```

Do not claim a higher bound until board data exists. The internal crossing
buffer allows roughly hundreds of periods in one frame, but the next real
ceiling must be determined empirically.

## Board Test

The high-frequency path is now selected automatically:

```text
if f0 <= 70 kHz:
    use direct FFT path
else:
    use ETS crossing-fold path
```

Expected serial marker:

```text
[21a1] ets-final ... valid=ets
```

Recommended tests:

```text
75 kHz, 90 kHz, 100 kHz sine
75 kHz, 90 kHz, 100 kHz triangle
known distorted sine if the generator supports harmonic synthesis
```

Do not use an ideal high-frequency square wave as the primary pass/fail test for
this first software-only ETS path.
