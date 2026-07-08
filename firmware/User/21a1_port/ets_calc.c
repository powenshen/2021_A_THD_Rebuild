#include "ets_calc.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

#ifndef PI
#define PI (3.14159265358979323846f)
#endif

static float32_t s_period_float[ETS_MAX_PHASE_POINTS];

#define ETS_LS_PARAM_COUNT (1U + (2U * ETS_HARMONIC_COUNT))

static float32_t s_normal_matrix[ETS_LS_PARAM_COUNT][ETS_LS_PARAM_COUNT + 1U];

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

static float32_t wrap_cycles(float32_t cycles)
{
  cycles = cycles - floorf(cycles);
  if (cycles < 0.0f) {
    cycles += 1.0f;
  }
  return cycles;
}

static bool solve_normal_equations(float32_t coeff[ETS_LS_PARAM_COUNT])
{
  for (uint32_t pivot = 0U; pivot < ETS_LS_PARAM_COUNT; ++pivot) {
    uint32_t pivot_row = pivot;
    float32_t pivot_abs = fabsf(s_normal_matrix[pivot][pivot]);

    for (uint32_t row = pivot + 1U; row < ETS_LS_PARAM_COUNT; ++row) {
      float32_t value_abs = fabsf(s_normal_matrix[row][pivot]);
      if (value_abs > pivot_abs) {
        pivot_abs = value_abs;
        pivot_row = row;
      }
    }

    if (pivot_abs < 1.0e-6f) {
      return false;
    }

    if (pivot_row != pivot) {
      for (uint32_t col = pivot; col <= ETS_LS_PARAM_COUNT; ++col) {
        float32_t temp = s_normal_matrix[pivot][col];
        s_normal_matrix[pivot][col] = s_normal_matrix[pivot_row][col];
        s_normal_matrix[pivot_row][col] = temp;
      }
    }

    for (uint32_t row = pivot + 1U; row < ETS_LS_PARAM_COUNT; ++row) {
      float32_t factor = s_normal_matrix[row][pivot] / s_normal_matrix[pivot][pivot];
      s_normal_matrix[row][pivot] = 0.0f;
      for (uint32_t col = pivot + 1U; col <= ETS_LS_PARAM_COUNT; ++col) {
        s_normal_matrix[row][col] -= factor * s_normal_matrix[pivot][col];
      }
    }
  }

  for (int32_t row = (int32_t)ETS_LS_PARAM_COUNT - 1; row >= 0; --row) {
    float32_t sum = s_normal_matrix[row][ETS_LS_PARAM_COUNT];
    for (uint32_t col = (uint32_t)row + 1U; col < ETS_LS_PARAM_COUNT; ++col) {
      sum -= s_normal_matrix[row][col] * coeff[col];
    }
    coeff[row] = sum / s_normal_matrix[row][row];
  }

  return true;
}

bool ets_calc_phase_thd(const float32_t *samples,
                        uint32_t sample_count,
                        float32_t phase_step_cycles,
                        EtsThdResult *result)
{
  float32_t coeff[ETS_LS_PARAM_COUNT] = {0.0f};
  float32_t basis[ETS_LS_PARAM_COUNT];
  float32_t thd_sum = 0.0f;

  if ((samples == NULL) || (result == NULL) ||
      (sample_count < ETS_LS_PARAM_COUNT) ||
      (sample_count > ETS_MAX_PHASE_POINTS) ||
      (phase_step_cycles <= 0.0f)) {
    return false;
  }

  memset(result, 0, sizeof(*result));
  memset(s_normal_matrix, 0, sizeof(s_normal_matrix));

  for (uint32_t i = 0U; i < sample_count; ++i) {
    float32_t phase_cycles = wrap_cycles((float32_t)i * phase_step_cycles);
    float32_t theta = 2.0f * PI * phase_cycles;

    basis[0] = 1.0f;
    for (uint32_t harmonic = 1U; harmonic <= ETS_HARMONIC_COUNT; ++harmonic) {
      float32_t harmonic_theta = theta * (float32_t)harmonic;
      basis[(2U * harmonic) - 1U] = cosf(harmonic_theta);
      basis[2U * harmonic] = sinf(harmonic_theta);
    }

    for (uint32_t row = 0U; row < ETS_LS_PARAM_COUNT; ++row) {
      for (uint32_t col = row; col < ETS_LS_PARAM_COUNT; ++col) {
        s_normal_matrix[row][col] += basis[row] * basis[col];
      }
      s_normal_matrix[row][ETS_LS_PARAM_COUNT] += basis[row] * samples[i];
    }
  }

  for (uint32_t row = 0U; row < ETS_LS_PARAM_COUNT; ++row) {
    for (uint32_t col = row + 1U; col < ETS_LS_PARAM_COUNT; ++col) {
      s_normal_matrix[col][row] = s_normal_matrix[row][col];
    }
    s_normal_matrix[row][row] += 1.0e-6f * (float32_t)sample_count;
  }

  if (!solve_normal_equations(coeff)) {
    return false;
  }

  result->fundamental_magnitude =
      sqrtf((coeff[1] * coeff[1]) + (coeff[2] * coeff[2]));
  if (result->fundamental_magnitude <= 0.0f) {
    return false;
  }

  for (uint32_t i = 0U; i < (ETS_HARMONIC_COUNT - 1U); ++i) {
    uint32_t harmonic = i + 2U;
    float32_t cos_coeff = coeff[(2U * harmonic) - 1U];
    float32_t sin_coeff = coeff[2U * harmonic];

    result->harmonic_magnitude[i] =
        sqrtf((cos_coeff * cos_coeff) + (sin_coeff * sin_coeff));
    result->normalized_harmonic[i] =
        result->harmonic_magnitude[i] / result->fundamental_magnitude;
    thd_sum += result->normalized_harmonic[i] * result->normalized_harmonic[i];
  }

  result->thd = sqrtf(thd_sum);
  return true;
}

bool ets_calc_u16_phase_thd(const uint16_t *samples,
                            uint32_t sample_count,
                            float32_t phase_step_cycles,
                            EtsThdResult *result)
{
  if ((samples == NULL) || (sample_count > ETS_MAX_PHASE_POINTS)) {
    return false;
  }

  for (uint32_t i = 0U; i < sample_count; ++i) {
    s_period_float[i] = (float32_t)samples[i];
  }

  return ets_calc_phase_thd(s_period_float,
                            sample_count,
                            phase_step_cycles,
                            result);
}
