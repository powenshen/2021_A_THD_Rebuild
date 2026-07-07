#include "stm32_port.h"

#include <stddef.h>

static Stm32PortConfig s_port;
static bool s_port_ready;

static uint32_t port_strlen_limited(const char *text, uint32_t max_len)
{
  uint32_t len = 0U;

  if (text == NULL) {
    return 0U;
  }

  while ((text[len] != '\0') && (len < max_len)) {
    ++len;
  }

  return len;
}

void port_init(const Stm32PortConfig *config)
{
  ADC_ChannelConfTypeDef adc_channel = {0};

  if (config == NULL) {
    return;
  }

  s_port = *config;
  s_port_ready = true;

  if (s_port.hadc != NULL) {
    adc_channel.Channel = ADC_CHANNEL_12;
    adc_channel.Rank = ADC_REGULAR_RANK_1;
    adc_channel.SamplingTime = ADC_SAMPLETIME_1CYCLE_5;
    (void)HAL_ADC_ConfigChannel(s_port.hadc, &adc_channel);
  }

  if ((s_port.sample_rate_hz > 0.0f) && (s_port.htim_trigger != NULL)) {
    (void)port_timer_set_sample_rate(s_port.sample_rate_hz);
  }
}

HAL_StatusTypeDef port_adc_start_dma(uint16_t *buffer, uint32_t length)
{
  if (!s_port_ready || (s_port.hadc == NULL) || (buffer == NULL) || (length == 0U)) {
    return HAL_ERROR;
  }

  return HAL_ADC_Start_DMA(s_port.hadc, (uint32_t *)buffer, length);
}

void port_adc_stop(void)
{
  if (s_port_ready && (s_port.hadc != NULL)) {
    (void)HAL_ADC_Stop_DMA(s_port.hadc);
  }
}

HAL_StatusTypeDef port_timer_set_sample_rate(float sample_rate_hz)
{
  uint32_t pclk1;
  uint32_t timer_clk;
  uint32_t prescaler;
  uint32_t period;
  uint32_t total_ticks;
  float actual_sample_rate_hz;

  if (!s_port_ready || (s_port.htim_trigger == NULL) || (sample_rate_hz <= 0.0f)) {
    return HAL_ERROR;
  }

  pclk1 = HAL_RCC_GetPCLK1Freq();
  timer_clk = pclk1;
  if ((RCC->CFGR & RCC_CFGR_PPRE1) != RCC_CFGR_PPRE1_DIV1) {
    timer_clk *= 2U;
  }

  total_ticks = (uint32_t)(((float)timer_clk / sample_rate_hz) + 0.5f);
  if (total_ticks == 0U) {
    total_ticks = 1U;
  }

  prescaler = (total_ticks + 65535U) / 65536U;
  if (prescaler == 0U) {
    prescaler = 1U;
  }
  if (prescaler > 65536U) {
    prescaler = 65536U;
  }

  period = (uint32_t)(((float)timer_clk / ((float)prescaler * sample_rate_hz)) + 0.5f);
  if (period == 0U) {
    period = 1U;
  }
  if (period > 65536U) {
    period = 65536U;
  }

  __HAL_TIM_DISABLE(s_port.htim_trigger);
  __HAL_TIM_SET_PRESCALER(s_port.htim_trigger, prescaler - 1U);
  __HAL_TIM_SET_AUTORELOAD(s_port.htim_trigger, period - 1U);
  __HAL_TIM_SET_COUNTER(s_port.htim_trigger, 0U);

  actual_sample_rate_hz = (float)timer_clk / ((float)prescaler * (float)period);
  s_port.sample_rate_hz = actual_sample_rate_hz;
  return HAL_OK;
}

float port_timer_get_sample_rate(void)
{
  return s_port.sample_rate_hz;
}

void port_timer_start(void)
{
  if (s_port_ready && (s_port.htim_trigger != NULL)) {
    (void)HAL_TIM_Base_Start(s_port.htim_trigger);
  }
}

void port_timer_stop(void)
{
  if (s_port_ready && (s_port.htim_trigger != NULL)) {
    (void)HAL_TIM_Base_Stop(s_port.htim_trigger);
  }
}

HAL_StatusTypeDef port_uart_start_rx_it(uint8_t *data)
{
  if (!s_port_ready || (s_port.huart0 == NULL) || (data == NULL)) {
    return HAL_ERROR;
  }

  HAL_NVIC_SetPriority(USART1_IRQn, 1U, 0U);
  HAL_NVIC_EnableIRQ(USART1_IRQn);

  return HAL_UART_Receive_IT(s_port.huart0, data, 1U);
}

bool port_uart_poll_byte(uint8_t *data)
{
  if (!s_port_ready || (s_port.huart0 == NULL) || (data == NULL)) {
    return false;
  }

  if (__HAL_UART_GET_FLAG(s_port.huart0, UART_FLAG_RXNE) == RESET) {
    return false;
  }

  *data = (uint8_t)(s_port.huart0->Instance->DR & 0xFFU);
  return true;
}

void port_uart0_write_byte(uint8_t data)
{
  if (s_port_ready && (s_port.huart0 != NULL)) {
    (void)HAL_UART_Transmit(s_port.huart0, &data, 1U, 100U);
  }
}

void port_uart1_write_byte(uint8_t data)
{
  UART_HandleTypeDef *huart = NULL;

  if (!s_port_ready) {
    return;
  }

  huart = (s_port.huart1 != NULL) ? s_port.huart1 : s_port.huart0;
  if (huart != NULL) {
    (void)HAL_UART_Transmit(huart, &data, 1U, 100U);
  }
}

void port_log(const char *text)
{
  uint32_t len;

  if (!s_port_ready || (s_port.huart0 == NULL)) {
    return;
  }

  len = port_strlen_limited(text, 240U);
  if (len > 0U) {
    (void)HAL_UART_Transmit(s_port.huart0, (uint8_t *)text, (uint16_t)len, 1000U);
  }
}

void port_led_set(bool on)
{
  if (s_port_ready && (s_port.led_port != NULL)) {
    HAL_GPIO_WritePin(s_port.led_port, s_port.led_pin, on ? GPIO_PIN_SET : GPIO_PIN_RESET);
  }
}

void port_led_toggle(void)
{
  if (s_port_ready && (s_port.led_port != NULL)) {
    HAL_GPIO_TogglePin(s_port.led_port, s_port.led_pin);
  }
}
