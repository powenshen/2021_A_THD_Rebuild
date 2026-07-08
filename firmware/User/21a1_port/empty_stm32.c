#include "all.h"

#define A21_START_BYTE (88U)
#define A21_ESTIMATE_SAMPLE_RATE_HZ (750000.0f)
#define A21_MIN_SAMPLE_RATE_HZ (64000.0f)
#define A21_MAX_SAMPLE_RATE_HZ (750000.0f)
#define A21_ESTIMATE_FRAME_COUNT (7U)
#define A21_ESTIMATE_MIN_VALID_COUNT (4U)
#define A21_ESTIMATE_CLUSTER_WIDTH_HZ (40.0f)
#define A21_MEASURE_FRAME_COUNT (4U)
#define A21_IDLE_LED_PERIOD_MS (500U)
#define A21_REQUIRED_HARMONIC_ORDER (5U)
#define A21_SEQ_ENABLE_THRESHOLD_HZ (70000.0f)
#define A21_SEQ_PHASE_POINTS (ETS_DEFAULT_PHASE_POINTS)
#define A21_SEQ_CAPTURE_POINTS (ETS_MAX_PHASE_POINTS)

typedef enum {
  A21_STATE_IDLE = 0,
  A21_STATE_ESTIMATE_FREQ,
  A21_STATE_MEASURE_FRAMES,
  A21_STATE_SEQ_FRAME,
} A21_State;

uint16_t gADCSamples[ADC_SAMPLE_SIZE];
float32_t TIMER_val = 30.0f;
uint8_t fft_flag;
uint8_t receiveflag;
uint8_t sample_rate_flag;
float32_t THD_LOAD[4];

static volatile bool s_adc_done;
static volatile bool s_start_requested;
static uint8_t s_uart_rx_byte;
static uint32_t s_frame_count;
static uint32_t s_estimate_count;
static uint32_t s_seq_sample_count;
static float32_t s_estimate_hz[A21_ESTIMATE_FRAME_COUNT];
static float32_t s_seq_fundamental_hz;
static float32_t s_seq_phase_step_cycles;
static uint32_t s_idle_led_tick_ms;
static A21_State s_state;

static uint32_t scale_u32(float32_t value, float32_t scale)
{
  if (value <= 0.0f) {
    return 0U;
  }
  return (uint32_t)((value * scale) + 0.5f);
}

static float32_t clamp_f32(float32_t value, float32_t min_value, float32_t max_value)
{
  if (value < min_value) {
    return min_value;
  }
  if (value > max_value) {
    return max_value;
  }
  return value;
}

static float32_t get_median_f32(float32_t *values, uint32_t count)
{
  for (uint32_t i = 1U; i < count; ++i) {
    float32_t value = values[i];
    uint32_t j = i;

    while ((j > 0U) && (values[j - 1U] > value)) {
      values[j] = values[j - 1U];
      --j;
    }
    values[j] = value;
  }

  return values[count / 2U];
}

static bool get_filtered_estimate_hz(float32_t *estimate_hz)
{
  float32_t sorted[A21_ESTIMATE_FRAME_COUNT];
  uint32_t best_start = 0U;
  uint32_t best_count = 0U;
  float32_t best_width = 1000000000.0f;

  if (estimate_hz == NULL) {
    return false;
  }

  for (uint32_t i = 0U; i < A21_ESTIMATE_FRAME_COUNT; ++i) {
    sorted[i] = s_estimate_hz[i];
  }
  (void)get_median_f32(sorted, A21_ESTIMATE_FRAME_COUNT);

  for (uint32_t start = 0U; start < A21_ESTIMATE_FRAME_COUNT; ++start) {
    uint32_t end = start;

    while ((end + 1U) < A21_ESTIMATE_FRAME_COUNT) {
      if ((sorted[end + 1U] - sorted[start]) > A21_ESTIMATE_CLUSTER_WIDTH_HZ) {
        break;
      }
      ++end;
    }

    if (((end - start + 1U) > best_count) ||
        (((end - start + 1U) == best_count) &&
         ((sorted[end] - sorted[start]) < best_width))) {
      best_start = start;
      best_count = end - start + 1U;
      best_width = sorted[end] - sorted[start];
    }
  }

  if (best_count < A21_ESTIMATE_MIN_VALID_COUNT) {
    return false;
  }

  for (uint32_t i = 0U; i < best_count; ++i) {
    sorted[i] = sorted[best_start + i];
  }
  *estimate_hz = get_median_f32(sorted, best_count);
  return true;
}

static uint32_t get_measurable_harmonic_order(float32_t fundamental_hz, float32_t sample_rate_hz)
{
  float32_t nyquist_hz;

  if ((fundamental_hz <= 0.0f) || (sample_rate_hz <= 0.0f)) {
    return 0U;
  }

  nyquist_hz = sample_rate_hz / 2.0f;
  return (uint32_t)(nyquist_hz / fundamental_hz);
}

static float32_t get_sequential_sample_rate(float32_t fundamental_hz)
{
  return fundamental_hz /
         (1.0f + (1.0f / (float32_t)A21_SEQ_PHASE_POINTS));
}

static void get_normalized_harmonics(float32_t normalized_harmonics[4])
{
  for (uint32_t i = 0U; i < 4U; ++i) {
    normalized_harmonics[i] = 0.0f;
  }

  if (gFFTmaxValue <= 0.0f) {
    return;
  }

  for (uint32_t i = 0U; i < 4U; ++i) {
    normalized_harmonics[i] = harmonic_magnitude[i] / gFFTmaxValue;
  }
}

static void A21_LogMeasurement(const char *prefix)
{
  char line[256];
  float32_t fundamental_hz = thd_calc_get_fundamental_hz();
  float32_t sample_rate_hz = port_timer_get_sample_rate();
  uint32_t measurable_harmonic_order = get_measurable_harmonic_order(fundamental_hz, sample_rate_hz);
  const char *valid_text = (measurable_harmonic_order >= A21_REQUIRED_HARMONIC_ORDER) ? "full" : "partial";
  uint32_t freq_x100 = scale_u32(thd_calc_get_fundamental_hz(), 100.0f);
  uint32_t fs_x100 = scale_u32(port_timer_get_sample_rate(), 100.0f);
  uint32_t amp_x1000 = scale_u32(gFFTmaxValue, 1000.0f);
  uint32_t thd_percent_x100 = scale_u32(THD, 10000.0f);
  uint32_t h2_x1000 = 0U;
  uint32_t h3_x1000 = 0U;
  uint32_t h4_x1000 = 0U;
  uint32_t h5_x1000 = 0U;

  if (gFFTmaxValue > 0.0f) {
    h2_x1000 = scale_u32(harmonic_magnitude[0] / gFFTmaxValue, 1000.0f);
    h3_x1000 = scale_u32(harmonic_magnitude[1] / gFFTmaxValue, 1000.0f);
    h4_x1000 = scale_u32(harmonic_magnitude[2] / gFFTmaxValue, 1000.0f);
    h5_x1000 = scale_u32(harmonic_magnitude[3] / gFFTmaxValue, 1000.0f);
  }

  (void)snprintf(line, sizeof(line),
                 "[21a1] %s frame=%lu f=%lu.%02luHz fs=%lu.%02luHz "
                 "bin=%u amp=%lu.%03luadc h2=%lu.%03lu h3=%lu.%03lu "
                 "h4=%lu.%03lu h5=%lu.%03lu THD=%lu.%02lu%% hmax=%lu valid=%s\r\n",
                 prefix,
                 (unsigned long)s_frame_count,
                 (unsigned long)(freq_x100 / 100U), (unsigned long)(freq_x100 % 100U),
                 (unsigned long)(fs_x100 / 100U), (unsigned long)(fs_x100 % 100U),
                 (unsigned int)gFFTFreqIndex[0],
                 (unsigned long)(amp_x1000 / 1000U), (unsigned long)(amp_x1000 % 1000U),
                 (unsigned long)(h2_x1000 / 1000U), (unsigned long)(h2_x1000 % 1000U),
                 (unsigned long)(h3_x1000 / 1000U), (unsigned long)(h3_x1000 % 1000U),
                 (unsigned long)(h4_x1000 / 1000U), (unsigned long)(h4_x1000 % 1000U),
                 (unsigned long)(h5_x1000 / 1000U), (unsigned long)(h5_x1000 % 1000U),
                 (unsigned long)(thd_percent_x100 / 100U),
                 (unsigned long)(thd_percent_x100 % 100U),
                 (unsigned long)measurable_harmonic_order,
                 valid_text);
  port_log(line);
}

static void A21_LogSeqResult(const EtsThdResult *result)
{
  char line[256];
  uint32_t freq_x100 = scale_u32(s_seq_fundamental_hz, 100.0f);
  uint32_t fs_x100 = scale_u32(port_timer_get_sample_rate(), 100.0f);
  uint32_t amp_x1000 = scale_u32(result->fundamental_magnitude, 1000.0f);
  uint32_t thd_percent_x100 = scale_u32(result->thd, 10000.0f);
  uint32_t h2_x1000 = scale_u32(result->normalized_harmonic[0], 1000.0f);
  uint32_t h3_x1000 = scale_u32(result->normalized_harmonic[1], 1000.0f);
  uint32_t h4_x1000 = scale_u32(result->normalized_harmonic[2], 1000.0f);
  uint32_t h5_x1000 = scale_u32(result->normalized_harmonic[3], 1000.0f);

  (void)snprintf(line, sizeof(line),
                 "[21a1] seq-final frame=%lu f=%lu.%02luHz fs=%lu.%02luHz "
                 "amp=%lu.%03luadc h2=%lu.%03lu h3=%lu.%03lu "
                 "h4=%lu.%03lu h5=%lu.%03lu THD=%lu.%02lu%% phase=%lu valid=seq\r\n",
                 (unsigned long)s_frame_count,
                 (unsigned long)(freq_x100 / 100U), (unsigned long)(freq_x100 % 100U),
                 (unsigned long)(fs_x100 / 100U), (unsigned long)(fs_x100 % 100U),
                 (unsigned long)(amp_x1000 / 1000U), (unsigned long)(amp_x1000 % 1000U),
                 (unsigned long)(h2_x1000 / 1000U), (unsigned long)(h2_x1000 % 1000U),
                 (unsigned long)(h3_x1000 / 1000U), (unsigned long)(h3_x1000 % 1000U),
                 (unsigned long)(h4_x1000 / 1000U), (unsigned long)(h4_x1000 % 1000U),
                 (unsigned long)(h5_x1000 / 1000U), (unsigned long)(h5_x1000 % 1000U),
                 (unsigned long)(thd_percent_x100 / 100U),
                 (unsigned long)(thd_percent_x100 % 100U),
                 (unsigned long)s_seq_sample_count);
  port_log(line);
}

static void A21_StartCaptureLength(uint32_t sample_count)
{
  s_adc_done = false;
  port_timer_stop();
  port_adc_stop();
  if (sample_count > ADC_SAMPLE_SIZE) {
    sample_count = ADC_SAMPLE_SIZE;
  }
  if (port_adc_start_dma(gADCSamples, sample_count) == HAL_OK) {
    port_timer_start();
  } else {
    s_state = A21_STATE_IDLE;
    port_log("[21a1] adc dma start failed\r\n");
  }
}

static void A21_StartCapture(void)
{
  A21_StartCaptureLength(ADC_SAMPLE_SIZE);
}

static void A21_StartMeasurement(void)
{
  memset(THD_LOAD, 0, sizeof(THD_LOAD));
  sample_rate_flag = false;
  fft_flag = A21_MEASURE_FRAME_COUNT;
  THD = 0.0f;
  TIMER_val = 30.0f;
  s_frame_count = 0U;
  s_estimate_count = 0U;
  s_seq_sample_count = A21_SEQ_CAPTURE_POINTS;
  s_seq_fundamental_hz = 0.0f;
  s_seq_phase_step_cycles = 0.0f;
  s_state = A21_STATE_ESTIMATE_FREQ;

  (void)port_timer_set_sample_rate(A21_ESTIMATE_SAMPLE_RATE_HZ);
  thd_calc_set_sample_rate(port_timer_get_sample_rate());
  port_log("[21a1] start measurement\r\n");
  A21_LcdShowMeasuring();
  A21_StartCapture();
}

static void A21_HandleReceivedByte(uint8_t data)
{
  receiveflag = data;
  if (receiveflag == A21_START_BYTE) {
    s_start_requested = true;
  }
}

static void A21_HandleEstimateFrame(void)
{
  float32_t fundamental_hz;
  float32_t target_sample_rate_hz;

  ++s_frame_count;
  fft();
  fundamental_hz = thd_calc_get_fundamental_hz();
  A21_LogMeasurement("estimate");

  if (fundamental_hz <= 0.0f) {
    s_state = A21_STATE_IDLE;
    port_log("[21a1] no fundamental detected\r\n");
    return;
  }

  if (s_estimate_count < A21_ESTIMATE_FRAME_COUNT) {
    s_estimate_hz[s_estimate_count] = fundamental_hz;
    ++s_estimate_count;
  }

  if (s_estimate_count < A21_ESTIMATE_FRAME_COUNT) {
    A21_StartCapture();
    return;
  }

  if (!get_filtered_estimate_hz(&fundamental_hz)) {
    s_estimate_count = 0U;
    port_log("[21a1] estimate unstable retry\r\n");
    A21_StartCapture();
    return;
  }
  s_seq_fundamental_hz = fundamental_hz;

  if (fundamental_hz > A21_SEQ_ENABLE_THRESHOLD_HZ) {
    target_sample_rate_hz = get_sequential_sample_rate(fundamental_hz);
    if (port_timer_set_sample_rate(target_sample_rate_hz) != HAL_OK) {
      s_state = A21_STATE_IDLE;
      port_log("[21a1] timer sequential sample rate update failed\r\n");
      return;
    }

    thd_calc_set_sample_rate(port_timer_get_sample_rate());
    s_seq_sample_count = A21_SEQ_CAPTURE_POINTS;
    s_seq_phase_step_cycles = fundamental_hz / port_timer_get_sample_rate();
    sample_rate_flag = false;
    s_state = A21_STATE_SEQ_FRAME;
    port_log("[21a1] seq capture\r\n");
    A21_StartCaptureLength(s_seq_sample_count);
    return;
  }

  target_sample_rate_hz = clamp_f32(fundamental_hz * 64.0f,
                                    A21_MIN_SAMPLE_RATE_HZ,
                                    A21_MAX_SAMPLE_RATE_HZ);
  if (port_timer_set_sample_rate(target_sample_rate_hz) != HAL_OK) {
    s_state = A21_STATE_IDLE;
    port_log("[21a1] timer sample rate update failed\r\n");
    return;
  }

  thd_calc_set_sample_rate(port_timer_get_sample_rate());
  sample_rate_flag = true;
  fft_flag = A21_MEASURE_FRAME_COUNT;
  s_state = A21_STATE_MEASURE_FRAMES;
  A21_StartCapture();
}

static void A21_HandleMeasureFrame(void)
{
  uint32_t frame_index;

  ++s_frame_count;
  fft();
  THD_calculation();

  frame_index = A21_MEASURE_FRAME_COUNT - (uint32_t)fft_flag;
  if (frame_index < A21_MEASURE_FRAME_COUNT) {
    THD_LOAD[frame_index] = THD;
  }

  A21_LogMeasurement("measure");

  if (fft_flag > 0U) {
    --fft_flag;
  }

  if (fft_flag > 0U) {
    A21_StartCapture();
    return;
  }

  THD = (THD_LOAD[0] + THD_LOAD[1] + THD_LOAD[2] + THD_LOAD[3]) / 4.0f;
  A21_LogMeasurement("final");
  {
    float32_t normalized_harmonics[4];

    get_normalized_harmonics(normalized_harmonics);
    A21_LcdShowResult(thd_calc_get_fundamental_hz(),
                      port_timer_get_sample_rate(),
                      gFFTmaxValue,
                      normalized_harmonics,
                      THD,
                      gADCSamples,
                      ADC_SAMPLE_SIZE,
                      false);
    A21_OutputMeasurement(thd_calc_get_fundamental_hz(),
                          port_timer_get_sample_rate(),
                          gFFTmaxValue,
                          normalized_harmonics,
                          THD);
  }
  port_led_toggle();
  s_state = A21_STATE_IDLE;
}

static void A21_HandleSeqFrame(void)
{
  EtsThdResult result;

  ++s_frame_count;
  if (!ets_calc_u16_phase_thd(gADCSamples,
                              s_seq_sample_count,
                              s_seq_phase_step_cycles,
                              &result)) {
    s_state = A21_STATE_IDLE;
    port_log("[21a1] seq calculation failed\r\n");
    return;
  }

  gFFTmaxValue = result.fundamental_magnitude;
  for (uint32_t i = 0; i < (ETS_HARMONIC_COUNT - 1U); ++i) {
    harmonic_magnitude[i] = result.harmonic_magnitude[i];
  }
  THD = result.thd;

  A21_LogSeqResult(&result);
  A21_LcdShowResult(s_seq_fundamental_hz,
                    port_timer_get_sample_rate(),
                    result.fundamental_magnitude,
                    result.normalized_harmonic,
                    result.thd,
                    gADCSamples,
                    s_seq_sample_count,
                    true);
  A21_OutputMeasurement(s_seq_fundamental_hz,
                        port_timer_get_sample_rate(),
                        result.fundamental_magnitude,
                        result.normalized_harmonic,
                        result.thd);
  port_led_toggle();
  s_state = A21_STATE_IDLE;
}

void A21_Init(const Stm32PortConfig *config)
{
  port_init(config);
  A21_LcdInit();
  A21_LcdShowReady();
  if (config != NULL) {
    thd_calc_set_sample_rate(port_timer_get_sample_rate());
  }

  sample_rate_flag = false;
  fft_flag = A21_MEASURE_FRAME_COUNT;
  TIMER_val = 30.0f;
  s_adc_done = false;
  s_start_requested = false;
  s_frame_count = 0U;
  s_estimate_count = 0U;
  s_seq_sample_count = A21_SEQ_CAPTURE_POINTS;
  s_seq_fundamental_hz = 0.0f;
  s_seq_phase_step_cycles = 0.0f;
  s_idle_led_tick_ms = HAL_GetTick();
  s_state = A21_STATE_IDLE;

  port_log("\r\n[21a1] STM32 phase3 ready\r\n");
  port_log("[21a1] send byte 88 / 0x58 / X to start one measurement\r\n");
  if (port_uart_start_rx_it(&s_uart_rx_byte) != HAL_OK) {
    port_log("[21a1] uart rx start failed\r\n");
  }
}

void A21_RunForever(void)
{
  while (1) {
    uint8_t polled_byte;

    if (port_uart_poll_byte(&polled_byte)) {
      A21_HandleReceivedByte(polled_byte);
      (void)port_uart_start_rx_it(&s_uart_rx_byte);
    }

    if (s_start_requested) {
      s_start_requested = false;
      if (s_state == A21_STATE_IDLE) {
        A21_StartMeasurement();
      } else {
        port_log("[21a1] measurement busy\r\n");
      }
    }

    if (!s_adc_done) {
      if ((s_state == A21_STATE_IDLE) &&
          ((HAL_GetTick() - s_idle_led_tick_ms) >= A21_IDLE_LED_PERIOD_MS)) {
        s_idle_led_tick_ms = HAL_GetTick();
        port_led_toggle();
      }
      continue;
    }

    s_adc_done = false;
    port_timer_stop();

    if (s_state == A21_STATE_ESTIMATE_FREQ) {
      A21_HandleEstimateFrame();
    } else if (s_state == A21_STATE_MEASURE_FRAMES) {
      A21_HandleMeasureFrame();
    } else if (s_state == A21_STATE_SEQ_FRAME) {
      A21_HandleSeqFrame();
    } else {
      port_adc_stop();
    }
  }
}

void A21_OnAdcConvCplt(ADC_HandleTypeDef *hadc)
{
  (void)hadc;
  s_adc_done = true;
}

void A21_OnUartRx(UART_HandleTypeDef *huart)
{
  (void)huart;

  A21_HandleReceivedByte(s_uart_rx_byte);

  (void)port_uart_start_rx_it(&s_uart_rx_byte);
}
