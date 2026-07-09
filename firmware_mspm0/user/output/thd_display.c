#include "thd_display.h"

#include <math.h>
#include <stdbool.h>
#include <stdio.h>

#include "ssd1309_i2c.h"

#define WAVE_TOP (10U)
#define WAVE_HEIGHT (21U)
#define WAVE_CENTER (20U)
#define WAVE_SCALE (9.0f)

static bool s_initialized;
static bool s_available;

static void format_frequency(char *buffer, size_t len, float hz)
{
    if (hz >= 100000.0f) {
        snprintf(buffer, len, "%.0fK", hz / 1000.0f);
    } else if (hz >= 10000.0f) {
        snprintf(buffer, len, "%.1fK", hz / 1000.0f);
    } else if (hz >= 1000.0f) {
        snprintf(buffer, len, "%.2fK", hz / 1000.0f);
    } else {
        snprintf(buffer, len, "%.0f", hz);
    }
}

static float clamp_float(float value, float low, float high)
{
    if (value < low) {
        return low;
    }
    if (value > high) {
        return high;
    }
    return value;
}

static void draw_reconstructed_wave(const thd_algorithm_result_t *result)
{
    uint8_t last_x = 0;
    uint8_t last_y = WAVE_CENTER;

    for (uint8_t x = 0; x < SSD1309_WIDTH; x++) {
        const float theta = (2.0f * 3.14159265358979323846f * (float) x) /
                            (float) (SSD1309_WIDTH - 1U);
        float value = sinf(theta);
        for (uint8_t i = 0; i < THD_HARMONIC_COUNT; i++) {
            const float order = (float) (i + 2U);
            value += result->harmonic_ratio[i] * sinf(order * theta);
        }
        value = clamp_float(value, -1.4f, 1.4f) / 1.4f;

        const int y = (int) WAVE_CENTER - (int) (value * WAVE_SCALE);
        const uint8_t y_u8 = (uint8_t) clamp_float((float) y, (float) WAVE_TOP,
                                                   (float) (WAVE_TOP + WAVE_HEIGHT));
        if (x == 0U) {
            ssd1309_draw_pixel(x, y_u8, true);
        } else {
            ssd1309_draw_line(last_x, last_y, x, y_u8, true);
        }
        last_x = x;
        last_y = y_u8;
    }

    ssd1309_draw_line(0, WAVE_CENTER, SSD1309_WIDTH - 1U, WAVE_CENTER, true);
}

void thd_display_init(void)
{
    if (s_initialized) {
        return;
    }

    s_initialized = true;
    s_available = ssd1309_init();
}

void thd_display_ready(void)
{
    thd_display_init();
    if (!s_available) {
        return;
    }

    ssd1309_clear();
    ssd1309_draw_text(0, 0, "THD READY");
    ssd1309_draw_text(0, 12, "SEND X");
    ssd1309_draw_text(0, 24, "OLED SSD1309");
    (void) ssd1309_flush();
}

void thd_display_result(const thd_algorithm_result_t *result)
{
    char line[24];
    char freq[8];

    thd_display_init();
    if ((!s_available) || (result == NULL)) {
        return;
    }

    format_frequency(freq, sizeof(freq), result->fundamental_hz);

    ssd1309_clear();
    snprintf(line, sizeof(line), "THD%.1f%% F%s", result->thd_ratio * 100.0f, freq);
    ssd1309_draw_text(0, 0, line);

    draw_reconstructed_wave(result);

    snprintf(line, sizeof(line), "H1 1.00 H2 %.2f", result->harmonic_ratio[0]);
    ssd1309_draw_text(0, 34, line);
    snprintf(line, sizeof(line), "H3 %.2f H4 %.2f", result->harmonic_ratio[1],
             result->harmonic_ratio[2]);
    ssd1309_draw_text(0, 44, line);
    snprintf(line, sizeof(line), "H5 %.2f", result->harmonic_ratio[3]);
    ssd1309_draw_text(0, 54, line);

    s_available = ssd1309_flush();
}
