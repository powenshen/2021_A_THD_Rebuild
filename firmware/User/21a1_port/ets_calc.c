#include "ets_calc.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

#ifndef PI
#define PI (3.14159265358979323846f)
#endif

static float32_t s_period_float[ETS_MAX_PHASE_POINTS];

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

bool ets_calc_u16_period_thd(const uint16_t *period_samples,
                             uint32_t sample_count,
                             EtsThdResult *result)
{
  if ((period_samples == NULL) || (sample_count > ETS_MAX_PHASE_POINTS)) {
    return false;
  }

  for (uint32_t i = 0; i < sample_count; ++i) {
    s_period_float[i] = (float32_t)period_samples[i];
  }

  return ets_calc_period_thd(s_period_float, sample_count, result);
}
