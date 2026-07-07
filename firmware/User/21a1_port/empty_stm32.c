#include "all.h"

uint16_t gADCSamples[ADC_SAMPLE_SIZE];
float32_t TIMER_val = 30.0f;
uint8_t fft_flag;
uint8_t receiveflag;
uint8_t sample_rate_flag;
float32_t THD_LOAD[4];

static volatile bool s_adc_done;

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

  sample_rate_flag = false;
  fft_flag = 4U;
  TIMER_val = 30.0f;
  s_adc_done = false;

  port_log("\r\n[21a1] lightweight STM32 port init\r\n");
  port_log("[21a1] Phase1 skeleton: waiting for ADC DMA capture\r\n");
  A21_StartCapture();
}

void A21_RunForever(void)
{
  while (1) {
    if (s_adc_done) {
      s_adc_done = false;
      port_timer_stop();

      if (fft_flag > 0U) {
        fft();
        THD_calculation();
        --fft_flag;
      }

      port_log("[21a1] capture complete\r\n");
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
