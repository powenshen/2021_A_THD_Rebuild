#include "a21_lcd_ui.h"

#include <math.h>
#include <stdbool.h>
#include <stdio.h>

#include "bsp_lcd.h"

#define A21_LCD_WAVE_X        (8U)
#define A21_LCD_WAVE_Y        (132U)
#define A21_LCD_WAVE_W        (304U)
#define A21_LCD_WAVE_H        (92U)

#ifndef PI
#define PI (3.14159265358979323846f)
#endif

static bool s_lcd_ready;

static uint32_t scale_u32_lcd(float32_t value, float32_t scale)
{
  if (value <= 0.0f) {
    return 0U;
  }
  return (uint32_t)((value * scale) + 0.5f);
}

static int32_t clamp_i32(int32_t value, int32_t min_value, int32_t max_value)
{
  if (value < min_value) {
    return min_value;
  }
  if (value > max_value) {
    return max_value;
  }
  return value;
}

static void draw_header(const char *status)
{
  BSP_LCD_FillRect(0U, 0U, BSP_LCD_GetWidth(), 26U, BSP_LCD_COLOR_NAVY);
  BSP_LCD_DrawString(8U, 6U, "THD METER", BSP_LCD_COLOR_WHITE, BSP_LCD_COLOR_NAVY, 2U);
  BSP_LCD_DrawString(206U, 6U, status, BSP_LCD_COLOR_YELLOW, BSP_LCD_COLOR_NAVY, 2U);
}

static void draw_fixed_layout(void)
{
  BSP_LCD_FillScreen(BSP_LCD_COLOR_BLACK);
  draw_header("READY");

  BSP_LCD_DrawString(8U, 36U, "F", BSP_LCD_COLOR_CYAN, BSP_LCD_COLOR_BLACK, 2U);
  BSP_LCD_DrawString(154U, 36U, "FS", BSP_LCD_COLOR_CYAN, BSP_LCD_COLOR_BLACK, 2U);
  BSP_LCD_DrawString(8U, 62U, "THD", BSP_LCD_COLOR_GREEN, BSP_LCD_COLOR_BLACK, 3U);
  BSP_LCD_DrawString(8U, 100U, "H2", BSP_LCD_COLOR_ORANGE, BSP_LCD_COLOR_BLACK, 2U);
  BSP_LCD_DrawString(82U, 100U, "H3", BSP_LCD_COLOR_ORANGE, BSP_LCD_COLOR_BLACK, 2U);
  BSP_LCD_DrawString(156U, 100U, "H4", BSP_LCD_COLOR_ORANGE, BSP_LCD_COLOR_BLACK, 2U);
  BSP_LCD_DrawString(230U, 100U, "H5", BSP_LCD_COLOR_ORANGE, BSP_LCD_COLOR_BLACK, 2U);

  BSP_LCD_DrawRect(A21_LCD_WAVE_X,
                   A21_LCD_WAVE_Y,
                   A21_LCD_WAVE_W,
                   A21_LCD_WAVE_H,
                   BSP_LCD_COLOR_DARK_GRAY);
}

static void draw_value(uint16_t x,
                       uint16_t y,
                       uint16_t width,
                       const char *text,
                       uint16_t color,
                       uint8_t scale)
{
  BSP_LCD_FillRect(x, y, width, (uint16_t)(8U * scale), BSP_LCD_COLOR_BLACK);
  BSP_LCD_DrawString(x, y, text, color, BSP_LCD_COLOR_BLACK, scale);
}

static float32_t rebuilt_wave_value(float32_t phase,
                                    const float32_t normalized_harmonics[4])
{
  float32_t value = sinf(phase);

  if (normalized_harmonics != NULL) {
    value += normalized_harmonics[0] * sinf(phase * 2.0f);
    value += normalized_harmonics[1] * sinf(phase * 3.0f);
    value += normalized_harmonics[2] * sinf(phase * 4.0f);
    value += normalized_harmonics[3] * sinf(phase * 5.0f);
  }

  return value;
}

static uint16_t rebuilt_wave_to_y(float32_t value, float32_t max_abs)
{
  int32_t center_y = (int32_t)A21_LCD_WAVE_Y + ((int32_t)A21_LCD_WAVE_H / 2);
  int32_t usable_half_h = ((int32_t)A21_LCD_WAVE_H / 2) - 6;
  int32_t y;

  if (max_abs < 0.05f) {
    max_abs = 1.0f;
  }

  y = center_y - (int32_t)(((value / max_abs) * (float32_t)usable_half_h) + 0.5f);
  y = clamp_i32(y, (int32_t)A21_LCD_WAVE_Y + 2,
                (int32_t)A21_LCD_WAVE_Y + (int32_t)A21_LCD_WAVE_H - 3);
  return (uint16_t)y;
}

static void clear_wave_area(void)
{
  BSP_LCD_FillRect((uint16_t)(A21_LCD_WAVE_X + 1U),
                   (uint16_t)(A21_LCD_WAVE_Y + 1U),
                   (uint16_t)(A21_LCD_WAVE_W - 2U),
                   (uint16_t)(A21_LCD_WAVE_H - 2U),
                   BSP_LCD_COLOR_BLACK);
  BSP_LCD_DrawRect(A21_LCD_WAVE_X,
                   A21_LCD_WAVE_Y,
                   A21_LCD_WAVE_W,
                   A21_LCD_WAVE_H,
                   BSP_LCD_COLOR_DARK_GRAY);
  BSP_LCD_DrawLine((uint16_t)(A21_LCD_WAVE_X + 1U),
                   (uint16_t)(A21_LCD_WAVE_Y + A21_LCD_WAVE_H / 2U),
                   (uint16_t)(A21_LCD_WAVE_X + A21_LCD_WAVE_W - 2U),
                   (uint16_t)(A21_LCD_WAVE_Y + A21_LCD_WAVE_H / 2U),
                   BSP_LCD_COLOR_DARK_GRAY);
}

static void draw_rebuilt_one_period_wave(const float32_t normalized_harmonics[4])
{
  float32_t max_abs = 0.0f;
  uint16_t prev_x = A21_LCD_WAVE_X + 2U;
  uint16_t prev_y;

  clear_wave_area();

  for (uint32_t px = 0U; px < (A21_LCD_WAVE_W - 4U); ++px) {
    float32_t phase = (2.0f * PI * (float32_t)px) / (float32_t)(A21_LCD_WAVE_W - 5U);
    float32_t value = rebuilt_wave_value(phase, normalized_harmonics);
    float32_t abs_value = fabsf(value);

    if (abs_value > max_abs) {
      max_abs = abs_value;
    }
  }

  prev_y = rebuilt_wave_to_y(rebuilt_wave_value(0.0f, normalized_harmonics), max_abs);
  for (uint32_t px = 1U; px < (A21_LCD_WAVE_W - 4U); ++px) {
    float32_t phase = (2.0f * PI * (float32_t)px) / (float32_t)(A21_LCD_WAVE_W - 5U);
    uint16_t x = (uint16_t)(A21_LCD_WAVE_X + 2U + px);
    uint16_t y = rebuilt_wave_to_y(rebuilt_wave_value(phase, normalized_harmonics), max_abs);

    BSP_LCD_DrawLine(prev_x, prev_y, x, y, BSP_LCD_COLOR_CYAN);
    prev_x = x;
    prev_y = y;
  }
}

void A21_LcdInit(void)
{
  BSP_LCD_Init();
  s_lcd_ready = true;
  draw_fixed_layout();
}

void A21_LcdShowReady(void)
{
  if (!s_lcd_ready) {
    return;
  }
  draw_header("READY");
}

void A21_LcdShowMeasuring(void)
{
  if (!s_lcd_ready) {
    return;
  }
  draw_header("MEAS");
}

void A21_LcdShowResult(float32_t fundamental_hz,
                       float32_t sample_rate_hz,
                       float32_t fundamental_magnitude,
                       const float32_t normalized_harmonics[4],
                       float32_t thd,
                       const uint16_t *samples,
                       uint32_t sample_count,
                       bool sequential_samples)
{
  char line[32];
  uint32_t f_x10;
  uint32_t fs_x10;
  uint32_t thd_x100;
  uint32_t h_x1000;

  if (!s_lcd_ready) {
    return;
  }

  draw_header("DONE");

  f_x10 = scale_u32_lcd(fundamental_hz, 10.0f);
  fs_x10 = scale_u32_lcd(sample_rate_hz, 10.0f);
  thd_x100 = scale_u32_lcd(thd, 10000.0f);

  (void)snprintf(line, sizeof(line), "%lu.%luHZ",
                 (unsigned long)(f_x10 / 10U),
                 (unsigned long)(f_x10 % 10U));
  draw_value(32U, 36U, 112U, line, BSP_LCD_COLOR_WHITE, 2U);

  (void)snprintf(line, sizeof(line), "%lu.%lu",
                 (unsigned long)(fs_x10 / 10U),
                 (unsigned long)(fs_x10 % 10U));
  draw_value(194U, 36U, 112U, line, BSP_LCD_COLOR_WHITE, 2U);

  (void)snprintf(line, sizeof(line), "%lu.%02lu%%",
                 (unsigned long)(thd_x100 / 100U),
                 (unsigned long)(thd_x100 % 100U));
  draw_value(78U, 58U, 160U, line, BSP_LCD_COLOR_GREEN, 4U);

  for (uint32_t i = 0U; i < 4U; ++i) {
    h_x1000 = scale_u32_lcd(normalized_harmonics[i], 1000.0f);
    (void)snprintf(line, sizeof(line), "%lu.%03lu",
                   (unsigned long)(h_x1000 / 1000U),
                   (unsigned long)(h_x1000 % 1000U));
    draw_value((uint16_t)(8U + i * 74U),
               118U,
               70U,
               line,
               BSP_LCD_COLOR_YELLOW,
               1U);
  }

  (void)fundamental_magnitude;
  (void)samples;
  (void)sample_count;
  (void)fundamental_hz;
  (void)sample_rate_hz;
  (void)sequential_samples;
  draw_rebuilt_one_period_wave(normalized_harmonics);
}
