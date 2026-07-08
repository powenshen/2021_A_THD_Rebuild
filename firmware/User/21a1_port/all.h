#ifndef ALL_H
#define ALL_H

#include <math.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "arm_math.h"
#include "a21_lcd_ui.h"
#include "ets_calc.h"
#include "stm32_port.h"
#include "uart.h"
#include "window.h"

#ifndef PI
#define PI (3.14159265358979323846f)
#endif

#define ADC_SAMPLE_SIZE (2048U)

extern uint16_t gADCSamples[ADC_SAMPLE_SIZE];
extern float32_t gFFTmaxValue;
extern uint16_t gFFTFreqIndex[5];
extern float32_t harmonic_magnitude[4];
extern float32_t THD;
extern float32_t TIMER_val;
extern uint8_t sample_rate_flag;

void thd_calc_set_sample_rate(float32_t sample_rate_hz);
float32_t thd_calc_get_fundamental_hz(void);
void fft(void);
void THD_calculation(void);

void A21_Init(const Stm32PortConfig *config);
void A21_RunForever(void);
void A21_OnAdcConvCplt(ADC_HandleTypeDef *hadc);
void A21_OnUartRx(UART_HandleTypeDef *huart);

#endif /* ALL_H */
