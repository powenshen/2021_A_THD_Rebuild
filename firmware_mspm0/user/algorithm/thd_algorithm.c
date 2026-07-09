#include "thd_algorithm.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

#include "arm_const_structs.h"
#include "arm_math.h"
#include "window.h"

static float32_t s_fft_input[THD_SAMPLE_SIZE * 2U];
static float32_t s_fft_output[THD_SAMPLE_SIZE];

static const float32_t HANNING_COHERENT_GAIN_SUM = 1023.5f;

void thd_algorithm_init(void)
{
}

static float32_t positive_or_floor(float32_t value)
{
    if (value > 1.0e-20f) {
        return value;
    }

    return 1.0e-20f;
}

static float32_t interpolate_peak_bin(uint32_t index, uint32_t limit, float32_t *amplitude)
{
    if ((index <= 1U) || ((index + 1U) >= limit)) {
        if (amplitude != NULL) {
            *amplitude = s_fft_output[index];
        }
        return (float32_t) index;
    }

    const float32_t left = logf(positive_or_floor(s_fft_output[index - 1U]));
    const float32_t center = logf(positive_or_floor(s_fft_output[index]));
    const float32_t right = logf(positive_or_floor(s_fft_output[index + 1U]));
    const float32_t denominator = left - (2.0f * center) + right;

    float32_t delta = 0.0f;
    if (fabsf(denominator) > 1.0e-12f) {
        delta = 0.5f * (left - right) / denominator;
        if (delta > 0.5f) {
            delta = 0.5f;
        } else if (delta < -0.5f) {
            delta = -0.5f;
        }
    }

    if (amplitude != NULL) {
        *amplitude = expf(center - (0.25f * (left - right) * delta));
    }

    return (float32_t) index + delta;
}

static float32_t dft_amplitude_at_bin(const uint16_t *samples,
                                      float32_t average,
                                      float32_t bin_position)
{
    float32_t real = 0.0f;
    float32_t imag = 0.0f;
    const float32_t delta = (2.0f * 3.14159265358979323846f * bin_position) /
                            (float32_t) THD_SAMPLE_SIZE;
    const float32_t step_cos = cosf(delta);
    const float32_t step_sin = sinf(delta);
    float32_t phase_cos = 1.0f;
    float32_t phase_sin = 0.0f;

    for (uint32_t i = 0; i < THD_SAMPLE_SIZE; i++) {
        const float32_t sample = ((float32_t) samples[i] - average) * hanning_2048[i];
        real += sample * phase_cos;
        imag -= sample * phase_sin;

        const float32_t next_cos = (phase_cos * step_cos) - (phase_sin * step_sin);
        const float32_t next_sin = (phase_sin * step_cos) + (phase_cos * step_sin);
        phase_cos = next_cos;
        phase_sin = next_sin;
    }

    return (2.0f * sqrtf((real * real) + (imag * imag))) / HANNING_COHERENT_GAIN_SUM;
}

void thd_algorithm_analyze(const uint16_t *samples,
                           const thd_algorithm_config_t *config,
                           thd_algorithm_result_t *result)
{
    int64_t sum = 0;
    uint16_t raw_min = UINT16_MAX;
    uint16_t raw_max = 0;
    float32_t max_value = 0.0f;
    uint32_t max_index = 0;

    if ((samples == NULL) || (config == NULL) || (result == NULL) ||
        (config->sample_rate_hz <= 0.0f)) {
        return;
    }

    memset(result, 0, sizeof(*result));

    for (uint32_t i = 0; i < THD_SAMPLE_SIZE; i++) {
        sum += samples[i];
        if (samples[i] < raw_min) {
            raw_min = samples[i];
        }
        if (samples[i] > raw_max) {
            raw_max = samples[i];
        }
    }

    const float32_t average = (float32_t) sum / (float32_t) THD_SAMPLE_SIZE;
    result->raw_min = raw_min;
    result->raw_max = raw_max;
    result->raw_mean = average;

    for (uint32_t i = 0; i < THD_SAMPLE_SIZE; i++) {
        s_fft_input[i * 2U] = ((float32_t) samples[i] - average) * hanning_2048[i];
        s_fft_input[i * 2U + 1U] = 0.0f;
    }

    arm_cfft_f32(&arm_cfft_sR_f32_len2048, s_fft_input, 0, 1);
    arm_cmplx_mag_f32(s_fft_input, s_fft_output, THD_SAMPLE_SIZE);

    s_fft_output[0] /= (float32_t) THD_SAMPLE_SIZE;
    for (uint32_t i = 1; i < THD_SAMPLE_SIZE; i++) {
        s_fft_output[i] /= (float32_t) THD_SAMPLE_SIZE / 2.0f;
    }

    arm_max_f32(&s_fft_output[1], (THD_SAMPLE_SIZE / 2U) - 1U, &max_value, &max_index);
    max_index += 1U;

    const uint32_t positive_limit = THD_SAMPLE_SIZE / 2U;
    const float32_t fundamental_bin_fraction =
        interpolate_peak_bin(max_index, positive_limit, &max_value);

    result->fundamental_bin = (uint16_t) max_index;
    result->fundamental_bin_fraction = fundamental_bin_fraction;
    result->fundamental_amp = dft_amplitude_at_bin(samples, average, fundamental_bin_fraction);
    result->fundamental_hz = (fundamental_bin_fraction * config->sample_rate_hz) /
                             (float32_t) THD_SAMPLE_SIZE;
    result->valid = (max_index > 0U) && (result->fundamental_amp > 0.0f);

    if ((!result->valid) || (!config->harmonic_search_enabled)) {
        return;
    }

    float32_t harmonic_square_sum = 0.0f;
    for (uint32_t h = 0; h < THD_HARMONIC_COUNT; h++) {
        const uint32_t harmonic_order = h + 2U;
        const float32_t harmonic_center = fundamental_bin_fraction * (float32_t) harmonic_order;

        if ((harmonic_center <= 1.0f) || (harmonic_center >= ((float32_t) positive_limit - 1.0f))) {
            result->harmonic_amp[h] = 0.0f;
            result->harmonic_ratio[h] = 0.0f;
            continue;
        }

        const float32_t harmonic_amp = dft_amplitude_at_bin(samples, average, harmonic_center);

        result->harmonic_amp[h] = harmonic_amp;
        result->harmonic_ratio[h] = harmonic_amp / result->fundamental_amp;
        harmonic_square_sum += harmonic_amp * harmonic_amp;
    }

    result->thd_ratio = sqrtf(harmonic_square_sum) / result->fundamental_amp;
}
