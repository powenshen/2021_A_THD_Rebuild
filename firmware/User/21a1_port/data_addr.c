#include "all.h"

int32_t ave;
float32_t gFFTmaxValue;
uint16_t gFFTFreqIndex[5];
float32_t harmonic_magnitude[4];
float32_t THD;

static float32_t sample_rate_hz = 64000.0f;

static float32_t absf32(float32_t value)
{
  return (value < 0.0f) ? -value : value;
}

void fft(void)
{
  uint16_t max_index = 1U;
  float32_t max_value = 0.0f;

  ave = 0;
  for (uint32_t i = 0; i < ADC_SAMPLE_SIZE; ++i) {
    ave += (int32_t)gADCSamples[i];
  }
  ave /= (int32_t)ADC_SAMPLE_SIZE;

  /*
   * Phase 1 keeps the 21A-1 function boundary but does not pull CMSIS-DSP yet.
   * Phase 2 should replace this placeholder with the original 2048-point FFT
   * flow from data_addr.c.
   */
  for (uint16_t i = 1U; i < (ADC_SAMPLE_SIZE / 2U); ++i) {
    float32_t magnitude = absf32((float32_t)((int32_t)gADCSamples[i] - ave));
    if (magnitude > max_value) {
      max_value = magnitude;
      max_index = i;
    }
  }

  gFFTmaxValue = (max_value > 1.0f) ? max_value : 1.0f;
  gFFTFreqIndex[0] = max_index;
  for (uint32_t i = 0; i < 4U; ++i) {
    harmonic_magnitude[i] = 0.0f;
    gFFTFreqIndex[i + 1U] = 0U;
  }

  (void)sample_rate_hz;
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
