#ifndef UART_H
#define UART_H

#include <stdint.h>

extern volatile uint8_t sendData;
extern float b[5];
extern int m;

double convert1(double val);
float *get5parts(float NumF32, float *a);
void SendNumF32(float NumF32);
void sendstring(uint8_t Serial_number, const char *format, ...);
void wave_rebuild(void);
void sendwave(uint8_t data);

#endif /* UART_H */
