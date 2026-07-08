#include "all.h"

volatile uint8_t sendData = 0U;
float b[5];
int m = 0;

#ifndef A21_ENABLE_PHONE_BINARY
#define A21_ENABLE_PHONE_BINARY (0U)
#endif

#ifndef A21_ENABLE_PHONE_TEXT
#define A21_ENABLE_PHONE_TEXT (1U)
#endif

#ifndef A21_ENABLE_LCD_HMI
#define A21_ENABLE_LCD_HMI (0U)
#endif

#define A21_LCD_WAVE_POINTS (1024U)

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

static uint8_t clamp_wave_u8(float32_t value)
{
  if (value <= 0.0f) {
    return 0U;
  }
  if (value >= 255.0f) {
    return 255U;
  }
  return (uint8_t)(value + 0.5f);
}

static uint32_t scale_for_text(float32_t value, float32_t scale)
{
  if (value <= 0.0f) {
    return 0U;
  }
  return (uint32_t)((value * scale) + 0.5f);
}

static void send_phone_text_frame(float32_t fundamental_hz,
                                  float32_t sample_rate_hz,
                                  float32_t fundamental_magnitude,
                                  const float32_t normalized_harmonics[4],
                                  float32_t thd)
{
#if A21_ENABLE_PHONE_TEXT
  char line[160];
  uint32_t freq_x100 = scale_for_text(fundamental_hz, 100.0f);
  uint32_t fs_x100 = scale_for_text(sample_rate_hz, 100.0f);
  uint32_t amp_x1000 = scale_for_text(fundamental_magnitude, 1000.0f);
  uint32_t thd_x100 = scale_for_text(thd, 10000.0f);
  uint32_t h2_x1000 = scale_for_text(normalized_harmonics[0], 1000.0f);
  uint32_t h3_x1000 = scale_for_text(normalized_harmonics[1], 1000.0f);
  uint32_t h4_x1000 = scale_for_text(normalized_harmonics[2], 1000.0f);
  uint32_t h5_x1000 = scale_for_text(normalized_harmonics[3], 1000.0f);

  (void)snprintf(line, sizeof(line),
                 "$A21,%lu.%02lu,%lu.%02lu,%lu.%03lu,%lu.%03lu,%lu.%03lu,"
                 "%lu.%03lu,%lu.%03lu,%lu.%02lu\r\n",
                 (unsigned long)(freq_x100 / 100U), (unsigned long)(freq_x100 % 100U),
                 (unsigned long)(fs_x100 / 100U), (unsigned long)(fs_x100 % 100U),
                 (unsigned long)(amp_x1000 / 1000U), (unsigned long)(amp_x1000 % 1000U),
                 (unsigned long)(h2_x1000 / 1000U), (unsigned long)(h2_x1000 % 1000U),
                 (unsigned long)(h3_x1000 / 1000U), (unsigned long)(h3_x1000 % 1000U),
                 (unsigned long)(h4_x1000 / 1000U), (unsigned long)(h4_x1000 % 1000U),
                 (unsigned long)(h5_x1000 / 1000U), (unsigned long)(h5_x1000 % 1000U),
                 (unsigned long)(thd_x100 / 100U), (unsigned long)(thd_x100 % 100U));
  port_log(line);
#else
  (void)fundamental_hz;
  (void)sample_rate_hz;
  (void)fundamental_magnitude;
  (void)normalized_harmonics;
  (void)thd;
#endif
}

static void send_phone_binary_frame(float32_t fundamental_hz,
                                    float32_t sample_rate_hz,
                                    float32_t fundamental_magnitude,
                                    const float32_t normalized_harmonics[4],
                                    float32_t thd)
{
  (void)fundamental_hz;

#if A21_ENABLE_PHONE_BINARY
  SendNumF32(normalized_harmonics[0]);
  SendNumF32(normalized_harmonics[1]);
  SendNumF32(normalized_harmonics[2]);
  SendNumF32(normalized_harmonics[3]);
  SendNumF32(thd * 100.0f);
  SendNumF32(fundamental_magnitude);
  SendNumF32(sample_rate_hz);
#else
  (void)sample_rate_hz;
  (void)fundamental_magnitude;
  (void)normalized_harmonics;
  (void)thd;
#endif
}

static void send_lcd_text_frame(float32_t fundamental_hz,
                                float32_t sample_rate_hz,
                                float32_t fundamental_magnitude,
                                const float32_t normalized_harmonics[4],
                                float32_t thd)
{
#if A21_ENABLE_LCD_HMI
  sendstring(10U, "1");
  sendstring(11U, "%.3f", (double)normalized_harmonics[0]);
  sendstring(12U, "%.3f", (double)normalized_harmonics[1]);
  sendstring(13U, "%.3f", (double)normalized_harmonics[2]);
  sendstring(14U, "%.3f", (double)normalized_harmonics[3]);
  sendstring(20U, "%.2f%%", (double)(thd * 100.0f));
  sendstring(21U, "%.1fHz", (double)fundamental_hz);
  sendstring(22U, "%.0fS/s", (double)sample_rate_hz);
  sendstring(23U, "%.1f", (double)fundamental_magnitude);
#else
  (void)fundamental_hz;
  (void)sample_rate_hz;
  (void)fundamental_magnitude;
  (void)normalized_harmonics;
  (void)thd;
#endif
}

static void send_lcd_rebuilt_wave(const float32_t normalized_harmonics[4])
{
#if A21_ENABLE_LCD_HMI
  for (uint32_t i = 0U; i < A21_LCD_WAVE_POINTS; ++i) {
    float32_t phase = (2.0f * PI * (float32_t)i) / (float32_t)A21_LCD_WAVE_POINTS;
    float32_t wave = sinf(phase);

    wave += normalized_harmonics[0] * sinf(phase * 2.0f);
    wave += normalized_harmonics[1] * sinf(phase * 3.0f);
    wave += normalized_harmonics[2] * sinf(phase * 4.0f);
    wave += normalized_harmonics[3] * sinf(phase * 5.0f);
    sendwave(clamp_wave_u8((wave * 70.0f) + 127.0f));
  }
#else
  (void)normalized_harmonics;
#endif
}

void A21_OutputMeasurement(float32_t fundamental_hz,
                           float32_t sample_rate_hz,
                           float32_t fundamental_magnitude,
                           const float32_t normalized_harmonics[4],
                           float32_t thd)
{
  float32_t safe_harmonics[4] = {0.0f, 0.0f, 0.0f, 0.0f};

  if (normalized_harmonics != NULL) {
    for (uint32_t i = 0U; i < 4U; ++i) {
      safe_harmonics[i] = normalized_harmonics[i];
    }
  }

  send_phone_text_frame(fundamental_hz,
                        sample_rate_hz,
                        fundamental_magnitude,
                        safe_harmonics,
                        thd);
  send_phone_binary_frame(fundamental_hz,
                          sample_rate_hz,
                          fundamental_magnitude,
                          safe_harmonics,
                          thd);
  send_lcd_text_frame(fundamental_hz,
                      sample_rate_hz,
                      fundamental_magnitude,
                      safe_harmonics,
                      thd);
  send_lcd_rebuilt_wave(safe_harmonics);
}
