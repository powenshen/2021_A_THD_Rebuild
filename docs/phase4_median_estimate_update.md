# Phase4 Median Estimate Update

Date: 2026-07-08

The sequential sampling path now collects 7 estimate frames at 750 kS/s before changing TIM3 for sequence capture.

The firmware searches those 7 frames for a stable frequency cluster:

- at least 4 frames;
- within a 40 Hz window.

The firmware uses the median `f0` inside that stable cluster to set:

- sequential sample rate;
- phase step for harmonic fitting;
- reported frequency in `seq-final`.

If no stable cluster is found, the estimate stage is retried and TIM3 is not reconfigured yet.

This targets occasional estimate jumps observed around 100 kHz square-wave tests, such as `99950 Hz` and `100073 Hz`, which caused large THD misjudgments after TIM3 was configured from bad estimates.

The sequence capture still uses nominal 128-step timing and captures 256 samples.

The rising-crossing estimator also changed from first/last crossing averaging to median adjacent-period estimation, reducing sensitivity to a bad boundary crossing in one estimate frame.

The crossing estimate is only accepted when it is close to the FFT interpolated estimate, using a tight threshold around 35 Hz at 100 kHz. This prevents crossing-only artifacts such as `99950 Hz` and `100073 Hz` from entering the multi-frame filter.
