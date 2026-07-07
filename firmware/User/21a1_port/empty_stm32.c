#include "all.h"

uint16_t gADCSamples[ADC_SAMPLE_SIZE];
float32_t TIMER_val = 30.0f;
uint8_t fft_flag;
uint8_t receiveflag;
uint8_t sample_rate_flag;
float32_t THD_LOAD[4];

static volatile bool s_adc_done;
static uint32_t s_frame_count;

static uint32_t scale_u32(float32_t value, float32_t scale)
{
  if (value <= 0.0f) {
    return 0U;
  }
  return (uint32_t)((value * scale) + 0.5f);
}

static void A21_LogMeasurement(void)
{
  char line[192];
  uint32_t freq_x100 = scale_u32(thd_calc_get_fundamental_hz(), 100.0f);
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
                 "[21a1] frame=%lu f=%lu.%02luHz bin=%u amp=%lu.%03luadc "
                 "h2=%lu.%03lu h3=%lu.%03lu h4=%lu.%03lu h5=%lu.%03lu "
                 "THD=%lu.%02lu%%\r\n",
                 (unsigned long)s_frame_count,
                 (unsigned long)(freq_x100 / 100U), (unsigned long)(freq_x100 % 100U),
                 (unsigned int)gFFTFreqIndex[0],
                 (unsigned long)(amp_x1000 / 1000U), (unsigned long)(amp_x1000 % 1000U),
                 (unsigned long)(h2_x1000 / 1000U), (unsigned long)(h2_x1000 % 1000U),
                 (unsigned long)(h3_x1000 / 1000U), (unsigned long)(h3_x1000 % 1000U),
                 (unsigned long)(h4_x1000 / 1000U), (unsigned long)(h4_x1000 % 1000U),
                 (unsigned long)(h5_x1000 / 1000U), (unsigned long)(h5_x1000 % 1000U),
                 (unsigned long)(thd_percent_x100 / 100U),
                 (unsigned long)(thd_percent_x100 % 100U));
  port_log(line);
}

static void A21_StartCapture(void)
{
  s_adc_done = false;
  port_timer_stop();
  port_adc_stop();
  if (port_adc_start_dma(gADCSamples, ADC_SAMPLE_SIZE) == HAL_OK) {
    port_timer_start();
  } else {
    port_log("[21a1] adc dma start failed\r\n");
  }
}

void A21_Init(const Stm32PortConfig *config)
{
  port_init(config);
  if (config != NULL) {
    thd_calc_set_sample_rate(port_timer_get_sample_rate());
  }

  sample_rate_flag = false;
  fft_flag = 4U;
  TIMER_val = 30.0f;
  s_adc_done = false;
  s_frame_count = 0U;

  port_log("\r\n[21a1] lightweight STM32 port init\r\n");
  port_log("[21a1] Phase2 fixed-rate 1kHz THD loop\r\n");
  A21_StartCapture();
}

void A21_RunForever(void)
{
  while (1) {
    if (s_adc_done) {
      s_adc_done = false;
      port_timer_stop();

      ++s_frame_count;
      fft();
      THD_calculation();
      A21_LogMeasurement();

      port_led_toggle();
      A21_StartCapture();
    }
  }
}

void A21_OnAdcConvCplt(ADC_HandleTypeDef *hadc)
{
  (void)hadc;
  s_adc_done = true;
}
