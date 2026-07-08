#include "ets_calc.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

#ifndef PI
#define PI (3.14159265358979323846f)
#endif

#define ETS_MAX_CROSSINGS (384U)

static float32_t calc_harmonic_magnitude(const float32_t *samples,
                                         uint32_t sample_count,
                                         uint32_t harmonic_order,
                                         float32_t dc_average)
{
  float32_t real_sum = 0.0f;
  float32_t imag_sum = 0.0f;

  for (uint32_t i = 0; i < sample_count; ++i) {
    float32_t phase = (2.0f * PI * (float32_t)harmonic_order * (float32_t)i) /
                      (float32_t)sample_count;
    float32_t value = samples[i] - dc_average;

    real_sum += value * cosf(phase);
    imag_sum -= value * sinf(phase);
  }

  return (2.0f * sqrtf((real_sum * real_sum) + (imag_sum * imag_sum))) /
         (float32_t)sample_count;
}

bool ets_calc_period_thd(const float32_t *period_samples,
                         uint32_t sample_count,
                         EtsThdResult *result)
{
  float32_t dc_sum = 0.0f;
  float32_t thd_sum = 0.0f;
  float32_t dc_average;

  if ((period_samples == NULL) || (result == NULL) || (sample_count < 16U)) {
    return false;
  }

  memset(result, 0, sizeof(*result));

  for (uint32_t i = 0; i < sample_count; ++i) {
    dc_sum += period_samples[i];
  }
  dc_average = dc_sum / (float32_t)sample_count;

  result->fundamental_magnitude = calc_harmonic_magnitude(period_samples,
                                                          sample_count,
                                                          1U,
                                                          dc_average);
  if (result->fundamental_magnitude <= 0.0f) {
    return false;
  }

  for (uint32_t i = 0; i < (ETS_HARMONIC_COUNT - 1U); ++i) {
    result->harmonic_magnitude[i] = calc_harmonic_magnitude(period_samples,
                                                            sample_count,
                                                            i + 2U,
                                                            dc_average);
    result->normalized_harmonic[i] =
        result->harmonic_magnitude[i] / result->fundamental_magnitude;
    thd_sum += result->normalized_harmonic[i] * result->normalized_harmonic[i];
  }

  result->thd = sqrtf(thd_sum);
  return true;
}

bool ets_calc_u16_crossing_fold_thd(const uint16_t *samples,
                                    uint32_t sample_count,
                                    uint32_t phase_points,
                                    EtsThdResult *result)
{
  static float32_t crossing_index[ETS_MAX_CROSSINGS];
  float32_t real_sum[ETS_HARMONIC_COUNT] = {0.0f};
  float32_t imag_sum[ETS_HARMONIC_COUNT] = {0.0f};
  float32_t average = 0.0f;
  uint32_t crossing_count = 0U;
  uint32_t used_count = 0U;
  float32_t thd_sum = 0.0f;

  if ((samples == NULL) || (result == NULL) ||
      (sample_count < 32U) ||
      (phase_points < 16U)) {
    return false;
  }

  (void)phase_points;

  for (uint32_t i = 0; i < sample_count; ++i) {
    average += (float32_t)samples[i];
  }
  average /= (float32_t)sample_count;

  for (uint32_t i = 1; i < sample_count; ++i) {
    float32_t prev = (float32_t)samples[i - 1U] - average;
    float32_t curr = (float32_t)samples[i] - average;

    if ((prev < 0.0f) && (curr >= 0.0f) && (crossing_count < ETS_MAX_CROSSINGS)) {
      float32_t denom = curr - prev;
      float32_t frac = (denom != 0.0f) ? (-prev / denom) : 0.0f;
      crossing_index[crossing_count] = (float32_t)(i - 1U) + frac;
      ++crossing_count;
    }
  }

  if (crossing_count < 3U) {
    return false;
  }

  memset(result, 0, sizeof(*result));

  for (uint32_t c = 0; c < (crossing_count - 1U); ++c) {
    float32_t start = crossing_index[c];
    float32_t end = crossing_index[c + 1U];
    float32_t width = end - start;
    uint32_t first_sample;
    uint32_t last_sample;

    if (width <= 2.0f) {
      continue;
    }

    first_sample = (uint32_t)ceilf(start);
    last_sample = (uint32_t)floorf(end);
    if (last_sample >= sample_count) {
      last_sample = sample_count - 1U;
    }

    for (uint32_t i = first_sample; i <= last_sample; ++i) {
      float32_t phase = ((float32_t)i - start) / width;
      float32_t value = (float32_t)samples[i] - average;

      if ((phase < 0.0f) || (phase >= 1.0f)) {
        continue;
      }

      for (uint32_t order = 1U; order <= ETS_HARMONIC_COUNT; ++order) {
        float32_t angle = 2.0f * PI * (float32_t)order * phase;
        real_sum[order - 1U] += value * cosf(angle);
        imag_sum[order - 1U] -= value * sinf(angle);
      }
      ++used_count;
    }
  }

  if (used_count < 32U) {
    return false;
  }

  result->fundamental_magnitude =
      (2.0f * sqrtf((real_sum[0] * real_sum[0]) + (imag_sum[0] * imag_sum[0]))) /
      (float32_t)used_count;
  if (result->fundamental_magnitude <= 0.0f) {
    return false;
  }

  for (uint32_t i = 0; i < (ETS_HARMONIC_COUNT - 1U); ++i) {
    uint32_t order_index = i + 1U;
    result->harmonic_magnitude[i] =
        (2.0f * sqrtf((real_sum[order_index] * real_sum[order_index]) +
                      (imag_sum[order_index] * imag_sum[order_index]))) /
        (float32_t)used_count;
    result->normalized_harmonic[i] =
        result->harmonic_magnitude[i] / result->fundamental_magnitude;
    thd_sum += result->normalized_harmonic[i] * result->normalized_harmonic[i];
  }

  result->thd = sqrtf(thd_sum);
  return true;
}
