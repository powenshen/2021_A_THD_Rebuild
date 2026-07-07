#include "all.h"

int32_t ave;
float32_t gFFTmaxValue;
uint16_t gFFTFreqIndex[5];
float32_t harmonic_magnitude[4];
float32_t THD;

static float32_t sample_rate_hz = 64000.0f;
static float32_t fundamental_hz;
static float32_t window_sum;

static void calc_window_sum_once(void)
{
  if (window_sum > 0.0f) {
    return;
  }

  for (uint32_t i = 0; i < ADC_SAMPLE_SIZE; ++i) {
    window_sum += hanning_2048[i];
  }

  if (window_sum <= 0.0f) {
    window_sum = (float32_t)ADC_SAMPLE_SIZE;
  }
}

static float32_t goertzel_bin_magnitude(uint16_t bin)
{
  float32_t s0;
  float32_t s1 = 0.0f;
  float32_t s2 = 0.0f;
  float32_t coeff;
  float32_t power;
  float32_t omega;

  if ((bin == 0U) || (bin >= (ADC_SAMPLE_SIZE / 2U))) {
    return 0.0f;
  }

  omega = (2.0f * PI * (float32_t)bin) / (float32_t)ADC_SAMPLE_SIZE;
  coeff = 2.0f * cosf(omega);

  for (uint32_t i = 0; i < ADC_SAMPLE_SIZE; ++i) {
    float32_t sample = ((float32_t)((int32_t)gADCSamples[i] - ave)) * hanning_2048[i];
    s0 = sample + (coeff * s1) - s2;
    s2 = s1;
    s1 = s0;
  }

  power = (s1 * s1) + (s2 * s2) - (coeff * s1 * s2);
  if (power <= 0.0f) {
    return 0.0f;
  }

  return (2.0f * sqrtf(power)) / window_sum;
}

static uint16_t search_max_bin(uint16_t start_bin, uint16_t end_bin, float32_t *max_value)
{
  uint16_t max_bin = start_bin;
  float32_t local_max = 0.0f;

  if (start_bin == 0U) {
    start_bin = 1U;
  }
  if (end_bin >= (ADC_SAMPLE_SIZE / 2U)) {
    end_bin = (ADC_SAMPLE_SIZE / 2U) - 1U;
  }
  if (start_bin > end_bin) {
    if (max_value != NULL) {
      *max_value = 0.0f;
    }
    return 0U;
  }

  for (uint16_t bin = start_bin; bin <= end_bin; ++bin) {
    float32_t magnitude = goertzel_bin_magnitude(bin);
    if (magnitude > local_max) {
      local_max = magnitude;
      max_bin = bin;
    }
  }

  if (max_value != NULL) {
    *max_value = local_max;
  }
  return max_bin;
}

void thd_calc_set_sample_rate(float32_t value_hz)
{
  if (value_hz > 0.0f) {
    sample_rate_hz = value_hz;
  }
}

float32_t thd_calc_get_fundamental_hz(void)
{
  return fundamental_hz;
}

void fft(void)
{
  uint16_t expected_1khz_bin;
  uint16_t search_start;
  uint16_t search_end;

  calc_window_sum_once();

  ave = 0;
  for (uint32_t i = 0; i < ADC_SAMPLE_SIZE; ++i) {
    ave += (int32_t)gADCSamples[i];
  }
  ave /= (int32_t)ADC_SAMPLE_SIZE;

  /*
   * Phase 2 keeps the 21A-1 FFT/THD function boundary, but uses a compact
   * Goertzel bin search for the fixed 64 kS/s, 1 kHz bring-up target. This
   * avoids pulling CMSIS-DSP before the STM32 acquisition path is verified.
   */
  expected_1khz_bin = (uint16_t)(((1000.0f * (float32_t)ADC_SAMPLE_SIZE) / sample_rate_hz) + 0.5f);
  if (expected_1khz_bin < 4U) {
    expected_1khz_bin = 4U;
  }

  search_start = (expected_1khz_bin > 12U) ? (uint16_t)(expected_1khz_bin - 12U) : 1U;
  search_end = expected_1khz_bin + 12U;
  gFFTFreqIndex[0] = search_max_bin(search_start, search_end, &gFFTmaxValue);

  if (gFFTmaxValue < 1.0f) {
    gFFTmaxValue = 0.0f;
    fundamental_hz = 0.0f;
    for (uint32_t i = 0; i < 4U; ++i) {
      harmonic_magnitude[i] = 0.0f;
      gFFTFreqIndex[i + 1U] = 0U;
    }
    return;
  }

  fundamental_hz = ((float32_t)gFFTFreqIndex[0] * sample_rate_hz) / (float32_t)ADC_SAMPLE_SIZE;

  for (uint32_t i = 0; i < 4U; ++i) {
    uint16_t target_bin = (uint16_t)(gFFTFreqIndex[0] * (uint16_t)(i + 2U));
    uint16_t harmonic_start = (target_bin > 2U) ? (uint16_t)(target_bin - 2U) : 1U;
    uint16_t harmonic_end = target_bin + 2U;

    gFFTFreqIndex[i + 1U] = search_max_bin(harmonic_start, harmonic_end, &harmonic_magnitude[i]);
  }
}

void THD_calculation(void)
{
  float64_t mid_val = 0.0;

  for (uint32_t i = 0; i < 4U; ++i) {
    mid_val += (float64_t)harmonic_magnitude[i] * (float64_t)harmonic_magnitude[i];
  }

  if (gFFTmaxValue <= 0.0f) {
    THD = 0.0f;
  } else {
    THD = (float32_t)(sqrt(mid_val) / (float64_t)gFFTmaxValue);
  }
}
