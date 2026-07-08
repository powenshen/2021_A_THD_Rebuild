import math
import statistics


PHASE_POINTS = 128
TIMER_CLOCK_HZ = 72_000_000.0
ESTIMATE_FS_HZ = 750_000.0
ESTIMATE_SAMPLES = 2048
ADC_VREF = 3.3


def sine_wave(phase):
    return math.sin(2.0 * math.pi * phase)


def square_wave(phase):
    return 1.0 if (phase % 1.0) < 0.5 else -1.0


def triangle_wave(phase):
    p = phase % 1.0
    if p < 0.25:
        return 4.0 * p
    if p < 0.75:
        return 2.0 - 4.0 * p
    return -4.0 + 4.0 * p


WAVEFORMS = (
    ("sine", sine_wave, (0.0, 0.0, 0.0, 0.0)),
    ("square", square_wave, (0.0, 1.0 / 3.0, 0.0, 1.0 / 5.0)),
    ("triangle", triangle_wave, (0.0, 1.0 / 9.0, 0.0, 1.0 / 25.0)),
)

FREQUENCIES_HZ = (
    1000.0,
    5000.0,
    10000.0,
    30000.0,
    50000.0,
    70000.0,
    80000.0,
    90000.0,
    100000.0,
    120000.0,
)

VPP_VALUES = (0.03, 0.1, 0.3, 0.6, 1.0, 2.0, 3.0)
OFFSET_VALUES = (0.2, 0.5, 1.0, 1.65, 2.5, 3.0)
START_PHASES = (0.0, 0.19, 0.43)
ESTIMATE_ERRORS_HZ = (0.0, 20.0, -20.0)
SEQ_ENABLE_THRESHOLD_HZ = 70000.0
ESTIMATE_CLUSTER_WIDTH_HZ = 40.0
ESTIMATE_MIN_VALID_COUNT = 4


def scale_to_voltage(unit_value, vpp, offset):
    return offset + ((vpp / 2.0) * unit_value)


def is_valid_voltage_range(vpp, offset):
    return (offset - (vpp / 2.0)) >= 0.0 and (offset + (vpp / 2.0)) <= ADC_VREF


def to_adc_counts(voltage):
    voltage = max(0.0, min(ADC_VREF, voltage))
    return (voltage / ADC_VREF) * 4095.0


def harmonic_mag(samples, order):
    n = len(samples)
    avg = sum(samples) / n
    real = 0.0
    imag = 0.0
    for i, value in enumerate(samples):
        angle = 2.0 * math.pi * order * i / n
        centered = value - avg
        real += centered * math.cos(angle)
        imag -= centered * math.sin(angle)
    return 2.0 * math.sqrt(real * real + imag * imag) / n


def calc_thd(samples):
    h1 = harmonic_mag(samples, 1)
    harmonics = [harmonic_mag(samples, order) / h1 for order in range(2, 6)]
    thd = math.sqrt(sum(value * value for value in harmonics))
    return h1, harmonics, thd


def solve_linear(matrix):
    n = len(matrix)
    for pivot in range(n):
        pivot_row = max(range(pivot, n), key=lambda row: abs(matrix[row][pivot]))
        if abs(matrix[pivot_row][pivot]) < 1.0e-9:
            raise ValueError("singular matrix")
        if pivot_row != pivot:
            matrix[pivot], matrix[pivot_row] = matrix[pivot_row], matrix[pivot]
        for row in range(pivot + 1, n):
            factor = matrix[row][pivot] / matrix[pivot][pivot]
            matrix[row][pivot] = 0.0
            for col in range(pivot + 1, n + 1):
                matrix[row][col] -= factor * matrix[pivot][col]

    coeff = [0.0] * n
    for row in range(n - 1, -1, -1):
        value = matrix[row][n]
        for col in range(row + 1, n):
            value -= matrix[row][col] * coeff[col]
        coeff[row] = value / matrix[row][row]
    return coeff


def calc_phase_ls_thd(samples, phase_step):
    param_count = 11
    normal = [[0.0 for _ in range(param_count + 1)] for _ in range(param_count)]

    for i, sample in enumerate(samples):
        theta = 2.0 * math.pi * ((i * phase_step) % 1.0)
        basis = [1.0]
        for harmonic in range(1, 6):
            basis.append(math.cos(theta * harmonic))
            basis.append(math.sin(theta * harmonic))
        for row in range(param_count):
            for col in range(row, param_count):
                normal[row][col] += basis[row] * basis[col]
            normal[row][param_count] += basis[row] * sample

    for row in range(param_count):
        for col in range(row + 1, param_count):
            normal[col][row] = normal[row][col]
        normal[row][row] += 1.0e-6 * len(samples)

    coeff = solve_linear(normal)
    h1 = math.hypot(coeff[1], coeff[2])
    harmonics = []
    for harmonic in range(2, 6):
        mag = math.hypot(coeff[2 * harmonic - 1], coeff[2 * harmonic])
        harmonics.append(mag / h1)
    thd = math.sqrt(sum(value * value for value in harmonics))
    return h1, harmonics, thd


def seq_samples(fn, actual_hz, estimated_hz, phase_points=PHASE_POINTS):
    fs_seq = estimated_hz / (1.0 + (1.0 / phase_points))
    phase_step = actual_hz / fs_seq
    return [fn(i * phase_step) for i in range(phase_points)]


def seq_samples_with_timer_quantization(fn, actual_hz, estimated_hz, nominal_points=PHASE_POINTS):
    target_fs = estimated_hz / (1.0 + (1.0 / nominal_points))
    ticks = max(1, round(TIMER_CLOCK_HZ / target_fs))
    actual_fs = TIMER_CLOCK_HZ / ticks
    phase_step = actual_hz / actual_fs
    fractional_step = phase_step - math.floor(phase_step)
    effective_points = max(64, min(256, round(1.0 / fractional_step)))
    return [fn(i * phase_step) for i in range(effective_points)], actual_fs, effective_points


def fixed_seq_samples_with_timer_quantization(fn,
                                              actual_hz,
                                              estimated_hz,
                                              nominal_points=PHASE_POINTS,
                                              capture_points=256,
                                              vpp=2.0,
                                              offset=1.65,
                                              start_phase=0.0,
                                              adc_counts=False):
    target_fs = estimated_hz / (1.0 + (1.0 / nominal_points))
    ticks = max(1, round(TIMER_CLOCK_HZ / target_fs))
    actual_fs = TIMER_CLOCK_HZ / ticks
    phase_step = actual_hz / actual_fs
    samples = [
        scale_to_voltage(fn(start_phase + (i * phase_step)), vpp, offset)
        for i in range(capture_points)
    ]
    if adc_counts:
        samples = [to_adc_counts(value) for value in samples]
    estimated_phase_step = estimated_hz / actual_fs
    return samples, actual_fs, estimated_phase_step


def crossing_estimate(fn, actual_hz, start_phase=0.0, vpp=2.0, offset=1.65):
    samples = [
        scale_to_voltage(fn(start_phase + (actual_hz * i / ESTIMATE_FS_HZ)), vpp, offset)
        for i in range(ESTIMATE_SAMPLES)
    ]
    midpoint = sum(samples) / len(samples)
    crossings = []
    prev = samples[0] - midpoint
    min_gap = ESTIMATE_FS_HZ / (actual_hz * 2.0)

    for i in range(1, len(samples)):
        current = samples[i] - midpoint
        if prev < 0.0 <= current:
            denominator = current - prev
            if abs(denominator) < 1.0e-9:
                crossing = float(i)
            else:
                crossing = (i - 1) + (-prev / denominator)
            if not crossings or (crossing - crossings[-1]) >= min_gap:
                crossings.append(crossing)
        prev = current

    if len(crossings) < 8:
        return 0.0
    return ((len(crossings) - 1) * ESTIMATE_FS_HZ) / (crossings[-1] - crossings[0])


def run_case(name, fn, freq_hz, estimate_error_hz=0.0):
    samples = seq_samples(fn, freq_hz, freq_hz + estimate_error_hz)
    _h1, harmonics, thd = calc_thd(samples)
    print(
        f"{name:8s} f={freq_hz:7.0f}Hz err={estimate_error_hz:7.1f}Hz "
        f"h2={harmonics[0]:.4f} h3={harmonics[1]:.4f} "
        f"h4={harmonics[2]:.4f} h5={harmonics[3]:.4f} thd={thd * 100.0:.2f}%"
    )


def percent_error(value, expected):
    if abs(expected) < 1.0e-9:
        return abs(value - expected) * 100.0
    return abs((value - expected) / expected) * 100.0


def summarize(values):
    return {
        "min": min(values),
        "max": max(values),
        "mean": statistics.mean(values),
        "stdev": statistics.pstdev(values) if len(values) > 1 else 0.0,
    }


def filtered_estimate(values):
    sorted_values = sorted(values)
    best_start = 0
    best_count = 0
    best_width = float("inf")

    for start in range(len(sorted_values)):
        end = start
        while (end + 1) < len(sorted_values):
            if (sorted_values[end + 1] - sorted_values[start]) > ESTIMATE_CLUSTER_WIDTH_HZ:
                break
            end += 1
        count = end - start + 1
        width = sorted_values[end] - sorted_values[start]
        if count > best_count or (count == best_count and width < best_width):
            best_start = start
            best_count = count
            best_width = width

    if best_count < ESTIMATE_MIN_VALID_COUNT:
        return None

    cluster = sorted_values[best_start:best_start + best_count]
    return cluster[len(cluster) // 2]


def representative_voltage_cases():
    cases = []
    seen = set()

    for vpp in VPP_VALUES:
        legal_offsets = [
            offset
            for offset in OFFSET_VALUES
            if is_valid_voltage_range(vpp, offset)
        ]
        if not legal_offsets:
            continue

        selected = [legal_offsets[0], legal_offsets[len(legal_offsets) // 2], legal_offsets[-1]]
        for offset in selected:
            key = (vpp, offset)
            if key not in seen:
                seen.add(key)
                cases.append(key)

    return cases


def run_sweep_case(wave_name, fn, expected, freq_hz, vpp, offset):
    thd_values = []
    max_harmonic_error = 0.0
    worst = None

    for start_phase in START_PHASES:
        for estimate_error_hz in ESTIMATE_ERRORS_HZ:
            samples, fs, phase_step = fixed_seq_samples_with_timer_quantization(
                fn,
                freq_hz,
                freq_hz + estimate_error_hz,
                vpp=vpp,
                offset=offset,
                start_phase=start_phase,
                adc_counts=True,
            )
            _h1, harmonics, thd = calc_phase_ls_thd(samples, phase_step)
            thd_values.append(thd)

            errors = [
                percent_error(harmonics[i], expected[i])
                for i in range(4)
            ]
            local_max_error = max(errors)
            if local_max_error > max_harmonic_error:
                max_harmonic_error = local_max_error
                worst = {
                    "fs": fs,
                    "phase": start_phase,
                    "err_hz": estimate_error_hz,
                    "harmonics": harmonics,
                    "thd": thd,
                }

    thd_stats = summarize([value * 100.0 for value in thd_values])
    return thd_stats, max_harmonic_error, worst


def run_voltage_frequency_sweep():
    print()
    print("sweep: waveform/frequency/Vpp/offset, input constrained to 0..3.3V")
    valid_voltage_cases = representative_voltage_cases()
    print(f"representative valid voltage cases: {len(valid_voltage_cases)}")

    for wave_name, fn, expected in WAVEFORMS:
        expected_thd = math.sqrt(sum(value * value for value in expected)) * 100.0
        print()
        print(f"{wave_name} expected_thd={expected_thd:.2f}%")
        for freq_hz in FREQUENCIES_HZ:
            if freq_hz < SEQ_ENABLE_THRESHOLD_HZ:
                print(
                    f"  f={freq_hz:7.0f}Hz realtime-path in firmware; "
                    "sequential stress skipped"
                )
                continue

            thd_means = []
            thd_spans = []
            worst_error = 0.0
            worst_desc = None

            for vpp, offset in valid_voltage_cases:
                thd_stats, harmonic_error, worst = run_sweep_case(
                    wave_name,
                    fn,
                    expected,
                    freq_hz,
                    vpp,
                    offset,
                )
                thd_means.append(thd_stats["mean"])
                thd_spans.append(thd_stats["max"] - thd_stats["min"])
                if harmonic_error > worst_error:
                    worst_error = harmonic_error
                    worst_desc = (vpp, offset, worst)

            mean_stats = summarize(thd_means)
            span_stats = summarize(thd_spans)
            vpp, offset, worst = worst_desc
            harmonics = worst["harmonics"]
            print(
                f"  f={freq_hz:7.0f}Hz "
                f"thd_mean={mean_stats['mean']:6.2f}% "
                f"thd_range_max={span_stats['max']:6.2f}% "
                f"worst_herr={worst_error:6.2f}% "
                f"case={vpp:.2f}Vpp@{offset:.2f}V "
                f"phase={worst['phase']:.2f} err={worst['err_hz']:+.0f}Hz "
                f"h2={harmonics[0]:.4f} h3={harmonics[1]:.4f} "
                f"h4={harmonics[2]:.4f} h5={harmonics[3]:.4f}"
            )


def main():
    for freq_hz in (75000.0, 80000.0, 90000.0, 100000.0):
        run_case("sine", sine_wave, freq_hz)
        run_case("square", square_wave, freq_hz)
        run_case("triangle", triangle_wave, freq_hz)
        print()

    print("frequency estimate sensitivity at 100 kHz square")
    for error_hz in (0.0, 50.0, 100.0, 200.0, 366.0):
        run_case("square", square_wave, 100000.0, error_hz)

    print()
    print("timer quantization with adaptive phase count")
    for freq_hz in (75000.0, 80000.0, 90000.0, 100000.0, 120000.0):
        samples, fs, points = seq_samples_with_timer_quantization(square_wave, freq_hz, freq_hz)
        _h1, harmonics, thd = calc_thd(samples)
        print(
            f"square   f={freq_hz:7.0f}Hz fs={fs:9.2f}Hz phase={points:3d} "
            f"h2={harmonics[0]:.4f} h3={harmonics[1]:.4f} "
            f"h4={harmonics[2]:.4f} h5={harmonics[3]:.4f} thd={thd * 100.0:.2f}%"
        )

    print()
    print("timer quantization with 128-step rate, 256 samples, and phase-aware LS")
    for name, fn in (("sine", sine_wave), ("square", square_wave), ("triangle", triangle_wave)):
        samples, fs, phase_step = fixed_seq_samples_with_timer_quantization(fn, 90000.0, 90000.0)
        _h1, harmonics, thd = calc_phase_ls_thd(samples, phase_step)
        print(
            f"{name:8s} f={90000:7.0f}Hz fs={fs:9.2f}Hz "
            f"h2={harmonics[0]:.4f} h3={harmonics[1]:.4f} "
            f"h4={harmonics[2]:.4f} h5={harmonics[3]:.4f} thd={thd * 100.0:.2f}%"
        )
    for name, fn in (("sine", sine_wave), ("square", square_wave), ("triangle", triangle_wave)):
        samples, fs, phase_step = fixed_seq_samples_with_timer_quantization(fn, 100000.0, 100000.0)
        _h1, harmonics, thd = calc_phase_ls_thd(samples, phase_step)
        print(
            f"{name:8s} f={100000:7.0f}Hz fs={fs:9.2f}Hz "
            f"h2={harmonics[0]:.4f} h3={harmonics[1]:.4f} "
            f"h4={harmonics[2]:.4f} h5={harmonics[3]:.4f} thd={thd * 100.0:.2f}%"
        )

    print()
    print("crossing estimate from 750 kS/s 2048-point estimate frame")
    for name, fn in (("square", square_wave), ("triangle", triangle_wave), ("sine", sine_wave)):
        estimates = [crossing_estimate(fn, 100000.0, phase) for phase in (0.0, 0.07, 0.19, 0.31)]
        formatted = " ".join(f"{value:9.2f}" for value in estimates)
        print(f"{name:8s} {formatted}")

    print()
    print("estimate cluster filter examples")
    examples = (
        (100000.08, 100000.94, 99999.68, 99999.84, 100000.02, 100073.06, 99949.98),
        (100073.06, 100073.62, 100073.26, 99999.84, 100000.02, 99999.68, 100000.12),
        (100073.06, 100073.62, 100073.26, 100073.80, 99999.84, 100000.02, 99999.68),
    )
    for values in examples:
        estimate = filtered_estimate(values)
        text = "reject" if estimate is None else f"{estimate:.2f}Hz"
        print(f"  {text}: " + " ".join(f"{value:.2f}" for value in values))

    run_voltage_frequency_sweep()


if __name__ == "__main__":
    main()
