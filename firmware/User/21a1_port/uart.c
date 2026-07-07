#include "all.h"

volatile uint8_t sendData = 0U;
float b[5];
int m = 0;

double convert1(double val)
{
  char buffer[32];
  (void)snprintf(buffer, sizeof(buffer), "%.*g", 4, val);
  return atof(buffer);
}

float *get5parts(float NumF32, float *a)
{
  int flag = 1;
  float base;
  int index = 0;
  int base_enlarged;

  if (a == NULL) {
    return NULL;
  }

  if (NumF32 < 0.0f) {
    flag = -1;
  }

  base = (float)convert1(fabs((double)NumF32));
  if (base >= 10.0f) {
    while (base >= 10.0f) {
      ++index;
      base /= 10.0f;
    }
  }
  if ((base < 1.0f) && (base != 0.0f)) {
    while (base < 1.0f) {
      --index;
      base *= 10.0f;
    }
  }
  if (base == 0.0f) {
    index = 0;
  }

  base_enlarged = (int)(base * 1000.0f);
  a[1] = (float)(base_enlarged % 256);
  a[0] = (float)((base_enlarged - (int)a[1]) / 256);
  a[2] = (float)((flag + 1) / 2);
  a[3] = (float)abs(index);
  a[4] = (float)((index >= 0) ? 1 : 0);
  return a;
}

void SendNumF32(float NumF32)
{
  if (get5parts(NumF32, b) == NULL) {
    return;
  }

  for (m = 0; m <= 4; ++m) {
    sendData = (uint8_t)b[m];
    port_uart0_write_byte(sendData);
  }
  m = 0;
}

void wave_rebuild(void)
{
  float32_t wave;

  for (int i = 0; i < 1024; ++i) {
    port_uart1_write_byte(0xEEU);
    port_uart1_write_byte(0xB1U);
    port_uart1_write_byte(0x33U);
    port_uart1_write_byte(0x00U);
    port_uart1_write_byte(0x00U);
    port_uart1_write_byte(0x00U);
    port_uart1_write_byte(0x09U);
    port_uart1_write_byte(0x00U);
    port_uart1_write_byte(0xFFU);
    port_uart1_write_byte(0xFCU);
    port_uart1_write_byte(0xFFU);
    port_uart1_write_byte(0xFFU);

    wave = sinf((2.0f * PI / 1024.0f) * (float)i);
    wave += harmonic_magnitude[0] * sinf((2.0f * PI / 1024.0f) * (float)i * 2.0f);
    wave += harmonic_magnitude[1] * sinf((2.0f * PI / 1024.0f) * (float)i * 3.0f);
    wave += harmonic_magnitude[2] * sinf((2.0f * PI / 1024.0f) * (float)i * 4.0f);
    wave += harmonic_magnitude[3] * sinf((2.0f * PI / 1024.0f) * (float)i * 5.0f);
    wave *= 70.0f;
    gADCSamples[i] = (uint16_t)(wave + 127.0f);
  }
}

void sendstring(uint8_t Serial_number, const char *format, ...)
{
  va_list args;
  char buffer[64];
  char *str = buffer;

  va_start(args, format);
  (void)vsnprintf(buffer, sizeof(buffer), format, args);
  va_end(args);

  port_uart1_write_byte(0xEEU);
  port_uart1_write_byte(0xB1U);
  port_uart1_write_byte(0x10U);
  port_uart1_write_byte(0x00U);
  port_uart1_write_byte(0x00U);
  port_uart1_write_byte(0x00U);
  port_uart1_write_byte(Serial_number);
  while (*str != '\0') {
    port_uart1_write_byte((uint8_t)*str++);
  }
  port_uart1_write_byte(0xFFU);
  port_uart1_write_byte(0xFCU);
  port_uart1_write_byte(0xFFU);
  port_uart1_write_byte(0xFFU);
}

void sendwave(uint8_t data)
{
  port_uart1_write_byte(0xEEU);
  port_uart1_write_byte(0xB1U);
  port_uart1_write_byte(0x32U);
  port_uart1_write_byte(0x00U);
  port_uart1_write_byte(0x00U);
  port_uart1_write_byte(0x00U);
  port_uart1_write_byte(0x09U);
  port_uart1_write_byte(0x00U);
  port_uart1_write_byte(0x00U);
  port_uart1_write_byte(0x01U);
  port_uart1_write_byte(data);
  port_uart1_write_byte(0xFFU);
  port_uart1_write_byte(0xFCU);
  port_uart1_write_byte(0xFFU);
  port_uart1_write_byte(0xFFU);
}
