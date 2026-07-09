#include "thd_algorithm.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

#include "arm_const_structs.h"
#include "arm_math.h"
#include "window.h"

static float32_t s_fft_input[THD_SAMPLE_SIZE * 2U];
static float32_t s_fft_output[THD_SAMPLE_SIZE];

void thd_algorithm_init(void)
{
}

static uint32_t clamp_bin_window_start(uint32_t center, uint32_t radius)
{
    if (center <= radius) {
        return 1U;
    }

    return center - radius;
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

    result->fundamental_bin = (uint16_t) max_index;
    result->fundamental_amp = max_value;
    result->fundamental_hz = ((float32_t) max_index * config->sample_rate_hz) /
                             (float32_t) THD_SAMPLE_SIZE;
    result->valid = (max_index > 0U) && (max_value > 0.0f);

    if ((!result->valid) || (!config->harmonic_search_enabled)) {
        return;
    }

    float32_t harmonic_square_sum = 0.0f;
    for (uint32_t h = 0; h < THD_HARMONIC_COUNT; h++) {
        const uint32_t harmonic_order = h + 2U;
        const uint32_t center = max_index * harmonic_order;

        if (center >= (THD_SAMPLE_SIZE / 2U)) {
            result->harmonic_amp[h] = 0.0f;
            result->harmonic_ratio[h] = 0.0f;
            continue;
        }

        uint32_t start = clamp_bin_window_start(center, 10U);
        uint32_t length = 21U;
        if ((start + length) > (THD_SAMPLE_SIZE / 2U)) {
            length = (THD_SAMPLE_SIZE / 2U) - start;
        }

        float32_t harmonic_amp = 0.0f;
        uint32_t local_index = 0;
        arm_max_f32(&s_fft_output[start], length, &harmonic_amp, &local_index);

        result->harmonic_amp[h] = harmonic_amp;
        result->harmonic_ratio[h] = harmonic_amp / max_value;
        harmonic_square_sum += harmonic_amp * harmonic_amp;
    }

    result->thd_ratio = sqrtf(harmonic_square_sum) / max_value;
}
