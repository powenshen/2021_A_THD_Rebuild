import math


PHASE_POINTS = 128
TIMER_CLOCK_HZ = 72_000_000.0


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


def run_case(name, fn, freq_hz, estimate_error_hz=0.0):
    samples = seq_samples(fn, freq_hz, freq_hz + estimate_error_hz)
    _h1, harmonics, thd = calc_thd(samples)
    print(
        f"{name:8s} f={freq_hz:7.0f}Hz err={estimate_error_hz:7.1f}Hz "
        f"h2={harmonics[0]:.4f} h3={harmonics[1]:.4f} "
        f"h4={harmonics[2]:.4f} h5={harmonics[3]:.4f} thd={thd * 100.0:.2f}%"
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


if __name__ == "__main__":
    main()
