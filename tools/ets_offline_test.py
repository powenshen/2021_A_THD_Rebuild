import math


PHASE_POINTS = 64
TIMER_CLOCK_HZ = 72_000_000.0
RAW_SAMPLE_COUNT = 2048
RAW_SAMPLE_RATE_HZ = 72_000_000.0 / 97.0


def sine(phase):
    return math.sin(2.0 * math.pi * phase)


def square(phase):
    return 1.0 if math.sin(2.0 * math.pi * phase) >= 0.0 else -1.0


def triangle(phase):
    return (2.0 / math.pi) * math.asin(math.sin(2.0 * math.pi * phase))


def harmonic_magnitude(samples, order, phases=None):
    count = len(samples)
    dc = sum(samples) / count
    real = 0.0
    imag = 0.0

    for i, value in enumerate(samples):
        phase = phases[i] if phases is not None else (i / count)
        angle = 2.0 * math.pi * order * phase
        centered = value - dc
        real += centered * math.cos(angle)
        imag -= centered * math.sin(angle)

    return 2.0 * math.sqrt(real * real + imag * imag) / count


def thd_2_to_5(samples, phases=None):
    h1 = harmonic_magnitude(samples, 1, phases)
    hs = [harmonic_magnitude(samples, order, phases) for order in range(2, 6)]
    ratios = [h / h1 for h in hs]
    thd = math.sqrt(sum(r * r for r in ratios))
    return ratios, thd


def crossing_fold_thd(raw_samples):
    average = sum(raw_samples) / len(raw_samples)
    crossings = []

    for i in range(1, len(raw_samples)):
        prev = raw_samples[i - 1] - average
        curr = raw_samples[i] - average
        if prev < 0.0 <= curr:
            denom = curr - prev
            frac = (-prev / denom) if denom != 0.0 else 0.0
            crossings.append((i - 1) + frac)

    tagged = []

    for c0, c1 in zip(crossings, crossings[1:]):
        width = c1 - c0
        if width <= 2.0:
            continue
        first = math.ceil(c0)
        last = min(math.floor(c1), len(raw_samples) - 1)
        for i in range(first, last + 1):
            phase = (i - c0) / width
            if 0.0 <= phase < 1.0:
                value = raw_samples[i] - average
                tagged.append((phase, value))

    if len(tagged) < 32:
        return None

    tagged.sort(key=lambda item: item[0])
    real = [0.0] * 5
    imag = [0.0] * 5
    weight_sum = 0.0

    for i, (phase, value) in enumerate(tagged):
        prev_phase = tagged[i - 1][0] if i > 0 else tagged[-1][0] - 1.0
        next_phase = tagged[i + 1][0] if i < (len(tagged) - 1) else tagged[0][0] + 1.0
        weight = (next_phase - prev_phase) * 0.5
        weight_sum += weight
        for order in range(1, 6):
            angle = 2.0 * math.pi * order * phase
            real[order - 1] += weight * value * math.cos(angle)
            imag[order - 1] -= weight * value * math.sin(angle)

    mags = [2.0 * math.sqrt(r * r + im * im) / weight_sum for r, im in zip(real, imag)]
    ratios = [mag / mags[0] for mag in mags[1:]]
    thd = math.sqrt(sum(r * r for r in ratios))
    return ratios, thd


def raw_uniform_samples(waveform, fundamental_hz, sample_rate_hz, sample_count):
    return [waveform((i * fundamental_hz / sample_rate_hz) % 1.0) for i in range(sample_count)]


def ideal_phase_samples(waveform, phase_points):
    phases = [i / phase_points for i in range(phase_points)]
    samples = [waveform(phase) for phase in phases]
    return phases, samples


def timer_quantized_phase_samples(waveform, fundamental_hz, phase_points):
    period_ticks = TIMER_CLOCK_HZ / fundamental_hz
    phases = []
    samples = []

    for i in range(phase_points):
        ideal_delay_ticks = (period_ticks * i) / phase_points
        delay_ticks = round(ideal_delay_ticks)
        phase = (delay_ticks / period_ticks) % 1.0
        phases.append(phase)
        samples.append(waveform(phase))

    return phases, samples


def print_result(label, phases, samples):
    ratios, thd = thd_2_to_5(samples, phases)
    print(
        f"{label:24s} "
        f"h2={ratios[0]:.4f} h3={ratios[1]:.4f} "
        f"h4={ratios[2]:.4f} h5={ratios[3]:.4f} "
        f"THD={thd * 100.0:.2f}%"
    )


def main():
    print(f"ETS offline test: phase_points={PHASE_POINTS}, timer={TIMER_CLOCK_HZ / 1e6:.0f} MHz")
    print(f"Raw crossing-fold test: fs={RAW_SAMPLE_RATE_HZ:.2f} Hz, samples={RAW_SAMPLE_COUNT}")
    print("Theory square: h3=0.3333 h5=0.2000 THD=38.87%")
    print("Theory triangle: h3=0.1111 h5=0.0400 THD=11.81%")
    print()

    for freq in [75_000.0, 80_000.0, 90_000.0, 100_000.0]:
        print(f"f0={freq / 1000.0:.0f} kHz")
        for name, waveform in [("sine", sine), ("square", square), ("triangle", triangle)]:
            phases, samples = ideal_phase_samples(waveform, PHASE_POINTS)
            print_result(f"{name} ideal", phases, samples)
            phases, samples = timer_quantized_phase_samples(waveform, freq, PHASE_POINTS)
            print_result(f"{name} 72MHz-quant", phases, samples)
            raw = raw_uniform_samples(waveform, freq, RAW_SAMPLE_RATE_HZ, RAW_SAMPLE_COUNT)
            folded_result = crossing_fold_thd(raw)
            if folded_result is not None:
                ratios, thd = folded_result
                print(
                    f"{name + ' raw-fold':24s} "
                    f"h2={ratios[0]:.4f} h3={ratios[1]:.4f} "
                    f"h4={ratios[2]:.4f} h5={ratios[3]:.4f} "
                    f"THD={thd * 100.0:.2f}%"
                )
            else:
                print(f"{name + ' raw-fold':24s} failed")
        print()


if __name__ == "__main__":
    main()
