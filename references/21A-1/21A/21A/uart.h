#ifndef __UART_H
#define __UART_H



extern volatile uint8_t sendData;
extern float b[5];
extern int m;
extern char txbuf[25];
double convert1(double val) ;
float* get5parts(float NumF32, float *a);
void SendNumF32(float NumF32);
void sendstring(uint8_t Serial_number,const char *format,...);
void wave_rebuild();
void sendwave(uint8_t data);
#endif /* __WINDOW_H */