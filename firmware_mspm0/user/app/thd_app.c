#include "thd_app.h"

#include <stdbool.h>
#include <string.h>

#include "ad9851.h"
#include "mspm0_platform.h"
#include "thd_algorithm.h"
#include "thd_output.h"

#define ESTIMATE_SAMPLE_RATE_HZ (500000.0f)
#define MIN_MEASURE_SAMPLE_RATE_HZ (64000.0f)
#define MAX_MEASURE_SAMPLE_RATE_HZ (2000000.0f)
#define POINTS_PER_PERIOD (64.0f)
#define VALID_FRAME_COUNT (4U)
#define MAX_MEASURE_FRAME_ATTEMPTS (32U)
#define AD9851_REFCLK_HZ (30000000.0f)   /* 30 MHz crystal on AD9851 module */

typedef enum {
    THD_APP_IDLE = 0,
    THD_APP_ESTIMATING,
    THD_APP_MEASURING,
    THD_APP_DONE
} thd_app_state_t;

static uint16_t s_adc_samples[THD_SAMPLE_SIZE];
static volatile bool s_capture_done;
static volatile bool s_start_pending;
static volatile uint8_t s_preset_pending;
static thd_app_state_t s_state;
static uint8_t s_valid_frames;
static uint8_t s_measure_attempts;
static float s_active_sample_rate_hz;
static thd_algorithm_result_t s_accumulated;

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

static void clear_accumulator(void)
{
    memset(&s_accumulated, 0, sizeof(s_accumulated));
    s_valid_frames = 0;
}

static void add_result(const thd_algorithm_result_t *result)
{
    s_accumulated.fundamental_hz += result->fundamental_hz;
    s_accumulated.fundamental_amp += result->fundamental_amp;
    s_accumulated.thd_ratio += result->thd_ratio;
    s_accumulated.fundamental_bin = result->fundamental_bin;
    s_accumulated.fundamental_bin_fraction += result->fundamental_bin_fraction;
    s_accumulated.raw_min += result->raw_min;
    s_accumulated.raw_max += result->raw_max;
    s_accumulated.raw_mean += result->raw_mean;
    for (uint32_t i = 0; i < THD_HARMONIC_COUNT; i++) {
        s_accumulated.harmonic_ratio[i] += result->harmonic_ratio[i];
        s_accumulated.harmonic_amp[i] += result->harmonic_amp[i];
    }
    s_valid_frames++;
}

static void average_result(void)
{
    if (s_valid_frames == 0U) {
        return;
    }

    const float scale = 1.0f / (float) s_valid_frames;
    s_accumulated.fundamental_hz *= scale;
    s_accumulated.fundamental_amp *= scale;
    s_accumulated.thd_ratio *= scale;
    s_accumulated.fundamental_bin_fraction *= scale;
    s_accumulated.raw_min = (uint16_t) ((float) s_accumulated.raw_min * scale);
    s_accumulated.raw_max = (uint16_t) ((float) s_accumulated.raw_max * scale);
    s_accumulated.raw_mean *= scale;
    for (uint32_t i = 0; i < THD_HARMONIC_COUNT; i++) {
        s_accumulated.harmonic_ratio[i] *= scale;
        s_accumulated.harmonic_amp[i] *= scale;
    }
    s_accumulated.valid = true;
}

static void start_capture(float sample_rate_hz)
{
    s_active_sample_rate_hz = mspm0_platform_set_sample_rate(sample_rate_hz);
    s_capture_done = false;
    mspm0_platform_start_capture(s_adc_samples, THD_SAMPLE_SIZE);
}

static void start_measurement(void)
{
    if (s_state != THD_APP_IDLE) {
        return;
    }

    clear_accumulator();
    s_measure_attempts = 0U;
    s_state = THD_APP_ESTIMATING;

    /* Enable AD9851 output at a default 1 kHz test tone.
       User may override via UART 'F' command before pressing 'X'. */
    ad9851_set_output(1000.0f, AD9851_REFCLK_HZ, 0U, true, false);

    mspm0_platform_uart_write_string(MSPM0_PLATFORM_UART_LOG, "[21a1-mspm0] start measurement\r\n");
    start_capture(ESTIMATE_SAMPLE_RATE_HZ);
}

static void handle_preset(uint8_t preset)
{
    if (s_state != THD_APP_IDLE) {
        return;
    }

    float preset_hz = 0.0f;
    switch (preset) {
        case '1': preset_hz = 100.0f;     break;
        case '2': preset_hz = 1000.0f;    break;
        case '3': preset_hz = 10000.0f;   break;
        case '4': preset_hz = 100000.0f;  break;
        case '5': preset_hz = 1000000.0f; break;
        default: break;
    }

    if (preset_hz > 0.0f) {
        ad9851_set_output(preset_hz, AD9851_REFCLK_HZ, 0U, true, false);
        mspm0_platform_uart_write_string(MSPM0_PLATFORM_UART_LOG,
            "[21a1-mspm0] AD9851 freq set\r\n");
    } else if (preset == '0') {
        ad9851_power_down(true);
        ad9851_commit();
        mspm0_platform_uart_write_string(MSPM0_PLATFORM_UART_LOG,
            "[21a1-mspm0] AD9851 disabled\r\n");
    }
}

void thd_app_init(void)
{
    thd_algorithm_init();
    mspm0_platform_init();
    ad9851_init();
    s_state = THD_APP_IDLE;
    s_capture_done = false;
    s_start_pending = false;
    s_preset_pending = 0U;
    s_measure_attempts = 0U;
    s_active_sample_rate_hz = mspm0_platform_get_sample_rate();
    thd_output_ready();
}

void thd_app_run(void)
{
    if (s_start_pending) {
        s_start_pending = false;
        start_measurement();
    }

    if (s_preset_pending != 0U) {
        const uint8_t preset = s_preset_pending;
        s_preset_pending = 0U;
        handle_preset(preset);
    }

    if (!s_capture_done) {
        return;
    }

    s_capture_done = false;

    thd_algorithm_config_t config = {
        .sample_rate_hz = s_active_sample_rate_hz,
        .harmonic_search_enabled = (s_state == THD_APP_MEASURING),
    };
    thd_algorithm_result_t result;
    thd_algorithm_analyze(s_adc_samples, &config, &result);

    if (s_state == THD_APP_ESTIMATING) {
        thd_output_estimate(1U, s_active_sample_rate_hz, &result);
        float target_fs = clamp_float(result.fundamental_hz * POINTS_PER_PERIOD,
                                      MIN_MEASURE_SAMPLE_RATE_HZ,
                                      MAX_MEASURE_SAMPLE_RATE_HZ);
        s_state = THD_APP_MEASURING;
        start_capture(target_fs);
        return;
    }

    if (s_state == THD_APP_MEASURING) {
        s_measure_attempts++;
        if (result.valid && (result.thd_ratio <= 0.80f)) {
            add_result(&result);
        }

        if (s_valid_frames < VALID_FRAME_COUNT) {
            if (s_measure_attempts >= MAX_MEASURE_FRAME_ATTEMPTS) {
                thd_output_error("insufficient_valid_frames");
                s_state = THD_APP_IDLE;
                return;
            }
            start_capture(s_active_sample_rate_hz);
            return;
        }

        average_result();
        thd_output_final(s_active_sample_rate_hz, &s_accumulated);
        s_state = THD_APP_IDLE;
    }
}

void thd_app_on_capture_complete(void)
{
    s_capture_done = true;
}

void thd_app_on_uart_rx(uint8_t byte)
{
    if ((byte == 88U) || (byte == 'X') || (byte == 'x')) {
        s_start_pending = true;
        return;
    }

    if ((byte >= '0') && (byte <= '5')) {
        s_preset_pending = byte;
    }
}
