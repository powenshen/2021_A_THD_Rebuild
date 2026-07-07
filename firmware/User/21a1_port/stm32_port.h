#ifndef STM32_PORT_H
#define STM32_PORT_H

#include <stdbool.h>
#include <stdint.h>

#include "stm32f1xx_hal.h"

typedef struct {
  ADC_HandleTypeDef *hadc;
  TIM_HandleTypeDef *htim_trigger;
  UART_HandleTypeDef *huart0;
  UART_HandleTypeDef *huart1;
  GPIO_TypeDef *led_port;
  uint16_t led_pin;
  float sample_rate_hz;
} Stm32PortConfig;

void port_init(const Stm32PortConfig *config);
HAL_StatusTypeDef port_adc_start_dma(uint16_t *buffer, uint32_t length);
void port_adc_stop(void);
HAL_StatusTypeDef port_timer_set_sample_rate(float sample_rate_hz);
float port_timer_get_sample_rate(void);
void port_timer_start(void);
void port_timer_stop(void);
HAL_StatusTypeDef port_uart_start_rx_it(uint8_t *data);
bool port_uart_poll_byte(uint8_t *data);
void port_uart0_write_byte(uint8_t data);
void port_uart1_write_byte(uint8_t data);
void port_log(const char *text);
void port_led_set(bool on);
void port_led_toggle(void);

#endif /* STM32_PORT_H */
