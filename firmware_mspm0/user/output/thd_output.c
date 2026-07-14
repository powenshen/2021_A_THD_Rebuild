#include "thd_output.h"

#include <stdio.h>

#include "mspm0_platform.h"
#include "thd_display.h"
#include "thd_mobile_json.h"

/* Avoid large automatic arrays: the generated linker script currently
 * reserves 512 bytes for the complete application stack. */
static char s_log_line[256];

static void write_log(const char *text)
{
    mspm0_platform_uart_write_string(MSPM0_PLATFORM_UART_LOG, text);
}

void thd_output_ready(void)
{
    write_log("[21a1-mspm0] ready, send X to start\r\n");
    thd_display_ready();
}

void thd_output_estimate(uint8_t frame, float sample_rate_hz, const thd_algorithm_result_t *result)
{
    if (result == 0) {
        return;
    }

    snprintf(s_log_line, sizeof(s_log_line),
             "[21a1-mspm0] estimate frame=%u f=%.2fHz fs=%.2fHz bin=%u binf=%.3f amp=%.3fadc raw_min=%u raw_max=%u raw_mean=%.1f\r\n",
             frame,
             result->fundamental_hz,
             sample_rate_hz,
             result->fundamental_bin,
             result->fundamental_bin_fraction,
             result->fundamental_amp,
             result->raw_min,
             result->raw_max,
             result->raw_mean);
    write_log(s_log_line);
}

void thd_output_final(float sample_rate_hz, const thd_algorithm_result_t *average)
{
    if (average == 0) {
        return;
    }

    snprintf(s_log_line, sizeof(s_log_line),
             "[21a1-mspm0] final f=%.2fHz fs=%.2fHz binf=%.3f amp=%.3fadc raw_min=%u raw_max=%u raw_mean=%.1f h2=%.3f h3=%.3f h4=%.3f h5=%.3f THD=%.2f%%\r\n",
             average->fundamental_hz,
             sample_rate_hz,
             average->fundamental_bin_fraction,
             average->fundamental_amp,
             average->raw_min,
             average->raw_max,
             average->raw_mean,
             average->harmonic_ratio[0],
             average->harmonic_ratio[1],
             average->harmonic_ratio[2],
             average->harmonic_ratio[3],
             average->thd_ratio * 100.0f);
    write_log(s_log_line);
    thd_display_result(average);
    thd_mobile_json_send_result(average);
}

void thd_output_error(const char *reason)
{
    if (reason == 0) {
        return;
    }

    write_log("[21a1-mspm0] measurement failed: ");
    write_log(reason);
    write_log("\r\n");
    thd_mobile_json_send_error(reason);
}
