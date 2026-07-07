#ifndef ALL_H
#define ALL_H
#include "all.h"
#include "ti/driverlib/dl_flashctl.h"
#include "ti/devices/msp/m0p/mspm0g350x.h"
#include "ti/driverlib/dl_adc12.h"
#include "ti/driverlib/dl_dma.h"
#include "ti_msp_dl_config.h"
#include "arm_math.h"
#include "window.h"
#include "arm_const_structs.h"
#include <stdio.h>
#include "ti/driverlib/dl_timera.h"
#include <math.h>
#include <complex.h>
#include <stdlib.h>
#include "uart.h"
#include "string.h"
#include <stdarg.h>
void fft();
//void THD_after_goertzel(uint16_t *window, uint16_t *gFFTmaxFreqIndex, float32_t *harmonic_wave_magnitude);
void THD_calculation();
#define ADC_SAMPLE_SIZE (2048)
extern uint16_t gADCSamples[ADC_SAMPLE_SIZE];
extern float32_t gFFTmaxValue;
extern uint16_t gFFTFreqIndex[5];
extern float32_t harmonic_magnitude[4];
extern float32_t THD;
extern float32_t TIMER_val;
extern uint8_t sample_rate_flag;
#endif