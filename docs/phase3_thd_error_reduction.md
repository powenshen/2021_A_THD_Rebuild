# Phase 3 THD Error Reduction

## Problem

`test_log/phase_3/data2.md` shows that the 700 kS/s flow can measure complete
2nd to 5th harmonics up to about 65 kHz, but square-wave THD has frequency
dependent error:

```text
theory: h3=0.333, h5=0.200, THD=38.87%
10 kHz measured THD ~= 42.01%
30 kHz measured THD ~= 35.61%
65 kHz measured THD ~= 42.00%
```

The same error pattern appears in an offline ideal 50% square-wave simulation
when using the current algorithm: Hanning window, 2048-point FFT, and single-bin
peak magnitude around each harmonic. This points to FFT amplitude extraction
rather than signal-generator duty-cycle error as the dominant source.

## Cause

The signal is usually not coherent with the FFT frame. After windowing, each
harmonic spreads into nearby bins. The old code used only the largest bin:

```text
amplitude = max(magnitude[target_bin - 10 ... target_bin + 10])
```

The fundamental and each harmonic can have different bin-center offsets, so the
single-bin scalloping loss is different for `H1`, `H3`, and `H5`. Since THD uses
ratios such as `H3/H1` and `H5/H1`, those unequal losses directly become THD
error.

## Implemented Test Change

The peak search is still used to locate each component, but the amplitude is now
computed from the local energy around the selected peak:

```text
amplitude = sqrt(sum(magnitude[k-1 ... k+1]^2))
```

The half width is intentionally `1` bin. Offline sweep showed that `+/-1` is
more stable than `+/-2` for the current high-frequency square-wave tests,
because wider integration can include nearby leakage or folded high-order
content, especially near the 50 kHz to 65 kHz upper region.

## Offline Ideal Square-Wave Result

Simulation conditions:

- ideal 50% square wave;
- same 2048-point Hanning FFT;
- actual sample rates from `data2.md`;
- harmonic search around `target_bin +/- 10`;
- compare old single-bin magnitude with new `+/-1` bin energy magnitude.

```text
theory THD = 38.87%, h3 = 0.333, h5 = 0.200

case | old THD error | new THD error
1k   | 39.08% +0.21% | 38.89% +0.02%
10k  | 42.14% +3.26% | 39.13% +0.26%
20k  | 42.55% +3.68% | 39.31% +0.44%
30k  | 35.96% -2.91% | 38.73% -0.14%
40k  | 36.82% -2.05% | 38.97% +0.10%
50k  | 39.23% +0.36% | 39.26% +0.39%
60k  | 37.90% -0.97% | 39.05% +0.18%
65k  | 42.04% +3.16% | 39.22% +0.35%
```

The expected effect on board is that the square-wave THD trend should move much
closer to `38.87%` from 1 kHz to 65 kHz. Pure sine THD noise floor may change,
so sine data should be re-recorded after flashing.

## Board Test Plan

Use the same signal level as `data2.md` and test:

```text
1 kHz, 10 kHz, 20 kHz, 30 kHz, 40 kHz, 50 kHz, 60 kHz, 65 kHz square
1 kHz, 10 kHz, 50 kHz, 65 kHz sine
70 kHz and 80 kHz square only to confirm valid=partial
```

Pass expectation:

- square-wave `valid=full` cases through 65 kHz should be closer to `38.87%`
  than `data2.md`;
- `70 kHz` and `80 kHz` should remain `valid=partial`;
- sine THD should remain a noise-floor diagnostic, not the primary accuracy
  proof.
