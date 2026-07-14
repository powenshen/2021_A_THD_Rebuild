#include "thd_mobile_json.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "mspm0_platform.h"

#define MOBILE_WAVE_POINTS (64U)
#define MOBILE_JSON_BUFFER_SIZE (768U)
#define PI_F (3.14159265358979323846f)

static uint32_t s_seq;
/* The linker reserves only 512 bytes for the stack. Keep the protocol frame in
 * static storage so result formatting cannot overflow the MSPM0 stack. */
static char s_line[MOBILE_JSON_BUFFER_SIZE];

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

static void append_text(char *buffer, size_t len, size_t *pos, const char *text)
{
    if ((*pos >= len) || (text == NULL)) {
        return;
    }

    const int written = snprintf(&buffer[*pos], len - *pos, "%s", text);
    if (written > 0) {
        *pos += (size_t) written;
        if (*pos >= len) {
            *pos = len - 1U;
        }
    }
}

static void append_format_i32(char *buffer, size_t len, size_t *pos, const char *prefix,
                              int32_t value)
{
    if (*pos >= len) {
        return;
    }

    const int written = snprintf(&buffer[*pos], len - *pos, "%s%ld", prefix, (long) value);
    if (written > 0) {
        *pos += (size_t) written;
        if (*pos >= len) {
            *pos = len - 1U;
        }
    }
}

static uint8_t reconstructed_wave_point(const thd_algorithm_result_t *result, uint32_t index)
{
    const float theta = (2.0f * PI_F * (float) index) / (float) MOBILE_WAVE_POINTS;
    float value = sinf(theta);

    for (uint32_t i = 0; i < THD_HARMONIC_COUNT; i++) {
        const float order = (float) (i + 2U);
        value += result->harmonic_ratio[i] * sinf(order * theta);
    }

    value = clamp_float(value, -1.5f, 1.5f);
    return (uint8_t) ((value + 1.5f) * (255.0f / 3.0f) + 0.5f);
}

void thd_mobile_json_send_result(const thd_algorithm_result_t *result)
{
    size_t pos = 0U;

    if ((result == NULL) || (!result->valid)) {
        return;
    }

    const int32_t freq_hz = (int32_t) (result->fundamental_hz + 0.5f);
    const int32_t thd_x100 = (int32_t) ((result->thd_ratio * 10000.0f) + 0.5f);
    const int32_t vpp_mv = (int32_t) (((uint32_t) (result->raw_max - result->raw_min) *
                                      3300U) / 4095U);
    const int32_t harm1 = 1000;
    const int32_t harm2 = (int32_t) ((result->harmonic_ratio[0] * 1000.0f) + 0.5f);
    const int32_t harm3 = (int32_t) ((result->harmonic_ratio[1] * 1000.0f) + 0.5f);
    const int32_t harm4 = (int32_t) ((result->harmonic_ratio[2] * 1000.0f) + 0.5f);
    const int32_t harm5 = (int32_t) ((result->harmonic_ratio[3] * 1000.0f) + 0.5f);

    s_seq++;

    append_text(s_line, sizeof(s_line), &pos, "{\"seq\":");
    append_format_i32(s_line, sizeof(s_line), &pos, "", (int32_t) s_seq);
    append_format_i32(s_line, sizeof(s_line), &pos, ",\"freq\":", freq_hz);
    append_format_i32(s_line, sizeof(s_line), &pos, ",\"vpp\":", vpp_mv);
    append_format_i32(s_line, sizeof(s_line), &pos, ",\"thd_x100\":", thd_x100);
    append_text(s_line, sizeof(s_line), &pos, ",\"harm\":[");
    append_format_i32(s_line, sizeof(s_line), &pos, "", harm1);
    append_format_i32(s_line, sizeof(s_line), &pos, ",", harm2);
    append_format_i32(s_line, sizeof(s_line), &pos, ",", harm3);
    append_format_i32(s_line, sizeof(s_line), &pos, ",", harm4);
    append_format_i32(s_line, sizeof(s_line), &pos, ",", harm5);
    append_text(s_line, sizeof(s_line), &pos, "],\"wave\":[");

    for (uint32_t i = 0; i < MOBILE_WAVE_POINTS; i++) {
        if (i != 0U) {
            append_text(s_line, sizeof(s_line), &pos, ",");
        }
        append_format_i32(s_line, sizeof(s_line), &pos, "", reconstructed_wave_point(result, i));
    }

    append_text(s_line, sizeof(s_line), &pos, "]}\n");
    mspm0_platform_uart_write_string(MSPM0_PLATFORM_UART_AUX, s_line);
}

void thd_mobile_json_send_error(const char *code)
{
    size_t pos = 0U;

    if (code == NULL) {
        return;
    }

    s_seq++;
    append_text(s_line, sizeof(s_line), &pos, "{\"seq\":");
    append_format_i32(s_line, sizeof(s_line), &pos, "", (int32_t) s_seq);
    append_text(s_line, sizeof(s_line), &pos, ",\"error\":\"");
    append_text(s_line, sizeof(s_line), &pos, code);
    append_text(s_line, sizeof(s_line), &pos, "\"}\n");
    mspm0_platform_uart_write_string(MSPM0_PLATFORM_UART_AUX, s_line);
}
