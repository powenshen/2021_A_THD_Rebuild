#ifndef UART_H
#define UART_H

#include <stdint.h>

#include "arm_math.h"

extern volatile uint8_t sendData;
extern float b[5];
extern int m;

double convert1(double val);
float *get5parts(float NumF32, float *a);
void SendNumF32(float NumF32);
void sendstring(uint8_t Serial_number, const char *format, ...);
void wave_rebuild(void);
void sendwave(uint8_t data);
void A21_OutputMeasurement(float32_t fundamental_hz,
                           float32_t sample_rate_hz,
                           float32_t fundamental_magnitude,
                           const float32_t normalized_harmonics[4],
                           float32_t thd);

#endif /* UART_H */
