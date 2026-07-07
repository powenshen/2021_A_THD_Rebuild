#include "all.h"
#include "arm_const_structs.h"

int32_t ave;
float32_t gFFTmaxValue;
uint16_t gFFTFreqIndex[5];
float32_t harmonic_magnitude[4];
float32_t THD;

static float32_t sample_rate_hz = 64000.0f;
static float32_t fundamental_hz;

static float32_t gFFTInput[ADC_SAMPLE_SIZE * 2U];
static float32_t gFFTOutput[ADC_SAMPLE_SIZE];

static void clear_result(void)
{
  gFFTmaxValue = 0.0f;
  fundamental_hz = 0.0f;
  gFFTFreqIndex[0] = 0U;

  for (uint32_t i = 0; i < 4U; ++i) {
    harmonic_magnitude[i] = 0.0f;
    gFFTFreqIndex[i + 1U] = 0U;
  }
}

static void find_max_in_range(uint16_t start_bin, uint16_t width, float32_t *max_value, uint16_t *max_index)
{
  float32_t local_max = 0.0f;
  uint32_t local_index = 0U;

  if (start_bin == 0U) {
    start_bin = 1U;
  }

  if (start_bin >= (ADC_SAMPLE_SIZE / 2U)) {
    *max_value = 0.0f;
    *max_index = 0U;
    return;
  }

  if (((uint32_t)start_bin + width) > (ADC_SAMPLE_SIZE / 2U)) {
    width = (uint16_t)((ADC_SAMPLE_SIZE / 2U) - start_bin);
  }

  if (width == 0U) {
    *max_value = 0.0f;
    *max_index = 0U;
    return;
  }

  arm_max_f32(&gFFTOutput[start_bin], width, &local_max, &local_index);
  *max_value = local_max;
  *max_index = (uint16_t)((uint32_t)start_bin + local_index);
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
  ave = 0;
  for (uint32_t i = 0; i < ADC_SAMPLE_SIZE; ++i) {
    ave += (int32_t)gADCSamples[i];
  }
  ave /= (int32_t)ADC_SAMPLE_SIZE;

  for (uint32_t i = 0; i < ADC_SAMPLE_SIZE; ++i) {
    gFFTInput[i * 2U] = ((float32_t)((int32_t)gADCSamples[i] - ave)) * hanning_2048[i];
    gFFTInput[(i * 2U) + 1U] = 0.0f;
  }

  arm_cfft_f32(&arm_cfft_sR_f32_len2048, gFFTInput, 0, 1);
  arm_cmplx_mag_f32(gFFTInput, gFFTOutput, ADC_SAMPLE_SIZE);

  gFFTOutput[0] /= (float32_t)ADC_SAMPLE_SIZE;
  for (uint32_t i = 1; i < ADC_SAMPLE_SIZE; ++i) {
    gFFTOutput[i] /= ((float32_t)ADC_SAMPLE_SIZE / 2.0f);
  }

  find_max_in_range(1U, (uint16_t)((ADC_SAMPLE_SIZE / 2U) - 1U), &gFFTmaxValue, &gFFTFreqIndex[0]);
  if (gFFTmaxValue < 1.0f) {
    clear_result();
    return;
  }

  fundamental_hz = ((float32_t)gFFTFreqIndex[0] * sample_rate_hz) / (float32_t)ADC_SAMPLE_SIZE;

  if (sample_rate_flag == 0U) {
    for (uint32_t i = 0; i < 4U; ++i) {
      harmonic_magnitude[i] = 0.0f;
      gFFTFreqIndex[i + 1U] = 0U;
    }
    return;
  }

  for (uint32_t i = 0; i < 4U; ++i) {
    uint32_t target_bin = (uint32_t)gFFTFreqIndex[0] * (i + 2U);
    uint16_t search_start;

    if (target_bin >= (ADC_SAMPLE_SIZE / 2U)) {
      harmonic_magnitude[i] = 0.0f;
      gFFTFreqIndex[i + 1U] = 0U;
      continue;
    }

    search_start = (target_bin > 10U) ? (uint16_t)(target_bin - 10U) : 1U;
    find_max_in_range(search_start, 21U, &harmonic_magnitude[i], &gFFTFreqIndex[i + 1U]);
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
