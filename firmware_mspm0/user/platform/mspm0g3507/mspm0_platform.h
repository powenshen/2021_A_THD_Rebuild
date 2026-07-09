#ifndef MSPM0_PLATFORM_H
#define MSPM0_PLATFORM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "thd_algorithm.h"

typedef enum {
    MSPM0_PLATFORM_UART_LOG = 0,
    MSPM0_PLATFORM_UART_AUX = 1
} mspm0_platform_uart_t;

void mspm0_platform_init(void);
void mspm0_platform_start_capture(uint16_t *buffer, size_t sample_count);
void mspm0_platform_stop_capture(void);
float mspm0_platform_set_sample_rate(float sample_rate_hz);
float mspm0_platform_get_sample_rate(void);
void mspm0_platform_uart_write(mspm0_platform_uart_t uart, const uint8_t *data, size_t len);
void mspm0_platform_uart_write_string(mspm0_platform_uart_t uart, const char *text);
bool mspm0_platform_i2c_write(uint8_t address_7bit, const uint8_t *data, size_t len);

void thd_app_on_capture_complete(void);
void thd_app_on_uart_rx(uint8_t byte);

#endif
