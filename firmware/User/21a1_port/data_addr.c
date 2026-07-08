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

#define THD_MAIN_LOBE_HALF_WIDTH (1U)
#define THD_CROSSING_FREQ_MIN_HZ (60000.0f)
#define THD_MIN_CROSSING_COUNT (8U)
#define THD_MAX_CROSSING_INTERVALS (384U)
#define THD_CROSSING_MAX_DIFF_HZ (35.0f)
#define THD_CROSSING_MAX_DIFF_RATIO (0.00035f)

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

static float32_t get_lobe_energy_magnitude(uint16_t center_bin, uint16_t half_width)
{
  float64_t energy = 0.0;
  uint32_t start_bin;
  uint32_t end_bin;

  if ((center_bin == 0U) || (center_bin >= (ADC_SAMPLE_SIZE / 2U))) {
    return 0.0f;
  }

  start_bin = (center_bin > half_width) ? ((uint32_t)center_bin - half_width) : 1U;
  end_bin = (uint32_t)center_bin + half_width;
  if (end_bin >= (ADC_SAMPLE_SIZE / 2U)) {
    end_bin = (ADC_SAMPLE_SIZE / 2U) - 1U;
  }

  for (uint32_t i = start_bin; i <= end_bin; ++i) {
    energy += (float64_t)gFFTOutput[i] * (float64_t)gFFTOutput[i];
  }

  return (float32_t)sqrt(energy);
}

static float32_t get_interpolated_peak_bin(uint16_t center_bin)
{
  float32_t left;
  float32_t center;
  float32_t right;
  float32_t denominator;
  float32_t delta;

  if ((center_bin <= 1U) || (center_bin >= ((ADC_SAMPLE_SIZE / 2U) - 1U))) {
    return (float32_t)center_bin;
  }

  left = gFFTOutput[center_bin - 1U];
  center = gFFTOutput[center_bin];
  right = gFFTOutput[center_bin + 1U];
  if ((left <= 0.0f) || (center <= 0.0f) || (right <= 0.0f)) {
    return (float32_t)center_bin;
  }

  left = logf(left);
  center = logf(center);
  right = logf(right);
  denominator = left - (2.0f * center) + right;
  if (fabsf(denominator) < 1.0e-12f) {
    return (float32_t)center_bin;
  }

  delta = 0.5f * (left - right) / denominator;
  if (delta > 0.5f) {
    delta = 0.5f;
  } else if (delta < -0.5f) {
    delta = -0.5f;
  }

  return (float32_t)center_bin + delta;
}

static float32_t get_rising_crossing_frequency(float32_t coarse_hz, int32_t midpoint)
{
  float32_t previous_crossing = -1000000.0f;
  float32_t intervals[THD_MAX_CROSSING_INTERVALS];
  float32_t min_gap_samples;
  uint32_t crossing_count = 0U;
  uint32_t interval_count = 0U;
  int32_t prev_value;

  if ((coarse_hz <= 0.0f) || (sample_rate_hz <= 0.0f)) {
    return 0.0f;
  }

  min_gap_samples = sample_rate_hz / (coarse_hz * 2.0f);
  if (min_gap_samples < 2.0f) {
    min_gap_samples = 2.0f;
  }

  prev_value = (int32_t)gADCSamples[0] - midpoint;
  for (uint32_t i = 1U; i < ADC_SAMPLE_SIZE; ++i) {
    int32_t current_value = (int32_t)gADCSamples[i] - midpoint;

    if ((prev_value < 0) && (current_value >= 0)) {
      float32_t crossing;
      float32_t denominator = (float32_t)(current_value - prev_value);

      if (fabsf(denominator) < 1.0e-6f) {
        crossing = (float32_t)i;
      } else {
        crossing = ((float32_t)(i - 1U)) +
                   ((float32_t)(-prev_value) / denominator);
      }

      if ((crossing - previous_crossing) >= min_gap_samples) {
        if ((crossing_count > 0U) && (interval_count < THD_MAX_CROSSING_INTERVALS)) {
          intervals[interval_count] = crossing - previous_crossing;
          ++interval_count;
        }
        previous_crossing = crossing;
        ++crossing_count;
      }
    }

    prev_value = current_value;
  }

  if ((crossing_count < THD_MIN_CROSSING_COUNT) || (interval_count == 0U)) {
    return 0.0f;
  }

  for (uint32_t i = 1U; i < interval_count; ++i) {
    float32_t value = intervals[i];
    uint32_t j = i;

    while ((j > 0U) && (intervals[j - 1U] > value)) {
      intervals[j] = intervals[j - 1U];
      --j;
    }
    intervals[j] = value;
  }

  if (interval_count & 1U) {
    return sample_rate_hz / intervals[interval_count / 2U];
  }

  return (2.0f * sample_rate_hz) /
         (intervals[(interval_count / 2U) - 1U] + intervals[interval_count / 2U]);
}

static bool is_plausible_frequency(float32_t candidate_hz, float32_t reference_hz)
{
  float32_t max_diff_hz;
  float32_t diff_hz;

  if ((candidate_hz <= 0.0f) || (reference_hz <= 0.0f)) {
    return false;
  }

  max_diff_hz = reference_hz * THD_CROSSING_MAX_DIFF_RATIO;
  if (max_diff_hz < THD_CROSSING_MAX_DIFF_HZ) {
    max_diff_hz = THD_CROSSING_MAX_DIFF_HZ;
  }

  diff_hz = fabsf(candidate_hz - reference_hz);
  return diff_hz <= max_diff_hz;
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
  gFFTmaxValue = get_lobe_energy_magnitude(gFFTFreqIndex[0], THD_MAIN_LOBE_HALF_WIDTH);

  fundamental_hz = (get_interpolated_peak_bin(gFFTFreqIndex[0]) * sample_rate_hz) /
                   (float32_t)ADC_SAMPLE_SIZE;
  if (fundamental_hz >= THD_CROSSING_FREQ_MIN_HZ) {
    float32_t crossing_hz = get_rising_crossing_frequency(fundamental_hz, ave);

    if (is_plausible_frequency(crossing_hz, fundamental_hz)) {
      fundamental_hz = crossing_hz;
    }
  }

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
    harmonic_magnitude[i] = get_lobe_energy_magnitude(gFFTFreqIndex[i + 1U], THD_MAIN_LOBE_HALF_WIDTH);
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
