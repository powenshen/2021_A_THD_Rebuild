import math
import re
from pathlib import Path

import numpy as np


ROOT = Path(__file__).resolve().parents[2]
N = 2048
THEORY_SQUARE_THD = math.sqrt((1.0 / 3.0) ** 2 + (1.0 / 5.0) ** 2) * 100.0
THEORY_TRIANGLE_THD = math.sqrt((1.0 / 9.0) ** 2 + (1.0 / 25.0) ** 2) * 100.0


def load_hanning():
    text = (ROOT / "user" / "algorithm" / "window.c").read_text(encoding="utf-8", errors="ignore")
    values = [
        float(token.rstrip("f"))
        for token in re.findall(r"[-+]?(?:\d+\.\d*|\d*\.\d+|\d+)(?:[eE][-+]?\d+)?f?", text)
    ]
    window = np.array([value for value in values if 0.0 <= value <= 1.0], dtype=float)[:N]
    if len(window) != N:
        raise RuntimeError(f"failed to parse hanning table, got {len(window)} values")
    return window


WINDOW = load_hanning()


def firmware_sample_rate_old(freq_hz):
    estimate_bin = round(freq_hz * N / 200000.0)
    estimate_hz = estimate_bin * 200000.0 / N
    return max(64000.0, min(1000000.0, estimate_hz * 64.0))


def firmware_sample_rate_new(freq_hz):
    estimate_bin = round(freq_hz * N / 500000.0)
    estimate_hz = estimate_bin * 500000.0 / N
    return max(64000.0, min(2000000.0, estimate_hz * 64.0))


def square_wave(freq_hz, sample_rate_hz, phase, amp=450.0, offset=2048.0):
    t = np.arange(N) / sample_rate_hz + phase / freq_hz
    x = offset + amp * np.where(np.sin(2.0 * np.pi * freq_hz * t) >= 0.0, 1.0, -1.0)
    return np.clip(np.rint(x), 0, 4095).astype(np.uint16)


def triangle_wave(freq_hz, sample_rate_hz, phase, amp=450.0, offset=2048.0):
    t = (freq_hz * (np.arange(N) / sample_rate_hz + phase / freq_hz)) % 1.0
    tri = 4.0 * np.abs(t - 0.5) - 1.0
    x = offset + amp * tri
    return np.clip(np.rint(x), 0, 4095).astype(np.uint16)


def harmonic_mix(freq_hz, sample_rate_hz, phase, amp=300.0, offset=2048.0):
    t = np.arange(N) / sample_rate_hz + phase / freq_hz
    x = offset + amp * np.sin(2.0 * np.pi * freq_hz * t)
    x += amp / 3.0 * np.sin(2.0 * np.pi * 3.0 * freq_hz * t)
    x += amp / 5.0 * np.sin(2.0 * np.pi * 5.0 * freq_hz * t)
    return np.clip(np.rint(x), 0, 4095).astype(np.uint16)


def interpolate_peak(spec, index, limit):
    if index <= 1 or index + 1 >= limit:
        return float(index), float(spec[index])
    y0 = math.log(max(float(spec[index - 1]), 1.0e-20))
    y1 = math.log(max(float(spec[index]), 1.0e-20))
    y2 = math.log(max(float(spec[index + 1]), 1.0e-20))
    denom = y0 - 2.0 * y1 + y2
    delta = 0.0
    if abs(denom) > 1.0e-12:
        delta = 0.5 * (y0 - y2) / denom
        delta = max(-0.5, min(0.5, delta))
    amp = math.exp(y1 - 0.25 * (y0 - y2) * delta)
    return float(index) + delta, amp


def analyze(samples, sample_rate_hz, interpolated):
    x = samples.astype(float)
    y = (x - x.mean()) * WINDOW
    spec = np.abs(np.fft.fft(y))
    spec[0] /= N
    spec[1:] /= N / 2.0
    half = N // 2
    peak = int(np.argmax(spec[1:half]) + 1)

    if interpolated:
        fundamental_bin, fundamental_amp = interpolate_peak(spec, peak, half)
    else:
        fundamental_bin = float(peak)
        fundamental_amp = float(spec[peak])

    ratios = []
    harmonic_square_sum = 0.0
    for order in range(2, 6):
        center = int(round(fundamental_bin * order)) if interpolated else peak * order
        if center <= 1 or center + 1 >= half:
            amp = 0.0
        else:
            start = max(1, center - 10)
            stop = min(half, center + 11)
            local = int(np.argmax(spec[start:stop]) + start)
            if interpolated:
                _, amp = interpolate_peak(spec, local, half)
            else:
                amp = float(spec[local])
        ratios.append(amp / fundamental_amp if fundamental_amp > 0.0 else 0.0)
        harmonic_square_sum += amp * amp

    thd = math.sqrt(harmonic_square_sum) / fundamental_amp * 100.0 if fundamental_amp > 0.0 else 0.0
    return fundamental_bin * sample_rate_hz / N, ratios, thd


def summarize(name, generator, theory_thd, freq_hz, sample_rate_hz, interpolated):
    rows = [
        analyze(generator(freq_hz, sample_rate_hz, phase), sample_rate_hz, interpolated)
        for phase in np.linspace(0.0, 1.0, 37, endpoint=False)
    ]
    thds = [row[2] for row in rows]
    h3 = [row[1][1] for row in rows]
    h5 = [row[1][3] for row in rows]
    return {
        "wave": name,
        "freq": freq_hz,
        "fs": sample_rate_hz,
        "mode": "interp" if interpolated else "peak",
        "thd_mean": float(np.mean(thds)),
        "thd_min": float(np.min(thds)),
        "thd_max": float(np.max(thds)),
        "thd_err": float(np.mean(thds) - theory_thd),
        "h3_mean": float(np.mean(h3)),
        "h5_mean": float(np.mean(h5)),
    }


def main():
    cases = [
        ("harmonic135", harmonic_mix, THEORY_SQUARE_THD),
        ("square", square_wave, THEORY_SQUARE_THD),
        ("triangle", triangle_wave, THEORY_TRIANGLE_THD),
    ]
    freqs = [1000, 10000, 20000, 50000, 80000, 100000]

    print("wave,freq,fs_old,old_peak_thd,fs_new,new_interp_thd,new_err,h3,h5")
    for wave, generator, theory in cases:
        for freq in freqs:
            old_fs = firmware_sample_rate_old(freq)
            new_fs = firmware_sample_rate_new(freq)
            old = summarize(wave, generator, theory, freq, old_fs, False)
            new = summarize(wave, generator, theory, freq, new_fs, True)
            print(
                f"{wave},{freq},{old_fs:.2f},{old['thd_mean']:.2f},"
                f"{new_fs:.2f},{new['thd_mean']:.2f},{new['thd_err']:+.2f},"
                f"{new['h3_mean']:.3f},{new['h5_mean']:.3f}"
            )


if __name__ == "__main__":
    main()
